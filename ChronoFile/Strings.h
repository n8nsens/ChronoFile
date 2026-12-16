#pragma once

namespace ChronoFile {
    namespace Strings {

        constexpr const wchar_t* APP_NAME = L"ChronoFile";
        constexpr const wchar_t* MAIN_WINDOW_TITLE = L"ChronoFile";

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

        constexpr const wchar_t* WELCOME_TEXT =
            L"Добро пожаловать в ChronoFile!\r\n\r\n"
            L"Приложение автоматически сохраняет версии файлов в выбранных папках\r\n"
            L"и позволяет сравнивать изменения и восстанавливать старые версии.\r\n\r\n"
            L"Как пользоваться:\r\n"
            L"1. Нажмите «Добавить папку» и выберите каталог для отслеживания.\r\n"
            L"2. Изменяйте файлы как обычно.\r\n"
            L"3. Выберите папку слева, затем файл и нажмите на кнопку «История» для просмотра версий.\r\n"
            L"4. Двойной клик по версии откроет сравнение.\r\n"
            L"5. «Восстановить» вернёт файл к выбранной версии.\r\n\r\n";
  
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

    }
}
