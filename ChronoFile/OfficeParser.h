#pragma once
#include "OfficeModel.h"
#include <string>

namespace OfficeParser {
    OfficeDocument ParseFile(const std::wstring& path);
    bool IsOfficePath(const std::wstring& path);
}
