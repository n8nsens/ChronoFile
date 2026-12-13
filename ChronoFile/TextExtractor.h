#pragma once
#include <string>
#include <vector>

namespace TextExtractor {




    std::vector<std::wstring> ExtractLines(const std::wstring& filePath);

    bool IsLikelyTextExtension(const std::wstring& path);
    bool IsOfficeDocument(const std::wstring& path);

}
