#include "clipboard_converter.hpp"
#include "vunikey/utf.hpp"

#include <cstring>

namespace vunikey::ui {

namespace {

bool OpenClipboardWithRetry(HWND hwnd, int retries = 6) {
    for (int i = 0; i < retries; ++i) {
        if (OpenClipboard(hwnd)) {
            return true;
        }
        Sleep(15);
    }
    return false;
}

std::string WideToCp1252(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(1252, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(1252, 0, w.data(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring Cp1252ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(1252, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(1252, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

} // namespace

ClipboardConvertReport ConvertClipboardText(
    HWND ownerHwnd,
    vunikey::Encoding source,
    vunikey::Encoding target,
    const vunikey::ConvertOptions& opts) {

    ClipboardConvertReport report{};
    if (!OpenClipboardWithRetry(ownerHwnd)) {
        report.message = L"Không thể mở Clipboard (ứng dụng khác đang sử dụng). Vui lòng thử lại.";
        return report;
    }

    std::string rawInput;
    const bool srcIs8Bit = (source == vunikey::Encoding::TCVN3 || source == vunikey::Encoding::VNIWindows);

    if (srcIs8Bit && IsClipboardFormatAvailable(CF_TEXT)) {
        if (HANDLE h = GetClipboardData(CF_TEXT)) {
            if (const char* p = static_cast<const char*>(GlobalLock(h))) {
                rawInput = p;
                GlobalUnlock(h);
            }
        }
    } else if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
            if (const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(h))) {
                std::wstring w(p);
                GlobalUnlock(h);
                if (srcIs8Bit) {
                    rawInput = WideToCp1252(w);
                } else {
                    std::u16string u16(reinterpret_cast<const char16_t*>(w.data()), w.size());
                    rawInput = vunikey::Utf16ToUtf8(u16);
                }
            }
        }
    }

    if (rawInput.empty()) {
        CloseClipboard();
        report.message = L"Clipboard đang trống hoặc không chứa văn bản.";
        return report;
    }

    const vunikey::ConvertResult res = vunikey::ConvertText(rawInput, source, target, opts);
    const bool dstIs8Bit = (target == vunikey::Encoding::TCVN3 || target == vunikey::Encoding::VNIWindows);

    EmptyClipboard();

    // Xuất CF_UNICODETEXT (luôn hỗ trợ tốt với Office/Word/trình duyệt)
    std::wstring outWide;
    if (dstIs8Bit) {
        outWide = Cp1252ToWide(res.data);
    } else {
        const std::u16string u16 = vunikey::Utf8ToUtf16(res.data);
        outWide.assign(reinterpret_cast<const wchar_t*>(u16.data()), u16.size());
    }

    const std::size_t wBytes = (outWide.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, wBytes)) {
        if (void* dst = GlobalLock(hMem)) {
            std::memcpy(dst, outWide.c_str(), wBytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        } else {
            GlobalFree(hMem);
        }
    }

    // Với TCVN3 / VNI Windows, đặt thêm CF_TEXT để tương thích phần mềm đồ họa/kế toán cũ
    if (dstIs8Bit) {
        const std::size_t aBytes = res.data.size() + 1;
        if (HGLOBAL hAnsi = GlobalAlloc(GMEM_MOVEABLE, aBytes)) {
            if (void* dst = GlobalLock(hAnsi)) {
                std::memcpy(dst, res.data.c_str(), aBytes);
                GlobalUnlock(hAnsi);
                SetClipboardData(CF_TEXT, hAnsi);
            } else {
                GlobalFree(hAnsi);
            }
        }
    }

    CloseClipboard();

    report.success = true;
    report.tcvn3RequiresUpperFont = res.tcvn3RequiresUpperFont;
    if (res.tcvn3RequiresUpperFont) {
        report.message = L"Đã chuyển mã thành công! Lưu ý: có chữ HOA có dấu TCVN3 — vui lòng chọn font .VnTimeH để hiển thị đúng.";
    } else {
        report.message = L"Đã chuyển mã văn bản trong Clipboard thành công!";
    }
    return report;
}

} // namespace vunikey::ui
