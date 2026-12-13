#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct OfficeParagraph {
    std::wstring text;
};

struct OfficeCell {
    std::wstring text;
};

struct OfficeTableRow {
    std::vector<OfficeCell> cells;
};

struct OfficeTable {
    std::vector<OfficeTableRow> rows;
};

struct OfficeMedia {
    std::wstring name;
    std::string sha256;
    int64_t size = 0;
};

struct OfficeSpreadsheetCell {
    std::wstring addr;
    std::wstring value;
};

struct OfficeDocument {
    bool isSpreadsheet = false;
    std::vector<OfficeParagraph> paragraphs;
    std::vector<OfficeTable> tables;
    std::vector<OfficeMedia> media;
    std::vector<OfficeSpreadsheetCell> cells;
};
