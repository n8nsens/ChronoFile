#pragma once
#include <string>
#include <vector>

namespace TextExtractor {

    // Извлечь строки текста из файла версии (уже материализованного пути).
    // Поддержка: txt/код, docx (через Word COM или разбор XML внутри ZIP),
    // xlsx (sharedStrings), прочие — пустой вектор (= бинарный).
    std::vector<std::wstring> ExtractLines(const std::wstring& filePath);

    bool IsLikelyTextExtension(const std::wstring& path);
    bool IsOfficeDocument(const std::wstring& path);

} // namespace TextExtractor
