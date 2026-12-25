#include "updater.hpp"
#include "app_config.hpp"
#include "i18n.hpp"
#include "version.hpp"

#include <shellapi.h>
#include <winhttp.h>

#include <atomic>
#include <cstdio>
#include <string>

namespace vunikey::ui {

namespace {

std::atomic<bool> g_updateChecking{false};

struct UpdateCheckParams {
    HWND owner = nullptr;
    vunikey::hook::UiLanguage lang = vunikey::hook::UiLanguage::Vietnamese;
};

bool HttpGetHttps(const wchar_t* host, const wchar_t* path, std::string& outBody, DWORD& outStatus) {
    outBody.clear();
    outStatus = 0;

    HINTERNET hSession = WinHttpOpen(
        L"vUnikey-Updater/0.5 (https://www.vunikey.naha.com.vn)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) return false;

    WinHttpSetTimeouts(hSession, 5000, 5000, 6000, 6000);

    HINTERNET hConnect = WinHttpConnect(hSession, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect, L"GET", path, nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    WinHttpAddRequestHeaders(
        hRequest,
        L"Accept: application/vnd.github+json\r\n",
        static_cast<DWORD>(-1),
        WINHTTP_ADDREQ_FLAG_ADD);

    bool ok = false;
    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD statusSize = sizeof(outStatus);
        WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &outStatus,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX);

        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
            if (outBody.size() > 256 * 1024) break;
            std::string chunk(avail, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(hRequest, chunk.data(), avail, &read) || read == 0) break;
            chunk.resize(read);
            outBody += chunk;
        }
        ok = (outStatus == 200);
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
}

std::string ExtractJsonStringField(const std::string& json, const char* key) {
    const std::string pat = std::string("\"") + key + "\"";
    const std::size_t pos = json.find(pat);
    if (pos == std::string::npos) return {};
    const std::size_t colon = json.find(':', pos + pat.size());
    if (colon == std::string::npos) return {};
    const std::size_t q1 = json.find('"', colon + 1);
    if (q1 == std::string::npos) return {};
    std::string val;
    for (std::size_t i = q1 + 1; i < json.size(); ++i) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            val.push_back(json[++i]);
        } else if (json[i] == '"') {
            break;
        } else {
            val.push_back(json[i]);
        }
    }
    return val;
}

struct SemVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
    bool isPrerelease = false;
};

SemVer ParseSemVer(const std::string& tag) {
    SemVer v{};
    const char* p = tag.c_str();
    if (*p == 'v' || *p == 'V') ++p;
    std::sscanf(p, "%d.%d.%d", &v.major, &v.minor, &v.patch);
    v.isPrerelease = (tag.find('-') != std::string::npos);
    return v;
}

bool IsNewerVersion(const SemVer& remote, const SemVer& local) {
    if (remote.major != local.major) return remote.major > local.major;
    if (remote.minor != local.minor) return remote.minor > local.minor;
    if (remote.patch != local.patch) return remote.patch > local.patch;
    // Bản chính thức (v1.0.0) mới hơn bản pre-release cùng số (v1.0.0-rc1)
    return local.isPrerelease && !remote.isPrerelease;
}

DWORD WINAPI UpdateWorkerThread(LPVOID lpParam) {
    auto* params = static_cast<UpdateCheckParams*>(lpParam);
    const HWND owner = (params && IsWindow(params->owner)) ? params->owner : nullptr;
    const auto lang = params ? params->lang : vunikey::hook::UiLanguage::Vietnamese;
    delete params;

    std::string body;
    DWORD status = 0;
    bool ok = HttpGetHttps(L"api.github.com", L"/repos/aitranminhha/vUnikey/releases/latest", body, status);
    if (!ok && status == 404) {
        // Khi chưa có bản stable, kiểm tra pre-release mới nhất
        ok = HttpGetHttps(L"api.github.com", L"/repos/aitranminhha/vUnikey/releases?per_page=1", body, status);
    }

    const wchar_t* dlgTitle = Tr(lang, L"vUnikey — Kiểm tra cập nhật", L"vUnikey — Check for Updates");

    if (!ok) {
        MessageBoxW(
            owner,
            Tr(lang,
               L"Không thể kết nối GitHub Releases lúc này.\nVui lòng kiểm tra kết nối mạng hoặc truy cập:\nhttps://www.vunikey.naha.com.vn",
               L"Unable to reach GitHub Releases right now.\nPlease check your network or visit:\nhttps://www.vunikey.naha.com.vn"),
            dlgTitle,
            MB_ICONWARNING);
        g_updateChecking.store(false, std::memory_order_release);
        return 0;
    }

    const std::string tag = ExtractJsonStringField(body, "tag_name");
    std::string url = ExtractJsonStringField(body, "html_url");
    if (url.empty()) {
        url = "https://github.com/aitranminhha/vUnikey/releases";
    }

    const SemVer remote = ParseSemVer(tag);
    const SemVer local{ kVersionMajor, kVersionMinor, kVersionPatch, kVersionIsPrerelease };

    if (!tag.empty() && IsNewerVersion(remote, local)) {
        const std::wstring tagW = Utf8ToWide(tag);
        std::wstring msg = Tr(lang, L"Đã có phiên bản vUnikey mới: ", L"A new version of vUnikey is available: ");
        msg += tagW;
        msg += Tr(lang, L"\nPhiên bản hiện tại: ", L"\nCurrent version: ");
        msg += kAppVersionFull;
        msg += Tr(lang,
                  L"\n\nBạn có muốn mở trang tải bản phát hành chính thức không?",
                  L"\n\nWould you like to open the official download page?");

        if (MessageBoxW(owner, msg.c_str(), dlgTitle, MB_ICONINFORMATION | MB_YESNO) == IDYES) {
            ShellExecuteW(owner, L"open", Utf8ToWide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    } else {
        std::wstring msg = Tr(lang, L"Bạn đang dùng phiên bản vUnikey mới nhất (", L"You are using the latest version of vUnikey (");
        msg += kAppVersionFull;
        msg += L").";
        if (!tag.empty()) {
            msg += Tr(lang, L"\nBản mới nhất trên GitHub: ", L"\nLatest on GitHub: ");
            msg += Utf8ToWide(tag);
        }
        MessageBoxW(owner, msg.c_str(), dlgTitle, MB_ICONINFORMATION);
    }

    g_updateChecking.store(false, std::memory_order_release);
    return 0;
}

} // namespace

void CheckForUpdatesAsync(HWND ownerHwnd, vunikey::hook::UiLanguage lang) {
    bool expected = false;
    if (!g_updateChecking.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;
    }
    auto* params = new UpdateCheckParams{ ownerHwnd, lang };
    HANDLE hThread = CreateThread(nullptr, 0, UpdateWorkerThread, params, 0, nullptr);
    if (hThread) {
        CloseHandle(hThread);
    } else {
        delete params;
        g_updateChecking.store(false, std::memory_order_release);
    }
}

} // namespace vunikey::ui
