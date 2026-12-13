#include "OfficeDiff.h"

namespace OfficeDiff {

    std::vector<std::wstring> Flatten(const OfficeDocument& doc) {
        std::vector<std::wstring> lines;
        if (doc.isSpreadsheet) {
            for (const auto& c : doc.cells)
                lines.push_back(c.addr + L" = " + c.value);
            return lines;
        }
        for (const auto& p : doc.paragraphs)
            lines.push_back(p.text);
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
        for (const auto& m : doc.media)
            lines.push_back(L"[image] " + m.name + L" (" + std::to_wstring(m.size) + L" bytes)");
        return lines;
    }

}
