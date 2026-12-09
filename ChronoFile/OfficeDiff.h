#pragma once
#include "OfficeModel.h"
#include <vector>
#include <string>

namespace OfficeDiff {
    std::vector<OfficeChange> Compare(const OfficeDocument& a, const OfficeDocument& b);
    std::vector<std::wstring> Flatten(const OfficeDocument& doc);
}
