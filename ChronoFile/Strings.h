#pragma once

namespace ChronoFile {
    namespace Strings {

        constexpr const wchar_t* APP_NAME = L"ChronoFile";
        constexpr const wchar_t* MAIN_WINDOW_TITLE = L"ChronoFile — версионирование файлов";

        constexpr const wchar_t* BTN_ADD_FOLDER = L"+ Добавить папку";
        constexpr const wchar_t* BTN_SETTINGS = L"Настройки";
        constexpr const wchar_t* BTN_ABOUT = L"О программе";

        constexpr const wchar_t* COL_FOLDER = L"Папка";
        constexpr const wchar_t* COL_FILES = L"Файлов";
        constexpr const wchar_t* COL_LAST_CHANGE = L"Последнее изменение";

        constexpr const wchar_t* COL_FILENAME = L"Имя файла";
        constexpr const wchar_t* COL_FILE_DATE = L"Дата";
        constexpr const wchar_t* COL_FILE_SIZE = L"Размер";
        constexpr const wchar_t* COL_ACTIONS = L"Действия";

        constexpr const wchar_t* COL_VERSION_NUM = L"№";
        constexpr const wchar_t* COL_VERSION_DATE = L"Дата";
        constexpr const wchar_t* COL_VERSION_SIZE = L"Размер";
        constexpr const wchar_t* COL_VERSION_HASH = L"Хэш";
        constexpr const wchar_t* COL_VERSION_ACTIONS = L"Действия";

        constexpr const wchar_t* STATUS_READY = L"Готово";
        constexpr const wchar_t* MSG_EMPTY_STATE = L"Выберите папку слева, чтобы увидеть файлы";

        constexpr const wchar_t* WELCOME_TEXT =
            L"ChronoFile — версионирование файлов\r\n\r\n"
            L"Приложение автоматически сохраняет версии файлов в выбранных папках\r\n"
            L"и позволяет сравнивать изменения и восстанавливать старые версии.\r\n\r\n"
            L"Как пользоваться:\r\n"
            L"1. Нажмите «+ Папка» и выберите каталог для отслеживания.\r\n"
            L"2. Изменяйте файлы как обычно — версии появятся примерно через 2 секунды.\r\n"
            L"3. Выберите папку слева, затем файл — «История» покажет версии.\r\n"
            L"4. Двойной клик по версии откроет сравнение (diff).\r\n"
            L"5. «Восстановить» вернёт файл к выбранной версии.\r\n\r\n"
            L"Поддерживаются TXT, код, DOCX, XLSX и другие файлы.";
        constexpr const wchar_t* MSG_NO_FILES = L"В этой папке пока нет отслеживаемых файлов";
        constexpr const wchar_t* MSG_SELECT_FOLDER = L"Выберите папку";

        constexpr const wchar_t* BTN_BACK = L"← Назад";
        constexpr const wchar_t* HEADER_FILES = L"Файлы папки";
        constexpr const wchar_t* HEADER_HISTORY = L"История версий";
        constexpr const wchar_t* HEADER_DIFF = L"Сравнение версий";

        constexpr const wchar_t* ABOUT_TITLE = L"О программе ChronoFile";
        constexpr const wchar_t* ABOUT_TEXT =
            L"ChronoFile v0.1\n\n"
            L"Система версионирования файлов.\n\n"
            L"Разработчик: Рублевская Ксения Дмитриевна\n"
            L"гр. 451004";

        constexpr const wchar_t* STUB_ADD_FOLDER = L"Добавление папки (заглушка)\n\nЗдесь будет диалог выбора папки.";
        constexpr const wchar_t* STUB_SETTINGS = L"Настройки (заглушка)\n\n• Путь к хранилищу\n• Лимиты версий\n• Исключения";

    } // namespace Strings
} // namespace ChronoFile
