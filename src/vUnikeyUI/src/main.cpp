#include "ai_dialog.hpp"
#include "app_config.hpp"
#include "clipboard_converter.hpp"
#include "macro_dialog.hpp"
#include "settings_dialog.hpp"
#include "smart_switch_dialog.hpp"
#include "tray_icon.hpp"
#include "updater.hpp"
#include "vunikey/ai/suggestion_popup.hpp"
#include "vunikey/hook/keyboard_hook.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>

#include <string>

namespace {

std::wstring DetectConflictingIme() {
    static constexpr const wchar_t* kKnownImes[] = {
        L"UniKeyNT.exe", L"UniKey.exe", L"EVKey64.exe", L"EVKey32.exe",
        L"OpenKey.exe", L"OpenKey64.exe", L"GoTiengViet.exe",
    };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return {};
    }
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    std::wstring found;
    if (Process32FirstW(snap, &pe)) {
        do {
            for (const wchar_t* name : kKnownImes) {
                if (_wcsicmp(pe.szExeFile, name) == 0) {
                    found = pe.szExeFile;
                    break;
                }
            }
            if (!found.empty()) break;
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

using vunikey::hook::AppSettings;
using vunikey::hook::KeyboardHook;
using namespace vunikey::ui;

struct AppState {
    AppSettings settings{};
    TrayIcon tray{};
    vunikey::ai::SuggestionPopup aiPopup{};
    HANDLE singleInstanceMutex = nullptr;
    UINT taskbarCreatedMsg = 0;
};

AppState g_app{};

void EnablePerMonitorDpiV2() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using SetCtxFn = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<SetCtxFn>(reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (DPI_AWARENESS_CONTEXT)-4
            fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
            return;
        }
    }
    SetProcessDPIAware();
}

void ApplyAndPersistSettings(const AppSettings& updated) {
    g_app.settings = updated;
    SaveSettings(g_app.settings);
    KeyboardHook::Instance().UpdateSettings(g_app.settings);
    g_app.tray.UpdateMode(g_app.settings.vietnameseEnabled);
}

void OpenSettings(HWND hwnd) {
    // Luôn lấy trạng thái V/E & smart-switch mới nhất từ KeyboardHook
    g_app.settings = KeyboardHook::Instance().GetSettings();
    ShowSettingsDialog(
        hwnd,
        g_app.settings,
        [](const AppSettings& updated) {
            ApplyAndPersistSettings(updated);
        },
        [](const std::string& path) {
            return KeyboardHook::Instance().LoadMacrosFromFile(path);
        });
}

void DoQuickClipboardConvert(HWND hwnd) {
    // Chuyển nhanh từ TCVN3/VNI sang Unicode NFC (hoặc theo cấu hình mở hộp thoại nếu đang ở NFC)
    const auto enc = g_app.settings.engine.encoding;
    if (enc == vunikey::Encoding::UnicodeNFC || enc == vunikey::Encoding::UnicodeNFD) {
        ShowClipboardConverterDialog(hwnd);
        return;
    }
    const auto rep = ConvertClipboardText(hwnd, enc, vunikey::Encoding::UnicodeNFC);
    g_app.tray.ShowBalloon(
        L"vUnikey — Chuyển mã Clipboard",
        rep.message.c_str(),
        rep.success ? NIIF_INFO : NIIF_WARNING);
}

LRESULT CALLBACK HiddenWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == g_app.taskbarCreatedMsg && g_app.taskbarCreatedMsg != 0) {
        g_app.tray.Restore(KeyboardHook::Instance().IsVietnameseEnabled());
        return 0;
    }

    switch (msg) {
        case WM_TRAY_CALLBACK:
            if (lParam == WM_LBUTTONUP) {
                const bool next = !KeyboardHook::Instance().IsVietnameseEnabled();
                KeyboardHook::Instance().SetVietnameseEnabled(next, true);
            } else if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                g_app.settings = KeyboardHook::Instance().GetSettings();
                g_app.tray.ShowContextMenu(hwnd, g_app.settings);
            } else if (lParam == WM_LBUTTONDBLCLK) {
                OpenSettings(hwnd);
            }
            return 0;

        case vunikey::hook::WM_APP_MODE_CHANGED: {
            const bool isVi = (wParam != 0);
            g_app.settings.vietnameseEnabled = isVi;
            g_app.tray.UpdateMode(isVi);
            return 0;
        }

        case vunikey::hook::WM_APP_CONVERT_CLIPBOARD:
            DoQuickClipboardConvert(hwnd);
            return 0;

        case vunikey::hook::WM_APP_TCVN3_UPPER_WARN:
            g_app.tray.ShowBalloon(
                L"vUnikey — Lưu ý font TCVN3",
                L"Phát hiện chữ HOA có dấu trong TCVN3. Vui lòng dùng font chữ hoa (vd: .VnTimeH) để hiển thị đúng.",
                NIIF_WARNING);
            return 0;

        case vunikey::hook::WM_APP_AI_SUGGESTIONS: {
            const auto items = KeyboardHook::Instance().TakePendingAiSuggestions();
            if (!items.empty()) {
                RECT caretRc{};
                if (vunikey::ai::SuggestionPopup::TryGetActiveCaretScreenRect(caretRc)) {
                    g_app.aiPopup.ShowAt(caretRc, items);
                    KeyboardHook::Instance().SetAiPopupVisible(g_app.aiPopup.IsVisible());
                }
            }
            return 0;
        }

        case vunikey::hook::WM_APP_AI_HIDE:
            g_app.aiPopup.Hide();
            KeyboardHook::Instance().SetAiPopupVisible(false);
            return 0;

        case vunikey::hook::WM_APP_AI_PICK: {
            const auto idx = static_cast<std::size_t>(wParam);
            (void)g_app.aiPopup.PickByIndex(idx);
            KeyboardHook::Instance().SetAiPopupVisible(g_app.aiPopup.IsVisible());
            return 0;
        }

        case WM_COMMAND: {
            const UINT id = LOWORD(wParam);
            g_app.settings = KeyboardHook::Instance().GetSettings();
            switch (id) {
                case IDM_TOGGLE_MODE:
                    KeyboardHook::Instance().SetVietnameseEnabled(!g_app.settings.vietnameseEnabled, true);
                    break;
                case IDM_METHOD_TELEX:
                    g_app.settings.engine.inputMethod = vunikey::InputMethod::Telex;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_METHOD_VNI:
                    g_app.settings.engine.inputMethod = vunikey::InputMethod::VNI;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_METHOD_VIQR:
                    g_app.settings.engine.inputMethod = vunikey::InputMethod::VIQR;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_ENC_NFC:
                    g_app.settings.engine.encoding = vunikey::Encoding::UnicodeNFC;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_ENC_NFD:
                    g_app.settings.engine.encoding = vunikey::Encoding::UnicodeNFD;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_ENC_TCVN3:
                    g_app.settings.engine.encoding = vunikey::Encoding::TCVN3;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_ENC_VNI:
                    g_app.settings.engine.encoding = vunikey::Encoding::VNIWindows;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_TOGGLE_NEW_TONE:
                    g_app.settings.engine.toneStyle = (g_app.settings.engine.toneStyle == vunikey::ToneStyle::New)
                        ? vunikey::ToneStyle::Old : vunikey::ToneStyle::New;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_TOGGLE_SPELLCHECK:
                    g_app.settings.engine.spellCheck = !g_app.settings.engine.spellCheck;
                    g_app.settings.engine.autoRestore = g_app.settings.engine.spellCheck;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_TOGGLE_MACRO:
                    g_app.settings.engine.macroEnabled = !g_app.settings.engine.macroEnabled;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_CONVERT_CLIPBOARD:
                    ShowClipboardConverterDialog(hwnd);
                    break;
                case IDM_OPEN_MACRO_MGR:
                    ShowMacroManagerDialog(
                        hwnd,
                        g_app.settings.macroFilePath,
                        [](const std::string& path) {
                            return KeyboardHook::Instance().LoadMacrosFromFile(path);
                        });
                    break;
                case IDM_OPEN_SMART_SWITCH:
                    ShowSmartSwitchDialog(
                        hwnd,
                        g_app.settings,
                        [](const AppSettings& updated) {
                            ApplyAndPersistSettings(updated);
                        });
                    break;
                case IDM_OPEN_AI_BRIDGE:
                    ShowAiBridgeDialog(
                        hwnd,
                        g_app.settings,
                        [](const AppSettings& updated) {
                            ApplyAndPersistSettings(updated);
                        });
                    break;
                case IDM_OPEN_SETTINGS:
                    OpenSettings(hwnd);
                    break;
                case IDM_TOGGLE_UI_LANG:
                    g_app.settings.uiLanguage =
                        (g_app.settings.uiLanguage == vunikey::hook::UiLanguage::English)
                            ? vunikey::hook::UiLanguage::Vietnamese
                            : vunikey::hook::UiLanguage::English;
                    ApplyAndPersistSettings(g_app.settings);
                    break;
                case IDM_CHECK_UPDATE:
                    CheckForUpdatesAsync(hwnd, g_app.settings.uiLanguage);
                    break;
                case IDM_RESTART_AS_ADMIN: {
                    SaveSettings(g_app.settings);
                    wchar_t exePath[MAX_PATH * 2]{};
                    const DWORD len = GetModuleFileNameW(nullptr, exePath, static_cast<DWORD>(std::size(exePath)));
                    if (len > 0) {
                        // Giải phóng mutex trước để tiến trình mới (chạy quyền Admin) khởi động sạch
                        if (g_app.singleInstanceMutex) {
                            CloseHandle(g_app.singleInstanceMutex);
                            g_app.singleInstanceMutex = nullptr;
                        }
                        const HINSTANCE res = ShellExecuteW(hwnd, L"runas", exePath, nullptr, nullptr, SW_SHOWNORMAL);
                        if (reinterpret_cast<INT_PTR>(res) > 32) {
                            DestroyWindow(hwnd);
                        } else {
                            // Người dùng bấm Hủy ở hộp thoại UAC -> giữ lại tiến trình hiện tại
                            g_app.singleInstanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\vUnikey_SingleInstance_Mutex_v1");
                        }
                    }
                    break;
                }
                case IDM_EXIT:
                    SaveSettings(g_app.settings);
                    DestroyWindow(hwnd);
                    break;
                default:
                    break;
            }
            return 0;
        }

        case WM_DESTROY:
            g_app.aiPopup.Hide();
            KeyboardHook::Instance().Stop();
            g_app.tray.Remove();
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPWSTR /*lpCmdLine*/, int /*nCmdShow*/) {
    // 1. Đảm bảo chỉ chạy 1 tiến trình duy nhất (Single-Instance Mutex)
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\vUnikey_SingleInstance_Mutex_v1");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (mutex) CloseHandle(mutex);
        return 0;
    }
    g_app.singleInstanceMutex = mutex;

    EnablePerMonitorDpiV2();
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icc);

    // 2. Tạo cửa sổ ẩn top-level để nhận được broadcast TaskbarCreated khi explorer.exe restart
    g_app.taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = HiddenWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.lpszClassName = L"vUnikeyHiddenTrayWnd";
    if (!RegisterClassExW(&wc)) {
        if (g_app.singleInstanceMutex) {
            CloseHandle(g_app.singleInstanceMutex);
            g_app.singleInstanceMutex = nullptr;
        }
        return 1;
    }

    HWND hwnd = CreateWindowExW(
        0, L"vUnikeyHiddenTrayWnd", L"vUnikey",
        WS_OVERLAPPEDWINDOW,
        0, 0, 0, 0,
        nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) {
        if (g_app.singleInstanceMutex) {
            CloseHandle(g_app.singleInstanceMutex);
            g_app.singleInstanceMutex = nullptr;
        }
        return 1;
    }

    // 3. Nạp cấu hình, bật System Tray & gắn Hook bàn phím
    g_app.settings = LoadSettings();
    g_app.tray.Create(hwnd, g_app.settings.vietnameseEnabled);
    g_app.aiPopup.SetOnSelect([](const vunikey::SuggestionItem& item) {
        KeyboardHook::Instance().CommitAiSuggestion(item.text);
    });

    if (!KeyboardHook::Instance().Start(hwnd, g_app.settings)) {
        MessageBoxW(hwnd, L"Không thể khởi tạo hook bàn phím (WH_KEYBOARD_LL).", L"vUnikey", MB_ICONERROR);
        DestroyWindow(hwnd);
        if (g_app.singleInstanceMutex) {
            CloseHandle(g_app.singleInstanceMutex);
            g_app.singleInstanceMutex = nullptr;
        }
        return 2;
    }

    const std::wstring conflictIme = DetectConflictingIme();
    if (!conflictIme.empty()) {
        const std::wstring warnMsg =
            L"Phát hiện " + conflictIme +
            L" đang chạy cùng lúc! Hãy tắt bộ gõ kia để tránh lỗi lặp chữ (WWord, Miicrrosoft...).";
        g_app.tray.ShowBalloon(L"vUnikey — Cảnh báo xung đột bộ gõ", warnMsg.c_str(), NIIF_WARNING);
    } else {
        g_app.tray.ShowBalloon(
            L"vUnikey đã sẵn sàng",
            g_app.settings.vietnameseEnabled
                ? L"Đang ở chế độ Tiếng Việt (V). Click trái biểu tượng để đổi V/E."
                : L"Đang ở chế độ Tiếng Anh (E). Click trái biểu tượng để đổi V/E.",
            NIIF_INFO);
    }

    // 4. Vòng lặp thông điệp chuẩn Win32
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_app.singleInstanceMutex) {
        CloseHandle(g_app.singleInstanceMutex);
        g_app.singleInstanceMutex = nullptr;
    }
    return static_cast<int>(msg.wParam);
}
