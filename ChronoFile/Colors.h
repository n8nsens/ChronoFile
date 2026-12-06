#pragma once
#include <windows.h>

namespace ChronoFile {
    namespace Colors {

        // Системные цвета (можно расширять под тёмную тему)
        constexpr COLORREF BACKGROUND = RGB(240, 240, 240);
        constexpr COLORREF SIDEBAR_BG = RGB(250, 250, 250);
        constexpr COLORREF CONTENT_BG = RGB(255, 255, 255);
        constexpr COLORREF TOOLBAR_BG = RGB(245, 245, 245);

        // Для Diff (когда будет реализован)
        constexpr COLORREF DIFF_ADDED = RGB(200, 255, 200);  // зелёный
        constexpr COLORREF DIFF_REMOVED = RGB(255, 200, 200);  // красный
        constexpr COLORREF DIFF_CHANGED = RGB(255, 255, 180);  // жёлтый

    } // namespace Colors
} // namespace ChronoFile
