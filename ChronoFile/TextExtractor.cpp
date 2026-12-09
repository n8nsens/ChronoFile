#include "TextExtractor.h"
#include "Utils.h"
#include <windows.h>
#include <ole2.h>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <string>
#include <cstring>
#include <fstream>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace TextExtractor {
    namespace {

        std::wstring ToLowerExt(const std::wstring& path) {
            size_t dot = path.find_last_of(L'.');
            if (dot == std::wstring::npos) return L"";
            return Utils::ToLower(path.substr(dot));
        }

        std::vector<std::wstring> SplitLines(const std::wstring& text) {
            std::vector<std::wstring> lines;
            std::wstring cur;
            for (wchar_t ch : text) {
                if (ch == L'\n') {
                    if (!cur.empty() && cur.back() == L'\r') cur.pop_back();
                    lines.push_back(cur);
                    cur.clear();
                }
                else if (ch != L'\r') {
                    cur += ch;
                }
            }
            if (!cur.empty()) lines.push_back(cur);
            return lines;
        }

        std::wstring DecodeXmlEntities(std::string piece) {
            auto replaceAll = [](std::string& s, const std::string& a, const std::string& b) {
                size_t i = 0;
                while ((i = s.find(a, i)) != std::string::npos) {
                    s.replace(i, a.size(), b);
                    i += b.size();
                }
                };
            replaceAll(piece, "&lt;", "<");
            replaceAll(piece, "&gt;", ">");
            replaceAll(piece, "&amp;", "&");
            replaceAll(piece, "&quot;", "\"");
            replaceAll(piece, "&#39;", "'");
            return Utils::Utf8ToWString(piece);
        }

        std::wstring ExtractTextFromDocumentXml(const std::string& xml) {
            std::wstring result;
            size_t p = 0;
            while (true) {
                size_t start = xml.find("<w:t", p);
                if (start == std::string::npos) break;
                size_t gt = xml.find('>', start);
                if (gt == std::string::npos) break;
                if (gt > 0 && xml[gt - 1] == '/') { p = gt + 1; continue; }
                size_t end = xml.find("</w:t>", gt);
                if (end == std::string::npos) break;
                std::string piece = xml.substr(gt + 1, end - (gt + 1));
                result += DecodeXmlEntities(piece);
                p = end + 6;

                size_t nearby = xml.find("</w:p>", p);
                size_t nextT = xml.find("<w:t", p);
                if (nearby != std::string::npos && (nextT == std::string::npos || nearby < nextT)) {
                    result += L"\n";
                }
            }
            return result;
        }

        std::vector<std::wstring> ReadPlainText(const std::wstring& path) {
            std::vector<std::wstring> empty;
            HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ,
                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE) return empty;

            LARGE_INTEGER li = {};
            GetFileSizeEx(hFile, &li);
            if (li.QuadPart <= 0 || li.QuadPart > 20 * 1024 * 1024) {
                CloseHandle(hFile);
                return empty;
            }

            std::vector<char> buf((size_t)li.QuadPart);
            DWORD read = 0;
            ReadFile(hFile, buf.data(), (DWORD)buf.size(), &read, nullptr);
            CloseHandle(hFile);

            if (read >= 2 && (unsigned char)buf[0] == 0xFF && (unsigned char)buf[1] == 0xFE) {
                const wchar_t* w = reinterpret_cast<const wchar_t*>(buf.data() + 2);
                size_t n = (read - 2) / sizeof(wchar_t);
                return SplitLines(std::wstring(w, n));
            }

            int nulls = 0;
            for (DWORD i = 0; i < read && i < 4096; ++i)
                if (buf[i] == 0) nulls++;
            if (nulls > 8) return empty;

            size_t start = 0;
            if (read >= 3 && (unsigned char)buf[0] == 0xEF &&
                (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
                start = 3;

            std::string content(buf.data() + start, buf.data() + read);
            return SplitLines(Utils::Utf8ToWString(content));
        }

        // Распаковать DOCX через tar.exe (Win10+ умеет ZIP) → word/document.xml
        std::vector<std::wstring> ExtractDocxViaTar(const std::wstring& path) {
            wchar_t tempPath[MAX_PATH];
            GetTempPathW(MAX_PATH, tempPath);
            std::wstring workDir = std::wstring(tempPath) + L"chronofile_docx_" + std::to_wstring(GetTickCount64());
            CreateDirectoryW(workDir.c_str(), nullptr);

            std::wstring zipCopy = workDir + L"\\doc.zip";
            if (!CopyFileW(path.c_str(), zipCopy.c_str(), FALSE)) {
                RemoveDirectoryW(workDir.c_str());
                return {};
            }

            // tar -xf doc.zip word/document.xml
            std::wstring cmd = L"tar -xf \"" + zipCopy + L"\" -C \"" + workDir + L"\" word/document.xml";

            STARTUPINFOW si = {};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi = {};

            std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
            cmdBuf.push_back(0);

            BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | DETACHED_PROCESS, nullptr, workDir.c_str(), &si, &pi);
            if (!ok) {
                DeleteFileW(zipCopy.c_str());
                RemoveDirectoryW(workDir.c_str());
                return {};
            }

            WaitForSingleObject(pi.hProcess, 15000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);

            std::wstring xmlPath = workDir + L"\\word\\document.xml";
            auto lines = ReadPlainText(xmlPath); // as binary-safe read into string

            // Перечитаем как UTF-8 XML
            HANDLE h = CreateFileW(xmlPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            std::vector<std::wstring> result;
            if (h != INVALID_HANDLE_VALUE) {
                LARGE_INTEGER li = {};
                GetFileSizeEx(h, &li);
                if (li.QuadPart > 0 && li.QuadPart < 30 * 1024 * 1024) {
                    std::vector<char> buf((size_t)li.QuadPart);
                    DWORD rd = 0;
                    ReadFile(h, buf.data(), (DWORD)buf.size(), &rd, nullptr);
                    std::string xml(buf.data(), rd);
                    result = SplitLines(ExtractTextFromDocumentXml(xml));
                }
                CloseHandle(h);
            }

            // cleanup
            DeleteFileW(xmlPath.c_str());
            RemoveDirectoryW((workDir + L"\\word").c_str());
            DeleteFileW(zipCopy.c_str());
            RemoveDirectoryW(workDir.c_str());

            return result;
        }

        std::vector<std::wstring> ExtractXlsxViaTar(const std::wstring& path) {
            wchar_t tempPath[MAX_PATH];
            GetTempPathW(MAX_PATH, tempPath);
            std::wstring workDir = std::wstring(tempPath) + L"chronofile_xlsx_" + std::to_wstring(GetTickCount64());
            CreateDirectoryW(workDir.c_str(), nullptr);

            std::wstring zipCopy = workDir + L"\\book.zip";
            if (!CopyFileW(path.c_str(), zipCopy.c_str(), FALSE)) {
                RemoveDirectoryW(workDir.c_str());
                return {};
            }

            std::wstring cmd = L"tar -xf \"" + zipCopy + L"\" -C \"" + workDir + L"\" xl/sharedStrings.xml";
            STARTUPINFOW si = {};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi = {};
            std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
            cmdBuf.push_back(0);

            if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | DETACHED_PROCESS, nullptr, workDir.c_str(), &si, &pi)) {
                DeleteFileW(zipCopy.c_str());
                RemoveDirectoryW(workDir.c_str());
                return {};
            }
            WaitForSingleObject(pi.hProcess, 15000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);

            std::wstring xmlPath = workDir + L"\\xl\\sharedStrings.xml";
            std::vector<std::wstring> result;
            HANDLE h = CreateFileW(xmlPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                LARGE_INTEGER li = {};
                GetFileSizeEx(h, &li);
                if (li.QuadPart > 0 && li.QuadPart < 30 * 1024 * 1024) {
                    std::vector<char> buf((size_t)li.QuadPart);
                    DWORD rd = 0;
                    ReadFile(h, buf.data(), (DWORD)buf.size(), &rd, nullptr);
                    std::string xml(buf.data(), rd);
                    std::wstring acc;
                    size_t p = 0;
                    while (true) {
                        size_t s = xml.find("<t", p);
                        if (s == std::string::npos) break;
                        size_t gt = xml.find('>', s);
                        if (gt == std::string::npos) break;
                        if (xml[gt - 1] == '/') { p = gt + 1; continue; }
                        size_t e = xml.find("</t>", gt);
                        if (e == std::string::npos) break;
                        acc += DecodeXmlEntities(xml.substr(gt + 1, e - (gt + 1)));
                        acc += L"\n";
                        p = e + 4;
                    }
                    result = SplitLines(acc);
                }
                CloseHandle(h);
            }

            DeleteFileW(xmlPath.c_str());
            RemoveDirectoryW((workDir + L"\\xl").c_str());
            DeleteFileW(zipCopy.c_str());
            RemoveDirectoryW(workDir.c_str());
            return result;
        }

    } // namespace

    bool IsLikelyTextExtension(const std::wstring& path) {
        std::wstring e = ToLowerExt(path);
        static const wchar_t* textExts[] = {
            L".txt", L".md", L".csv", L".log", L".json", L".xml", L".html", L".htm",
            L".cpp", L".c", L".h", L".hpp", L".cc", L".cs", L".py", L".js", L".ts",
            L".java", L".go", L".rs", L".sql", L".yml", L".yaml", L".ini", L".cfg",
            L".cmake", L".rtf", L".tex", L".css", L".scss"
        };
        for (auto* x : textExts)
            if (e == x) return true;
        return false;
    }

    bool IsOfficeDocument(const std::wstring& path) {
        std::wstring e = ToLowerExt(path);
        return e == L".docx" || e == L".doc" || e == L".xlsx" || e == L".xls" ||
            e == L".pptx" || e == L".rtf";
    }

    std::vector<std::wstring> ExtractLines(const std::wstring& filePath) {
        std::wstring e = ToLowerExt(filePath);

        if (e == L".docx") {
            auto lines = ExtractDocxViaTar(filePath);
            if (!lines.empty()) return lines;
            return {};
        }
        if (e == L".xlsx") {
            auto lines = ExtractXlsxViaTar(filePath);
            if (!lines.empty()) return lines;
            return {};
        }
        if (e == L".doc" || e == L".xls" || e == L".pptx") {
            // старые OLE-форматы без tar
            return {};
        }

        if (IsLikelyTextExtension(filePath) || e.empty()) {
            return ReadPlainText(filePath);
        }

        // последняя попытка — как текст
        return ReadPlainText(filePath);
    }

} // namespace TextExtractor
