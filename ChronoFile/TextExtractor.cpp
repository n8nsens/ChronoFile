#include "TextExtractor.h"
#include "Utils.h"
#include <windows.h>
#include <ole2.h>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <string>
#include <cstring>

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

            // UTF-16 LE BOM
            if (read >= 2 && (unsigned char)buf[0] == 0xFF && (unsigned char)buf[1] == 0xFE) {
                const wchar_t* w = reinterpret_cast<const wchar_t*>(buf.data() + 2);
                size_t n = (read - 2) / sizeof(wchar_t);
                return SplitLines(std::wstring(w, n));
            }

            // null bytes → binary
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

        // --- Минимальный разбор ZIP: найти файл и вернуть сырые данные (store или raw) ---
#pragma pack(push, 1)
        struct ZipLocalHeader {
            uint32_t signature;
            uint16_t ver, flags, method, time, date;
            uint32_t crc, compSize, uncompSize;
            uint16_t nameLen, extraLen;
        };
#pragma pack(pop)

        // Хранилище без сжатия (method 0) — редко, но бывает
        bool ZipExtractStored(const std::vector<uint8_t>& zip, const char* entryName,
            std::vector<uint8_t>& out)
        {
            size_t pos = 0;
            const size_t n = zip.size();
            while (pos + sizeof(ZipLocalHeader) < n) {
                ZipLocalHeader h;
                memcpy(&h, zip.data() + pos, sizeof(h));
                if (h.signature != 0x04034b50) break;
                pos += sizeof(ZipLocalHeader);
                if (pos + h.nameLen + h.extraLen > n) break;
                std::string name(reinterpret_cast<const char*>(zip.data() + pos), h.nameLen);
                pos += h.nameLen + h.extraLen;

                if (name == entryName) {
                    if (h.method == 0 && pos + h.compSize <= n) {
                        out.assign(zip.data() + pos, zip.data() + pos + h.compSize);
                        return true;
                    }
                    // method 8 = deflate — ниже через Word COM / raw scan
                    if (h.method == 8 && pos + h.compSize <= n) {
                        out.assign(zip.data() + pos, zip.data() + pos + h.compSize);
                        // помечаем как сжатый: первый байт спец. — вызывающий отличит по method
                        return false; // сигнализируем что нужен inflate
                    }
                    return false;
                }
                if (h.flags & 0x08) {
                    // data descriptor — сложно, пропускаем надёжный путь
                    break;
                }
                pos += h.compSize;
            }
            return false;
        }

        // Вытащить текст из XML OOXML: содержимое <w:t>...</w:t> и <a:t>
        std::wstring ExtractTextFromOoxmlXml(const std::string& xml) {
            std::wstring result;
            auto pull = [&](const std::string& openTag) {
                size_t p = 0;
                const std::string closeTag = "</" + openTag.substr(1); // <w:t -> </w:t
                // openTag like "w:t" — ищем <w:t ...> or <w:t>
                std::string pattern = "<" + openTag;
                while (true) {
                    size_t start = xml.find(pattern, p);
                    if (start == std::string::npos) break;
                    size_t gt = xml.find('>', start);
                    if (gt == std::string::npos) break;
                    // self-closing
                    if (xml[gt - 1] == '/') {
                        p = gt + 1;
                        continue;
                    }
                    size_t end = xml.find("</" + openTag + ">", gt);
                    if (end == std::string::npos) break;
                    std::string piece = xml.substr(gt + 1, end - (gt + 1));
                    // decode minimal entities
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

                    if (!result.empty() && !piece.empty()) {
                        // параграфы: если перед этим был </w:p>, уже добавим перевод строки отдельно
                    }
                    result += Utils::Utf8ToWString(piece);
                    p = end + openTag.size() + 3;
                }
                };

            // Параграфы — вставим \n при </w:p>
            std::string work = xml;
            size_t p = 0;
            while (true) {
                size_t start = work.find("<w:t", p);
                if (start == std::string::npos) break;
                size_t gt = work.find('>', start);
                if (gt == std::string::npos) break;
                if (work[gt - 1] == '/') { p = gt + 1; continue; }
                size_t end = work.find("</w:t>", gt);
                if (end == std::string::npos) break;
                std::string piece = work.substr(gt + 1, end - (gt + 1));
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
                result += Utils::Utf8ToWString(piece);
                p = end + 6;

                // если следом скоро </w:p> — новая строка
                size_t nearby = work.find("</w:p>", p);
                size_t nextT = work.find("<w:t", p);
                if (nearby != std::string::npos && (nextT == std::string::npos || nearby < nextT)) {
                    result += L"\n";
                }
            }
            return result;
        }

        // Сырой скан всего ZIP на XML-фрагменты <w:t> (работает даже на deflate-потоке частично —
        // но надёжнее: Word COM). Здесь читаем uncompressed XML если store, иначе сканируем весь файл.
        std::vector<std::wstring> ExtractDocxRawScan(const std::wstring& path) {
            HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE) return {};

            LARGE_INTEGER li = {};
            GetFileSizeEx(hFile, &li);
            if (li.QuadPart <= 0 || li.QuadPart > 40 * 1024 * 1024) {
                CloseHandle(hFile);
                return {};
            }
            std::vector<uint8_t> data((size_t)li.QuadPart);
            DWORD rd = 0;
            ReadFile(hFile, data.data(), (DWORD)data.size(), &rd, nullptr);
            CloseHandle(hFile);
            data.resize(rd);

            // Попробуем stored entry
            std::vector<uint8_t> xmlBytes;
            if (ZipExtractStored(data, "word/document.xml", xmlBytes) && !xmlBytes.empty()) {
                std::string xml(xmlBytes.begin(), xmlBytes.end());
                return SplitLines(ExtractTextFromOoxmlXml(xml));
            }

            // Fallback: поиск UTF-8 строк между > и < рядом с w:t в сыром файле
            // (для deflate часто всё же видны литералы текста)
            std::string raw(data.begin(), data.end());
            std::wstring text = ExtractTextFromOoxmlXml(raw);
            if (text.find_first_not_of(L" \t\n\r") == std::wstring::npos)
                return {};
            return SplitLines(text);
        }

        // Word COM: SaveAs plain text во временный файл
        std::vector<std::wstring> ExtractViaWordCom(const std::wstring& path) {
            std::vector<std::wstring> result;
            HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            bool needUninit = SUCCEEDED(hrInit);

            CLSID clsid;
            HRESULT hr = CLSIDFromProgID(L"Word.Application", &clsid);
            if (FAILED(hr)) {
                if (needUninit) CoUninitialize();
                return result;
            }

            IDispatch* app = nullptr;
            hr = CoCreateInstance(clsid, nullptr, CLSCTX_LOCAL_SERVER, IID_IDispatch, (void**)&app);
            if (FAILED(hr) || !app) {
                if (needUninit) CoUninitialize();
                return result;
            }

            auto invoke0 = [](IDispatch* obj, OLECHAR* name, WORD flags, VARIANT* ret) -> HRESULT {
                DISPID id;
                HRESULT h = obj->GetIDsOfNames(IID_NULL, &name, 1, LOCALE_USER_DEFAULT, &id);
                if (FAILED(h)) return h;
                DISPPARAMS dp = { nullptr, nullptr, 0, 0 };
                return obj->Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, flags, &dp, ret, nullptr, nullptr);
                };

            auto putBool = [](IDispatch* obj, OLECHAR* name, VARIANT_BOOL v) {
                DISPID id, put = DISPID_PROPERTYPUT;
                if (FAILED(obj->GetIDsOfNames(IID_NULL, &name, 1, LOCALE_USER_DEFAULT, &id))) return;
                VARIANT arg; VariantInit(&arg); arg.vt = VT_BOOL; arg.boolVal = v;
                DISPPARAMS dp = { &arg, &put, 1, 1 };
                obj->Invoke(id, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_PROPERTYPUT, &dp, nullptr, nullptr, nullptr);
                };

            putBool(app, const_cast<OLECHAR*>(L"Visible"), VARIANT_FALSE);
            putBool(app, const_cast<OLECHAR*>(L"DisplayAlerts"), VARIANT_FALSE);

            // Documents
            VARIANT docsV; VariantInit(&docsV);
            if (FAILED(invoke0(app, const_cast<OLECHAR*>(L"Documents"), DISPATCH_PROPERTYGET, &docsV)) || docsV.vt != VT_DISPATCH) {
                app->Release();
                if (needUninit) CoUninitialize();
                return result;
            }
            IDispatch* docs = docsV.pdispVal;

            // Open(path)
            DISPID openId;
            OLECHAR* openName = const_cast<OLECHAR*>(L"Open");
            hr = docs->GetIDsOfNames(IID_NULL, &openName, 1, LOCALE_USER_DEFAULT, &openId);
            VARIANT docV; VariantInit(&docV);
            if (SUCCEEDED(hr)) {
                VARIANT arg; VariantInit(&arg);
                arg.vt = VT_BSTR;
                arg.bstrVal = SysAllocString(path.c_str());
                DISPPARAMS dp = { &arg, nullptr, 1, 0 };
                hr = docs->Invoke(openId, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &dp, &docV, nullptr, nullptr);
                VariantClear(&arg);
            }

            if (SUCCEEDED(hr) && docV.vt == VT_DISPATCH && docV.pdispVal) {
                IDispatch* doc = docV.pdispVal;

                // Content.Text
                VARIANT contentV; VariantInit(&contentV);
                if (SUCCEEDED(invoke0(doc, const_cast<OLECHAR*>(L"Content"), DISPATCH_PROPERTYGET, &contentV)) &&
                    contentV.vt == VT_DISPATCH && contentV.pdispVal) {
                    VARIANT textV; VariantInit(&textV);
                    if (SUCCEEDED(invoke0(contentV.pdispVal, const_cast<OLECHAR*>(L"Text"), DISPATCH_PROPERTYGET, &textV)) &&
                        textV.vt == VT_BSTR && textV.bstrVal) {
                        result = SplitLines(std::wstring(textV.bstrVal));
                    }
                    VariantClear(&textV);
                    contentV.pdispVal->Release();
                }

                // Close(false)
                DISPID closeId;
                OLECHAR* closeName = const_cast<OLECHAR*>(L"Close");
                if (SUCCEEDED(doc->GetIDsOfNames(IID_NULL, &closeName, 1, LOCALE_USER_DEFAULT, &closeId))) {
                    VARIANT arg; VariantInit(&arg); arg.vt = VT_BOOL; arg.boolVal = VARIANT_FALSE;
                    DISPPARAMS dp = { &arg, nullptr, 1, 0 };
                    doc->Invoke(closeId, IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &dp, nullptr, nullptr, nullptr);
                }
                doc->Release();
            }

            // Quit
            invoke0(app, const_cast<OLECHAR*>(L"Quit"), DISPATCH_METHOD, nullptr);
            docs->Release();
            app->Release();
            if (needUninit) CoUninitialize();
            return result;
        }

        std::vector<std::wstring> ExtractXlsxSharedStrings(const std::wstring& path) {
            // Сырой скан <t>...</t> в xlsx ZIP
            HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE) return {};
            LARGE_INTEGER li = {};
            GetFileSizeEx(hFile, &li);
            if (li.QuadPart <= 0 || li.QuadPart > 40 * 1024 * 1024) { CloseHandle(hFile); return {}; }
            std::vector<char> data((size_t)li.QuadPart);
            DWORD rd = 0;
            ReadFile(hFile, data.data(), (DWORD)data.size(), &rd, nullptr);
            CloseHandle(hFile);
            std::string raw(data.data(), rd);

            std::wstring acc;
            size_t p = 0;
            while (true) {
                size_t s = raw.find("<t", p);
                if (s == std::string::npos) break;
                size_t gt = raw.find('>', s);
                if (gt == std::string::npos) break;
                if (raw[gt - 1] == '/') { p = gt + 1; continue; }
                size_t e = raw.find("</t>", gt);
                if (e == std::string::npos) break;
                std::string piece = raw.substr(gt + 1, e - (gt + 1));
                acc += Utils::Utf8ToWString(piece);
                acc += L"\n";
                p = e + 4;
            }
            if (acc.empty()) return {};
            return SplitLines(acc);
        }

    } // namespace

    bool IsLikelyTextExtension(const std::wstring& path) {
        std::wstring e = ToLowerExt(path);
        static const wchar_t* textExts[] = {
            L".txt", L".md", L".csv", L".log", L".json", L".xml", L".html", L".htm",
            L".cpp", L".c", L".h", L".hpp", L".cc", L".cs", L".py", L".js", L".ts",
            L".java", L".go", L".rs", L".sql", L".yml", L".yaml", L".ini", L".cfg",
            L".cmake", L".txt", L".rtf"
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

        if (e == L".docx" || e == L".doc") {
            // 1) Word COM (лучше всего)
            auto lines = ExtractViaWordCom(filePath);
            if (!lines.empty()) return lines;
            // 2) Сырой разбор OOXML
            lines = ExtractDocxRawScan(filePath);
            if (!lines.empty()) return lines;
            return {};
        }

        if (e == L".xlsx" || e == L".xls") {
            auto lines = ExtractXlsxSharedStrings(filePath);
            if (!lines.empty()) return lines;
            return {};
        }

        if (IsLikelyTextExtension(filePath) || e.empty()) {
            return ReadPlainText(filePath);
        }

        // Попытка как текст
        auto lines = ReadPlainText(filePath);
        return lines;
    }

} // namespace TextExtractor
