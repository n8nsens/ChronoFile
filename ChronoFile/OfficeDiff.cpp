#include "OfficeDiff.h"
#include <algorithm>
#include <map>
#include <set>
#include <string>

namespace OfficeDiff {
    namespace {

        std::wstring KindPrefix(OfficeChangeKind k) {
            switch (k) {
            case OfficeChangeKind::Added: return L"[+] ";
            case OfficeChangeKind::Removed: return L"[-] ";
            case OfficeChangeKind::Modified: return L"[~] ";
            }
            return L"";
        }

        std::wstring Truncate(const std::wstring& s, size_t maxLen = 80) {
            if (s.size() <= maxLen) return s;
            return s.substr(0, maxLen) + L"...";
        }

        void DiffStringLists(
            const std::vector<std::wstring>& a,
            const std::vector<std::wstring>& b,
            const std::wstring& itemName,
            std::vector<OfficeChange>& out)
        {
            size_t n = a.size() < b.size() ? a.size() : b.size();
            for (size_t i = 0; i < n; ++i) {
                if (a[i] != b[i]) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Modified;
                    ch.text = KindPrefix(ch.kind) + itemName + L" " + std::to_wstring(i + 1) +
                        L": \"" + Truncate(a[i]) + L"\" -> \"" + Truncate(b[i]) + L"\"";
                    out.push_back(ch);
                }
            }
            for (size_t i = n; i < b.size(); ++i) {
                OfficeChange ch;
                ch.kind = OfficeChangeKind::Added;
                ch.text = KindPrefix(ch.kind) + itemName + L" " + std::to_wstring(i + 1) +
                    L": \"" + Truncate(b[i]) + L"\"";
                out.push_back(ch);
            }
            for (size_t i = n; i < a.size(); ++i) {
                OfficeChange ch;
                ch.kind = OfficeChangeKind::Removed;
                ch.text = KindPrefix(ch.kind) + itemName + L" " + std::to_wstring(i + 1) +
                    L": \"" + Truncate(a[i]) + L"\"";
                out.push_back(ch);
            }
        }

        std::wstring TableRowKey(const OfficeTableRow& row) {
            std::wstring s;
            for (size_t i = 0; i < row.cells.size(); ++i) {
                if (i) s += L"|";
                s += row.cells[i].text;
            }
            return s;
        }

        void DiffTables(const OfficeDocument& a, const OfficeDocument& b, std::vector<OfficeChange>& out) {
            size_t tn = a.tables.size() < b.tables.size() ? a.tables.size() : b.tables.size();
            for (size_t t = 0; t < tn; ++t) {
                const auto& ta = a.tables[t];
                const auto& tb = b.tables[t];
                size_t rn = ta.rows.size() < tb.rows.size() ? ta.rows.size() : tb.rows.size();
                for (size_t r = 0; r < rn; ++r) {
                    if (TableRowKey(ta.rows[r]) == TableRowKey(tb.rows[r])) continue;
                    size_t cn = ta.rows[r].cells.size() < tb.rows[r].cells.size()
                        ? ta.rows[r].cells.size() : tb.rows[r].cells.size();
                    for (size_t c = 0; c < cn; ++c) {
                        if (ta.rows[r].cells[c].text == tb.rows[r].cells[c].text) continue;
                        OfficeChange ch;
                        ch.kind = OfficeChangeKind::Modified;
                        ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1) +
                            L", row " + std::to_wstring(r + 1) +
                            L", cell " + std::to_wstring(c + 1) +
                            L": \"" + Truncate(ta.rows[r].cells[c].text) + L"\" -> \"" +
                            Truncate(tb.rows[r].cells[c].text) + L"\"";
                        out.push_back(ch);
                    }
                    for (size_t c = cn; c < tb.rows[r].cells.size(); ++c) {
                        OfficeChange ch;
                        ch.kind = OfficeChangeKind::Added;
                        ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1) +
                            L", row " + std::to_wstring(r + 1) +
                            L", cell " + std::to_wstring(c + 1) +
                            L": \"" + Truncate(tb.rows[r].cells[c].text) + L"\"";
                        out.push_back(ch);
                    }
                    for (size_t c = cn; c < ta.rows[r].cells.size(); ++c) {
                        OfficeChange ch;
                        ch.kind = OfficeChangeKind::Removed;
                        ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1) +
                            L", row " + std::to_wstring(r + 1) +
                            L", cell " + std::to_wstring(c + 1) +
                            L": \"" + Truncate(ta.rows[r].cells[c].text) + L"\"";
                        out.push_back(ch);
                    }
                }
                for (size_t r = rn; r < tb.rows.size(); ++r) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Added;
                    ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1) +
                        L": added row " + std::to_wstring(r + 1);
                    out.push_back(ch);
                }
                for (size_t r = rn; r < ta.rows.size(); ++r) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Removed;
                    ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1) +
                        L": removed row " + std::to_wstring(r + 1);
                    out.push_back(ch);
                }
            }
            for (size_t t = tn; t < b.tables.size(); ++t) {
                OfficeChange ch;
                ch.kind = OfficeChangeKind::Added;
                ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1);
                out.push_back(ch);
            }
            for (size_t t = tn; t < a.tables.size(); ++t) {
                OfficeChange ch;
                ch.kind = OfficeChangeKind::Removed;
                ch.text = KindPrefix(ch.kind) + L"table " + std::to_wstring(t + 1);
                out.push_back(ch);
            }
        }

        void DiffMedia(const OfficeDocument& a, const OfficeDocument& b, std::vector<OfficeChange>& out) {
            std::map<std::wstring, const OfficeMedia*> ma, mb;
            for (const auto& m : a.media) ma[m.name] = &m;
            for (const auto& m : b.media) mb[m.name] = &m;

            for (const auto& kv : mb) {
                auto it = ma.find(kv.first);
                if (it == ma.end()) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Added;
                    ch.text = KindPrefix(ch.kind) + L"image " + kv.first;
                    out.push_back(ch);
                }
                else if (it->second->sha256 != kv.second->sha256) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Modified;
                    ch.text = KindPrefix(ch.kind) + L"image " + kv.first + L" replaced";
                    out.push_back(ch);
                }
            }
            for (const auto& kv : ma) {
                if (mb.find(kv.first) == mb.end()) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Removed;
                    ch.text = KindPrefix(ch.kind) + L"image " + kv.first;
                    out.push_back(ch);
                }
            }
        }

        void DiffCells(const OfficeDocument& a, const OfficeDocument& b, std::vector<OfficeChange>& out) {
            std::map<std::wstring, std::wstring> ma, mb;
            for (const auto& c : a.cells) ma[c.addr] = c.value;
            for (const auto& c : b.cells) mb[c.addr] = c.value;

            std::set<std::wstring> keys;
            for (const auto& kv : ma) keys.insert(kv.first);
            for (const auto& kv : mb) keys.insert(kv.first);

            for (const auto& k : keys) {
                auto ia = ma.find(k);
                auto ib = mb.find(k);
                if (ia == ma.end() && ib != mb.end()) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Added;
                    ch.text = KindPrefix(ch.kind) + k + L" = \"" + Truncate(ib->second) + L"\"";
                    out.push_back(ch);
                }
                else if (ia != ma.end() && ib == mb.end()) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Removed;
                    ch.text = KindPrefix(ch.kind) + k + L" = \"" + Truncate(ia->second) + L"\"";
                    out.push_back(ch);
                }
                else if (ia != ma.end() && ib != mb.end() && ia->second != ib->second) {
                    OfficeChange ch;
                    ch.kind = OfficeChangeKind::Modified;
                    ch.text = KindPrefix(ch.kind) + k + L": \"" + Truncate(ia->second) + L"\" -> \"" + Truncate(ib->second) + L"\"";
                    out.push_back(ch);
                }
            }
        }

    } // namespace

    std::vector<OfficeChange> Compare(const OfficeDocument& a, const OfficeDocument& b) {
        std::vector<OfficeChange> out;
        if (a.isSpreadsheet || b.isSpreadsheet) {
            DiffCells(a, b, out);
            return out;
        }
        std::vector<std::wstring> pa, pb;
        for (const auto& p : a.paragraphs) pa.push_back(p.text);
        for (const auto& p : b.paragraphs) pb.push_back(p.text);
        DiffStringLists(pa, pb, L"paragraph", out);
        DiffTables(a, b, out);
        DiffMedia(a, b, out);
        return out;
    }

    std::vector<std::wstring> Flatten(const OfficeDocument& doc) {
        std::vector<std::wstring> lines;
        if (doc.isSpreadsheet) {
            for (const auto& c : doc.cells)
                lines.push_back(c.addr + L" = " + c.value);
            return lines;
        }
        for (size_t i = 0; i < doc.paragraphs.size(); ++i)
            lines.push_back(doc.paragraphs[i].text);
        for (size_t ti = 0; ti < doc.tables.size(); ++ti) {
            lines.push_back(L"[table " + std::to_wstring(ti + 1) + L"]");
            for (size_t r = 0; r < doc.tables[ti].rows.size(); ++r) {
                std::wstring row;
                for (size_t c = 0; c < doc.tables[ti].rows[r].cells.size(); ++c) {
                    if (c) row += L" | ";
                    row += doc.tables[ti].rows[r].cells[c].text;
                }
                lines.push_back(L"  row " + std::to_wstring(r + 1) + L": " + row);
            }
        }
        for (const auto& m : doc.media) {
            lines.push_back(L"[image] " + m.name + L" (" + std::to_wstring(m.size) + L" bytes)");
        }
        return lines;
    }

} // namespace OfficeDiff
