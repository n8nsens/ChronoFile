#include "OfficeParser.h"
#include "Utils.h"
#include "Hasher.h"
#include <windows.h>
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>
#include <map>

namespace OfficeParser {
    namespace {

        std::wstring ToLowerExt(const std::wstring& path) {
            size_t dot = path.find_last_of(L'.');
            if (dot == std::wstring::npos) return L"";
            return Utils::ToLower(path.substr(dot));
        }

        std::wstring DecodeEntities(std::string s) {
            auto rep = [](std::string& t, const std::string& a, const std::string& b) {
                size_t i = 0;
                while ((i = t.find(a, i)) != std::string::npos) {
                    t.replace(i, a.size(), b);
                    i += b.size();
                }
                };
            rep(s, "&lt;", "<");
            rep(s, "&gt;", ">");
            rep(s, "&amp;", "&");
            rep(s, "&quot;", "\"");
            rep(s, "&#39;", "'");
            return Utils::Utf8ToWString(s);
        }

        std::string ReadFileUtf8(const std::wstring& path) {
            HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h == INVALID_HANDLE_VALUE) return {};
            LARGE_INTEGER li = {};
            GetFileSizeEx(h, &li);
            if (li.QuadPart <= 0 || li.QuadPart > 40 * 1024 * 1024) {
                CloseHandle(h);
                return {};
            }
            std::vector<char> buf((size_t)li.QuadPart);
            DWORD rd = 0;
            ReadFile(h, buf.data(), (DWORD)buf.size(), &rd, nullptr);
            CloseHandle(h);
            return std::string(buf.data(), rd);
        }

        bool RunHidden(const std::wstring& cmd, const std::wstring& cwd) {
            STARTUPINFOW si = {};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi = {};
            std::vector<wchar_t> buf(cmd.begin(), cmd.end());
            buf.push_back(0);
            BOOL ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE,
                CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr,
                cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);
            if (!ok) return false;
            WaitForSingleObject(pi.hProcess, 20000);
            DWORD code = 1;
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return code == 0;
        }

        std::wstring MakeTempDir(const wchar_t* tag) {
            wchar_t base[MAX_PATH];
            GetTempPathW(MAX_PATH, base);
            std::wstring dir = std::wstring(base) + tag + std::to_wstring(GetTickCount64());
            CreateDirectoryW(dir.c_str(), nullptr);
            return dir;
        }

        void DeleteTreeRough(const std::wstring& dir) {
            std::wstring pattern = dir + L"\\*";
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE) {
                RemoveDirectoryW(dir.c_str());
                return;
            }
            do {
                if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
                std::wstring full = dir + L"\\" + fd.cFileName;
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    DeleteTreeRough(full);
                }
                else {
                    SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                    DeleteFileW(full.c_str());
                }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
            RemoveDirectoryW(dir.c_str());
        }

        bool TagNameExact(const std::string& xml, size_t openBracket, const char* tag) {
            size_t n = strlen(tag);
            if (openBracket + 1 + n > xml.size()) return false;
            if (xml.compare(openBracket + 1, n, tag) != 0) return false;
            char c = xml[openBracket + 1 + n];
            return c == '>' || c == ' ' || c == '/' || c == '\t' || c == '\n' || c == '\r';
        }

        std::wstring StripTags(std::string s) {
            std::string out;
            out.reserve(s.size());
            bool inTag = false;
            for (char ch : s) {
                if (ch == '<') { inTag = true; continue; }
                if (ch == '>') { inTag = false; continue; }
                if (!inTag) out.push_back(ch);
            }
            return DecodeEntities(out);
        }

        std::wstring ExtractInnerText(const std::string& xml, size_t from, size_t to, const char* tag) {
            std::wstring acc;
            std::string open = std::string("<") + tag;
            size_t p = from;
            while (p < to) {
                size_t s = xml.find(open, p);
                if (s == std::string::npos || s >= to) break;
                if (!TagNameExact(xml, s, tag)) {
                    p = s + open.size();
                    continue;
                }
                size_t gt = xml.find('>', s);
                if (gt == std::string::npos || gt >= to) break;
                if (gt > 0 && xml[gt - 1] == '/') { p = gt + 1; continue; }
                std::string close = std::string("</") + tag + ">";
                size_t e = xml.find(close, gt);
                if (e == std::string::npos || e >= to) break;
                std::string piece = xml.substr(gt + 1, e - (gt + 1));
                if (piece.find('<') != std::string::npos)
                    acc += StripTags(piece);
                else
                    acc += DecodeEntities(piece);
                p = e + close.size();
            }
            return acc;
        }

        std::wstring ParagraphText(const std::string& xml, size_t from, size_t to) {
            return ExtractInnerText(xml, from, to, "w:t");
        }

        OfficeTable ParseTable(const std::string& xml, size_t from, size_t to) {
            OfficeTable table;
            size_t p = from;
            while (p < to) {
                size_t rs = xml.find("<w:tr", p);
                if (rs == std::string::npos || rs >= to) break;
                size_t rgt = xml.find('>', rs);
                if (rgt == std::string::npos) break;
                size_t re = xml.find("</w:tr>", rgt);
                if (re == std::string::npos) break;

                OfficeTableRow row;
                size_t q = rgt;
                while (q < re) {
                    size_t cs = xml.find("<w:tc", q);
                    if (cs == std::string::npos || cs >= re) break;
                    size_t cgt = xml.find('>', cs);
                    if (cgt == std::string::npos) break;
                    size_t ce = xml.find("</w:tc>", cgt);
                    if (ce == std::string::npos) break;
                    OfficeTableCell cell;
                    cell.text = ParagraphText(xml, cgt, ce);
                    row.cells.push_back(cell);
                    q = ce + 7;
                }
                table.rows.push_back(row);
                p = re + 7;
            }
            return table;
        }

        void ParseDocumentXml(const std::string& xml, OfficeDocument& doc) {
            size_t body = xml.find("<w:body");
            size_t endBody = xml.find("</w:body>");
            if (body == std::string::npos) body = 0;
            if (endBody == std::string::npos) endBody = xml.size();

            size_t p = body;
            while (p < endBody) {
                size_t tbl = xml.find("<w:tbl", p);
                size_t para = xml.find("<w:p", p);
                if (tbl == std::string::npos && para == std::string::npos) break;

                bool isTable = false;
                size_t start = 0;
                if (tbl != std::string::npos && (para == std::string::npos || tbl < para)) {
                    isTable = true;
                    start = tbl;
                }
                else {
                    start = para;
                }

                if (isTable) {
                    size_t gt = xml.find('>', start);
                    size_t te = xml.find("</w:tbl>", gt);
                    if (te == std::string::npos) break;
                    doc.tables.push_back(ParseTable(xml, gt, te));
                    p = te + 8;
                }
                else {
                    size_t gt = xml.find('>', start);
                    if (gt == std::string::npos) break;
                    if (xml[gt - 1] == '/') { p = gt + 1; continue; }
                    size_t pe = xml.find("</w:p>", gt);
                    if (pe == std::string::npos) break;
                    if (start > body) {
                        size_t parentTbl = xml.rfind("<w:tbl", start);
                        size_t parentTc = xml.rfind("<w:tc", start);
                        if (parentTbl != std::string::npos && parentTbl > p - 10000) {
                            size_t tblEnd = xml.find("</w:tbl>", parentTbl);
                            if (tblEnd != std::string::npos && start < tblEnd) {
                                p = pe + 6;
                                continue;
                            }
                        }
                    }
                    std::wstring text = ParagraphText(xml, gt, pe);
                    bool insideTable = false;
                    size_t lastTbl = xml.rfind("<w:tbl", start);
                    if (lastTbl != std::string::npos) {
                        size_t lastTblEnd = xml.find("</w:tbl>", lastTbl);
                        if (lastTblEnd != std::string::npos && start < lastTblEnd)
                            insideTable = true;
                    }
                    if (!insideTable) {
                        OfficeParagraph pr;
                        pr.text = text;
                        doc.paragraphs.push_back(pr);
                    }
                    p = pe + 6;
                }
            }
        }

        void CollectMedia(const std::wstring& mediaDir, OfficeDocument& doc) {
            std::wstring pattern = mediaDir + L"\\*";
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE) return;
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                OfficeMedia m;
                m.name = fd.cFileName;
                std::wstring full = mediaDir + L"\\" + fd.cFileName;
                HANDLE hf = CreateFileW(full.c_str(), GENERIC_READ, FILE_SHARE_READ,
                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (hf != INVALID_HANDLE_VALUE) {
                    LARGE_INTEGER li = {};
                    GetFileSizeEx(hf, &li);
                    m.size = li.QuadPart;
                    CloseHandle(hf);
                }
                std::wstring hash = Hasher::ComputeSHA256(full);
                m.sha256 = Utils::WStringToUtf8(hash);
                doc.media.push_back(m);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
            std::sort(doc.media.begin(), doc.media.end(),
                [](const OfficeMedia& a, const OfficeMedia& b) { return a.name < b.name; });
        }

        std::map<int, std::wstring> ParseSharedStrings(const std::string& xml) {
            std::map<int, std::wstring> map;
            size_t p = 0;
            int idx = 0;
            while (true) {
                size_t s = xml.find("<si", p);
                if (s == std::string::npos) break;
                size_t gt = xml.find('>', s);
                if (gt == std::string::npos) break;
                if (xml[gt - 1] == '/') { p = gt + 1; ++idx; continue; }
                size_t e = xml.find("</si>", gt);
                if (e == std::string::npos) break;
                std::wstring text = ExtractInnerText(xml, gt, e, "t");
                map[idx] = text;
                ++idx;
                p = e + 5;
            }
            return map;
        }

        std::wstring ColRowToAddr(int col, int row) {
            std::wstring addr;
            int c = col;
            while (c >= 0) {
                addr.insert(addr.begin(), (wchar_t)(L'A' + (c % 26)));
                c = c / 26 - 1;
            }
            addr += std::to_wstring(row);
            return addr;
        }

        void ParseSheet(const std::string& xml, const std::map<int, std::wstring>& sst, OfficeDocument& doc) {
            size_t p = 0;
            while (true) {
                size_t cs = xml.find("<c ", p);
                if (cs == std::string::npos) cs = xml.find("<c>", p);
                if (cs == std::string::npos) break;
                size_t gt = xml.find('>', cs);
                if (gt == std::string::npos) break;

                size_t tagEnd = gt;
                std::string openTag = xml.substr(cs, tagEnd - cs + 1);

                std::string ref;
                size_t rPos = openTag.find("r=\"");
                if (rPos != std::string::npos) {
                    size_t r2 = openTag.find('"', rPos + 3);
                    if (r2 != std::string::npos)
                        ref = openTag.substr(rPos + 3, r2 - (rPos + 3));
                }

                bool isShared = openTag.find("t=\"s\"") != std::string::npos;
                bool isInline = openTag.find("t=\"inlineStr\"") != std::string::npos;

                size_t ce;
                if (!openTag.empty() && openTag.back() == '>' && openTag.size() >= 2 && openTag[openTag.size() - 2] == '/') {
                    p = gt + 1;
                    continue;
                }
                ce = xml.find("</c>", gt);
                if (ce == std::string::npos) break;

                std::wstring value;
                if (isInline) {
                    value = ExtractInnerText(xml, gt, ce, "t");
                }
                else {
                    size_t vs = xml.find("<v>", gt);
                    if (vs != std::string::npos && vs < ce) {
                        size_t ve = xml.find("</v>", vs);
                        if (ve != std::string::npos && ve < ce) {
                            std::string raw = xml.substr(vs + 3, ve - (vs + 3));
                            if (isShared) {
                                int idx = atoi(raw.c_str());
                                auto it = sst.find(idx);
                                if (it != sst.end()) value = it->second;
                                else value = Utils::Utf8ToWString(raw);
                            }
                            else {
                                value = Utils::Utf8ToWString(raw);
                            }
                        }
                    }
                }

                if (!ref.empty()) {
                    OfficeCellRef cell;
                    cell.addr = Utils::Utf8ToWString(ref);
                    cell.value = value;
                    doc.cells.push_back(cell);
                }
                p = ce + 4;
            }
            std::sort(doc.cells.begin(), doc.cells.end(),
                [](const OfficeCellRef& a, const OfficeCellRef& b) { return a.addr < b.addr; });
        }

        OfficeDocument ParseDocx(const std::wstring& path) {
            OfficeDocument doc;
            std::wstring work = MakeTempDir(L"cf_docx_");
            std::wstring zipCopy = work + L"\\doc.zip";
            if (!CopyFileW(path.c_str(), zipCopy.c_str(), FALSE)) {
                DeleteTreeRough(work);
                return doc;
            }

            std::wstring cmd = L"tar -xf \"" + zipCopy + L"\" -C \"" + work + L"\"";
            if (!RunHidden(cmd, work)) {
                DeleteTreeRough(work);
                return doc;
            }

            std::string xml = ReadFileUtf8(work + L"\\word\\document.xml");
            if (!xml.empty())
                ParseDocumentXml(xml, doc);

            CollectMedia(work + L"\\word\\media", doc);
            DeleteTreeRough(work);
            return doc;
        }

        OfficeDocument ParseXlsx(const std::wstring& path) {
            OfficeDocument doc;
            doc.isSpreadsheet = true;
            std::wstring work = MakeTempDir(L"cf_xlsx_");
            std::wstring zipCopy = work + L"\\book.zip";
            if (!CopyFileW(path.c_str(), zipCopy.c_str(), FALSE)) {
                DeleteTreeRough(work);
                return doc;
            }
            std::wstring cmd = L"tar -xf \"" + zipCopy + L"\" -C \"" + work + L"\"";
            if (!RunHidden(cmd, work)) {
                DeleteTreeRough(work);
                return doc;
            }

            std::map<int, std::wstring> sst;
            std::string sstXml = ReadFileUtf8(work + L"\\xl\\sharedStrings.xml");
            if (!sstXml.empty())
                sst = ParseSharedStrings(sstXml);

            std::string sheet = ReadFileUtf8(work + L"\\xl\\worksheets\\sheet1.xml");
            if (!sheet.empty())
                ParseSheet(sheet, sst, doc);

            DeleteTreeRough(work);
            return doc;
        }

    } // namespace

    bool IsOfficePath(const std::wstring& path) {
        std::wstring e = ToLowerExt(path);
        return e == L".docx" || e == L".xlsx";
    }

    OfficeDocument ParseFile(const std::wstring& path) {
        std::wstring e = ToLowerExt(path);
        if (e == L".docx") return ParseDocx(path);
        if (e == L".xlsx") return ParseXlsx(path);
        return {};
    }

} // namespace OfficeParser
