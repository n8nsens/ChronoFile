#pragma once

namespace ChronoFile {
    namespace Layout {

        // Главное окно
        constexpr int MAIN_WINDOW_DEF_WIDTH = 1100;
        constexpr int MAIN_WINDOW_DEF_HEIGHT = 700;

        // Высоты панелей
        constexpr int TOOLBAR_HEIGHT = 48;
        constexpr int STATUSBAR_HEIGHT = 28;
        constexpr int HEADER_HEIGHT = 40;   // панель с кнопкой "Назад" + заголовок

        // Ширины
        constexpr int SIDEBAR_WIDTH = 280;
        constexpr int BUTTON_WIDTH = 140;
        constexpr int BUTTON_HEIGHT = 30;
        constexpr int BUTTON_SPACING = 8;

        // Отступы
        constexpr int PADDING_SMALL = 4;
        constexpr int PADDING_MEDIUM = 10;
        constexpr int PADDING_LARGE = 16;

        // Шрифт
        constexpr int FONT_SIZE_NORMAL = 9;    // в пунктах
        constexpr const wchar_t* FONT_FAMILY = L"Segoe UI";

    } // namespace Layout
} // namespace ChronoFile
