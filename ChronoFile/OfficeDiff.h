#pragma once
#include "OfficeModel.h"
#include <vector>
#include <string>

namespace OfficeDiff {
	std::vector<std::wstring> Flatten(const OfficeDocument& doc);
}
