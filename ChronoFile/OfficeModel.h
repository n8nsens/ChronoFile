#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct OfficeParagraph {
    std::wstring text;
};

struct OfficeTableCell {
    std::wstring text;
};

struct OfficeTableRow {
    std::vector<OfficeTableCell> cells;
};

struct OfficeTable {
    std::vector<OfficeTableRow> rows;
};

struct OfficeMedia {
    std::wstring name;
    int64_t size = 0;
    std::string sha256;
};

struct OfficeCellRef {
    std::wstring addr;
    std::wstring value;
};

struct OfficeDocument {
    std::vector<OfficeParagraph> paragraphs;
    std::vector<OfficeTable> tables;
    std::vector<OfficeMedia> media;
    std::vector<OfficeCellRef> cells;
    bool isSpreadsheet = false;
};

enum class OfficeChangeKind {
    Added,
    Removed,
    Modified
};

struct OfficeChange {
    OfficeChangeKind kind = OfficeChangeKind::Modified;
    std::wstring text;
};
