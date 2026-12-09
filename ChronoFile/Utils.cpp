#include "Utils.h"
#include <algorithm>
#include <cwchar>
#include <ctime>
#include <shlobj.h>
#include <shobjidl.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace Utils {

    std::wstring GetTimestamp() {
        SYSTEMTIME st;
        GetLocalTime(&st);
        wchar_t buf[64];
        swprintf_s(buf, L"[%04d-%02d-%02d %02d:%02d:%02d]",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        return buf;
    }

    std::wstring GetFileName(const std::wstring& path) {
        size_t pos = path.find_last_of(L"\\/");
        return (pos == std::wstring::npos) ? path : path.substr(pos + 1);
    }

    std::wstring ToLower(std::wstring s) {
        std::transform(s.begin(), s.end(), s.begin(), ::towlower);
        return s;
    }

    bool ShouldIgnoreFile(const std::wstring& relativePath) {
        std::wstring lower = ToLower(GetFileName(relativePath));
        if (lower.size() >= 2 && lower[0] == L'~' && lower[1] == L'$') return true;
        if (lower == L"thumbs.db" || lower == L".ds_store" || lower == L"desktop.ini") return true;
        if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, L".tmp") == 0) return true;
        if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, L".swp") == 0) return true;
        return false;
    }

    const wchar_t* ActionToString(DWORD action) {
        switch (action) {
        case FILE_ACTION_ADDED:            return L"ADDED";
        case FILE_ACTION_REMOVED:          return L"REMOVED";
        case FILE_ACTION_MODIFIED:         return L"MODIFIED";
        case FILE_ACTION_RENAMED_OLD_NAME: return L"RENAMED_OLD";
        case FILE_ACTION_RENAMED_NEW_NAME: return L"RENAMED_NEW";
        default:                           return L"UNKNOWN";
        }
    }

    std::string WStringToUtf8(const std::wstring& wstr) {
        if (wstr.empty()) return "";
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), nullptr, 0, nullptr, nullptr);
        if (size_needed <= 0) return "";
        std::string strTo(size_needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), &strTo[0], size_needed, nullptr, nullptr);
        return strTo;
    }

    std::wstring Utf8ToWString(const std::string& str) {
        if (str.empty()) return L"";
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), nullptr, 0);
        if (size_needed <= 0) return L"";
        std::wstring wstrTo(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), &wstrTo[0], size_needed);
        return wstrTo;
    }

    std::wstring UnixToTimestamp(int64_t unixTime) {
        if (unixTime <= 0) return L"—";
        time_t t = (time_t)unixTime;
        struct tm tm = {};
        localtime_s(&tm, &t);
        wchar_t buf[64];
        wcsftime(buf, 64, L"%Y-%m-%d %H:%M:%S", &tm);
        return buf;
    }

    std::wstring FormatFileSize(int64_t bytes) {
        wchar_t buf[64];
        if (bytes < 1024)
            swprintf_s(buf, L"%lld Б", bytes);
        else if (bytes < 1024 * 1024)
            swprintf_s(buf, L"%.1f КБ", bytes / 1024.0);
        else if (bytes < 1024LL * 1024 * 1024)
            swprintf_s(buf, L"%.1f МБ", bytes / (1024.0 * 1024.0));
        else
            swprintf_s(buf, L"%.2f ГБ", bytes / (1024.0 * 1024.0 * 1024.0));
        return buf;
    }

    std::wstring BrowseForFolder(HWND hwndOwner, const std::wstring& title) {
        std::wstring result;

        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        bool needUninit = SUCCEEDED(hr);

        IFileDialog* pfd = nullptr;
        hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&pfd));

        if (SUCCEEDED(hr)) {
            DWORD options = 0;
            pfd->GetOptions(&options);
            pfd->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
            pfd->SetTitle(title.c_str());

            hr = pfd->Show(hwndOwner);
            if (SUCCEEDED(hr)) {
                IShellItem* psi = nullptr;
                hr = pfd->GetResult(&psi);
                if (SUCCEEDED(hr)) {
                    PWSTR path = nullptr;
                    hr = psi->GetDisplayName(SIGDN_FILESYSPATH, &path);
                    if (SUCCEEDED(hr) && path) {
                        result = path;
                        CoTaskMemFree(path);
                    }
                    psi->Release();
                }
            }
            pfd->Release();
        }

        if (needUninit)
            CoUninitialize();

        return result;
    }

} // namespace Utils
