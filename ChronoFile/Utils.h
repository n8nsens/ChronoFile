#pragma once
#include <string>
#include <cstdint>
#include <windows.h>

namespace Utils {
    std::wstring GetTimestamp();
    std::wstring GetFileName(const std::wstring& path);
    std::wstring ToLower(std::wstring s);
    bool ShouldIgnoreFile(const std::wstring& relativePath);
    const wchar_t* ActionToString(DWORD action);

    std::string WStringToUtf8(const std::wstring& wstr);
    std::wstring Utf8ToWString(const std::string& str);
    std::wstring UnixToTimestamp(int64_t unixTime);

    // Форматирование размера файла
    std::wstring FormatFileSize(int64_t bytes);

    // Диалог выбора папки (IFileDialog)
    std::wstring BrowseForFolder(HWND hwndOwner, const std::wstring& title);
}
