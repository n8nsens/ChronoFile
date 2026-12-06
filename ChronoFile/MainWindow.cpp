#include "MainWindow.h"
#include "Strings.h"
#include "Layout.h"
#include "Constants.h"
#include "Colors.h"
#include <stdio.h>

MainWindow::MainWindow() = default;

MainWindow::~MainWindow() {
    if (m_hFont) DeleteObject(m_hFont);
    if (m_hFontBold) DeleteObject(m_hFontBold);
}

HWND MainWindow::Create(HINSTANCE hInstance) {
    m_hFont = CreateFontW(
        -MulDiv(ChronoFile::Layout::FONT_SIZE_NORMAL, 96, 72),
        0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        ChronoFile::Layout::FONT_FAMILY
    );

    m_hFontBold = CreateFontW(
        -MulDiv(ChronoFile::Layout::FONT_SIZE_NORMAL + 1, 96, 72),
        0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        ChronoFile::Layout::FONT_FAMILY
    );

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = ChronoFile::Strings::APP_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);

    if (!RegisterClassExW(&wc)) {
        return nullptr;
    }

    m_hwnd = CreateWindowExW(
        0,
        ChronoFile::Strings::APP_NAME,
        ChronoFile::Strings::MAIN_WINDOW_TITLE,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        ChronoFile::Layout::MAIN_WINDOW_DEF_WIDTH,
        ChronoFile::Layout::MAIN_WINDOW_DEF_HEIGHT,
        nullptr, nullptr, hInstance, this
    );

    return m_hwnd;
}

void MainWindow::Show() {
    if (m_hwnd) {
        ShowWindow(m_hwnd, SW_SHOW);
        UpdateWindow(m_hwnd);
    }
}

void MainWindow::RunMessageLoop() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

// ==================== Создание всех контролов ====================
// Всё создаётся напрямую детьми hwnd (как в твоём рабочем примере)

void MainWindow::CreateControls(HWND hwnd) {
    const int btnW = ChronoFile::Layout::BUTTON_WIDTH;
    const int btnH = ChronoFile::Layout::BUTTON_HEIGHT;
    const int pad = ChronoFile::Layout::PADDING_MEDIUM;
    const int sp = ChronoFile::Layout::BUTTON_SPACING;
    const int toolbarH = ChronoFile::Layout::TOOLBAR_HEIGHT;

    // ---- Кнопки тулбара ----
    m_hBtnAddFolder = CreateWindowExW(
        0, L"BUTTON", ChronoFile::Strings::BTN_ADD_FOLDER,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad, (toolbarH - btnH) / 2, btnW, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_ADD_FOLDER,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnAddFolder, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnSettings = CreateWindowExW(
        0, L"BUTTON", ChronoFile::Strings::BTN_SETTINGS,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + btnW + sp, (toolbarH - btnH) / 2, btnW, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_SETTINGS,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnSettings, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnAbout = CreateWindowExW(
        0, L"BUTTON", ChronoFile::Strings::BTN_ABOUT,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + (btnW + sp) * 2, (toolbarH - btnH) / 2, btnW, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_ABOUT,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnAbout, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // ---- Кнопка "Назад" (изначально скрыта) ----
    m_hBtnBack = CreateWindowExW(
        0, L"BUTTON", ChronoFile::Strings::BTN_BACK,
        WS_CHILD | BS_PUSHBUTTON,
        0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_BACK,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnBack, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // ---- Сайдбар (ListView папок) ----
    m_hSidebar = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_FOLDERS,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hSidebar, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hSidebar,
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_FOLDER;
        col.cx = 160; col.iSubItem = 0;
        ListView_InsertColumn(m_hSidebar, 0, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_FILES;
        col.cx = 55; col.iSubItem = 1;
        ListView_InsertColumn(m_hSidebar, 1, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_LAST_CHANGE;
        col.cx = 110; col.iSubItem = 2;
        ListView_InsertColumn(m_hSidebar, 2, &col);
    }

    // ---- Заголовок области контента ----
    m_hLabelHeader = CreateWindowExW(
        0, L"STATIC", ChronoFile::Strings::MSG_EMPTY_STATE,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LABEL_HEADER,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hLabelHeader, WM_SETFONT, (WPARAM)m_hFontBold, TRUE);

    // ---- Список файлов ----
    m_hListFiles = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
        WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_FILES,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hListFiles, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hListFiles,
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_FILENAME;
        col.cx = 280; col.iSubItem = 0;
        ListView_InsertColumn(m_hListFiles, 0, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_FILE_DATE;
        col.cx = 140; col.iSubItem = 1;
        ListView_InsertColumn(m_hListFiles, 1, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_FILE_SIZE;
        col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(m_hListFiles, 2, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_ACTIONS;
        col.cx = 180; col.iSubItem = 3;
        ListView_InsertColumn(m_hListFiles, 3, &col);
    }

    // ---- Список истории ----
    m_hListHistory = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
        WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_HISTORY,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hListHistory, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hListHistory,
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_VERSION_NUM;
        col.cx = 50; col.iSubItem = 0;
        ListView_InsertColumn(m_hListHistory, 0, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_VERSION_DATE;
        col.cx = 140; col.iSubItem = 1;
        ListView_InsertColumn(m_hListHistory, 1, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_VERSION_SIZE;
        col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(m_hListHistory, 2, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_VERSION_HASH;
        col.cx = 180; col.iSubItem = 3;
        ListView_InsertColumn(m_hListHistory, 3, &col);

        col.pszText = (LPWSTR)ChronoFile::Strings::COL_VERSION_ACTIONS;
        col.cx = 180; col.iSubItem = 4;
        ListView_InsertColumn(m_hListHistory, 4, &col);
    }

    // ---- Diff-панель (заглушка) ----
    m_hDiffPanel = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"STATIC",
        L"Здесь будет сравнение версий (Diff)\n\n"
        L"• Зелёным — добавленные строки\n"
        L"• Красным — удалённые строки\n\n"
        L"Реализация через RichEdit или custom draw — следующий этап.",
        WS_CHILD | SS_CENTER,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_DIFF_PANEL,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hDiffPanel, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // ---- Статусбар ----
    m_hStatusBar = CreateWindowExW(
        0, L"STATIC", ChronoFile::Strings::STATUS_READY,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_STATUSBAR,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hStatusBar, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // Данные
    LoadTestData();
    PopulateFolderList();
}

// ==================== Layout ====================

void MainWindow::LayoutControls(int width, int height) {
    if (width < 200 || height < 150) return;

    const int toolbarH = ChronoFile::Layout::TOOLBAR_HEIGHT;
    const int statusH = ChronoFile::Layout::STATUSBAR_HEIGHT;
    const int sidebarW = ChronoFile::Layout::SIDEBAR_WIDTH;
    const int headerH = ChronoFile::Layout::HEADER_HEIGHT;
    const int pad = ChronoFile::Layout::PADDING_MEDIUM;

    int middleH = height - toolbarH - statusH;
    int contentX = sidebarW;
    int contentW = width - sidebarW;
    int listY = toolbarH + headerH;
    int listH = middleH - headerH;
    if (listH < 40) listH = 40;

    // Кнопки тулбара уже на фиксированных координатах, двигаем только при необходимости
    // (они созданы в верхней полосе)

    // Сайдбар
    SetWindowPos(m_hSidebar, nullptr,
        0, toolbarH, sidebarW, middleH, SWP_NOZORDER);

    // Кнопка Назад + заголовок
    bool showBack = (m_currentView == ContentView::History || m_currentView == ContentView::Diff);
    ShowWindow(m_hBtnBack, showBack ? SW_SHOW : SW_HIDE);

    if (showBack) {
        SetWindowPos(m_hBtnBack, nullptr,
            contentX + pad, toolbarH + (headerH - ChronoFile::Layout::BUTTON_HEIGHT) / 2,
            90, ChronoFile::Layout::BUTTON_HEIGHT, SWP_NOZORDER);

        SetWindowPos(m_hLabelHeader, nullptr,
            contentX + pad + 100, toolbarH, contentW - pad - 110, headerH, SWP_NOZORDER);
    }
    else {
        SetWindowPos(m_hLabelHeader, nullptr,
            contentX + pad, toolbarH, contentW - pad * 2, headerH, SWP_NOZORDER);
    }

    // Списки и Diff
    SetWindowPos(m_hListFiles, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    SetWindowPos(m_hListHistory, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    SetWindowPos(m_hDiffPanel, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);

    // Статусбар
    SetWindowPos(m_hStatusBar, nullptr,
        0, height - statusH, width, statusH, SWP_NOZORDER);
}

// ==================== Навигация ====================

void MainWindow::ShowView(ContentView view) {
    m_currentView = view;

    ShowWindow(m_hListFiles, SW_HIDE);
    ShowWindow(m_hListHistory, SW_HIDE);
    ShowWindow(m_hDiffPanel, SW_HIDE);

    switch (view) {
    case ContentView::Empty:
        break;
    case ContentView::Files:
        ShowWindow(m_hListFiles, SW_SHOW);
        break;
    case ContentView::History:
        ShowWindow(m_hListHistory, SW_SHOW);
        break;
    case ContentView::Diff:
        ShowWindow(m_hDiffPanel, SW_SHOW);
        break;
    }

    RECT rc;
    GetClientRect(m_hwnd, &rc);
    LayoutControls(rc.right, rc.bottom);
}

void MainWindow::UpdateHeader(const std::wstring& text, bool showBack) {
    SetWindowTextW(m_hLabelHeader, text.c_str());
    ShowWindow(m_hBtnBack, showBack ? SW_SHOW : SW_HIDE);

    RECT rc;
    GetClientRect(m_hwnd, &rc);
    LayoutControls(rc.right, rc.bottom);
}

void MainWindow::UpdateStatus(const std::wstring& text) {
    if (m_hStatusBar) SetWindowTextW(m_hStatusBar, text.c_str());
}

// ==================== Данные ====================

void MainWindow::LoadTestData() {
    m_folders.clear();
    m_folders.push_back({ L"C:\\Users\\User\\Documents", 4, L"15.03.2026 14:23" });
    m_folders.push_back({ L"C:\\Users\\User\\Work", 3, L"14.03.2026 10:15" });
    m_folders.push_back({ L"C:\\Projects\\ChronoFile", 6, L"15.03.2026 09:00" });
    m_folders.push_back({ L"D:\\Kours_SP_3\\Test", 2, L"06.12.2026 12:00" });
}

void MainWindow::PopulateFolderList() {
    ListView_DeleteAllItems(m_hSidebar);
    for (size_t i = 0; i < m_folders.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        item.pszText = (LPWSTR)m_folders[i].path.c_str();
        ListView_InsertItem(m_hSidebar, &item);

        wchar_t buf[16];
        swprintf_s(buf, L"%d", m_folders[i].fileCount);
        ListView_SetItemText(m_hSidebar, (int)i, 1, buf);
        ListView_SetItemText(m_hSidebar, (int)i, 2, (LPWSTR)m_folders[i].lastChange.c_str());
    }
}

void MainWindow::LoadFilesForFolder(int folderIndex) {
    m_currentFiles.clear();
    if (folderIndex == 0) {
        m_currentFiles.push_back({ L"report.docx", L"15.03.2026 14:20", L"245 КБ" });
        m_currentFiles.push_back({ L"notes.txt", L"14.03.2026 18:05", L"12 КБ" });
        m_currentFiles.push_back({ L"budget.xlsx", L"13.03.2026 09:30", L"89 КБ" });
        m_currentFiles.push_back({ L"presentation.pptx", L"12.03.2026 16:40", L"1.2 МБ" });
    }
    else if (folderIndex == 1) {
        m_currentFiles.push_back({ L"main.cpp", L"14.03.2026 10:10", L"18 КБ" });
        m_currentFiles.push_back({ L"README.md", L"13.03.2026 15:00", L"4 КБ" });
        m_currentFiles.push_back({ L"config.json", L"12.03.2026 11:22", L"2 КБ" });
    }
    else if (folderIndex == 2) {
        m_currentFiles.push_back({ L"MainWindow.cpp", L"15.03.2026 08:50", L"22 КБ" });
        m_currentFiles.push_back({ L"MainWindow.h", L"15.03.2026 08:45", L"3 КБ" });
        m_currentFiles.push_back({ L"Storage.cpp", L"14.03.2026 20:00", L"15 КБ" });
        m_currentFiles.push_back({ L"DiffEngine.cpp", L"13.03.2026 19:30", L"31 КБ" });
        m_currentFiles.push_back({ L"main.cpp", L"12.03.2026 17:00", L"2 КБ" });
        m_currentFiles.push_back({ L"CMakeLists.txt", L"11.03.2026 14:00", L"1 КБ" });
    }
    else {
        m_currentFiles.push_back({ L"test1.txt", L"06.12.2026 11:50", L"1 КБ" });
        m_currentFiles.push_back({ L"test2.bin", L"06.12.2026 11:55", L"8 КБ" });
    }
}

void MainWindow::PopulateFilesList() {
    ListView_DeleteAllItems(m_hListFiles);
    for (size_t i = 0; i < m_currentFiles.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        item.pszText = (LPWSTR)m_currentFiles[i].name.c_str();
        ListView_InsertItem(m_hListFiles, &item);
        ListView_SetItemText(m_hListFiles, (int)i, 1, (LPWSTR)m_currentFiles[i].date.c_str());
        ListView_SetItemText(m_hListFiles, (int)i, 2, (LPWSTR)m_currentFiles[i].size.c_str());
        ListView_SetItemText(m_hListFiles, (int)i, 3, (LPWSTR)L"⚖ История   📂 Открыть");
    }
}

void MainWindow::LoadVersionsForFile(const std::wstring&) {
    m_currentVersions.clear();
    m_currentVersions.push_back({ 5, L"15.03.2026 14:20", L"245 КБ", L"a3f8c2e1..." });
    m_currentVersions.push_back({ 4, L"14.03.2026 18:05", L"240 КБ", L"b7d1a9f0..." });
    m_currentVersions.push_back({ 3, L"13.03.2026 09:30", L"238 КБ", L"c4e2b8d3..." });
    m_currentVersions.push_back({ 2, L"12.03.2026 16:40", L"210 КБ", L"d9f5c1a7..." });
    m_currentVersions.push_back({ 1, L"10.03.2026 11:00", L"180 КБ", L"e2a6d4b9..." });
}

void MainWindow::PopulateHistoryList() {
    ListView_DeleteAllItems(m_hListHistory);
    for (size_t i = 0; i < m_currentVersions.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        wchar_t num[16];
        swprintf_s(num, L"%d", m_currentVersions[i].number);
        item.pszText = num;
        ListView_InsertItem(m_hListHistory, &item);
        ListView_SetItemText(m_hListHistory, (int)i, 1, (LPWSTR)m_currentVersions[i].date.c_str());
        ListView_SetItemText(m_hListHistory, (int)i, 2, (LPWSTR)m_currentVersions[i].size.c_str());
        ListView_SetItemText(m_hListHistory, (int)i, 3, (LPWSTR)m_currentVersions[i].hash.c_str());
        ListView_SetItemText(m_hListHistory, (int)i, 4, (LPWSTR)L"💾 Восстановить   ⚖ Сравнить");
    }
}

// ==================== Обработчики ====================

void MainWindow::OnFolderSelected(int index) {
    if (index < 0 || index >= (int)m_folders.size()) return;
    m_selectedFolderIndex = index;
    const auto& f = m_folders[index];

    LoadFilesForFolder(index);
    PopulateFilesList();
    ShowView(ContentView::Files);
    UpdateHeader(L"Файлы: " + f.path, false);
    UpdateStatus(L"Папка: " + f.path + L"  |  Файлов: " + std::to_wstring(f.fileCount));
}

void MainWindow::OnFileSelected(int index) {
    if (index < 0 || index >= (int)m_currentFiles.size()) return;
    m_selectedFileName = m_currentFiles[index].name;

    LoadVersionsForFile(m_selectedFileName);
    PopulateHistoryList();
    ShowView(ContentView::History);
    UpdateHeader(L"История: " + m_selectedFileName, true);
    UpdateStatus(L"История файла: " + m_selectedFileName + L"  |  Версий: " +
        std::to_wstring(m_currentVersions.size()));
}

void MainWindow::OnVersionSelected(int index) {
    if (index < 0 || index >= (int)m_currentVersions.size()) return;

    ShowView(ContentView::Diff);
    std::wstring title = L"Сравнение: v" + std::to_wstring(m_currentVersions[index].number);
    if (index + 1 < (int)m_currentVersions.size()) {
        title += L" ↔ v" + std::to_wstring(m_currentVersions[index + 1].number);
    }
    UpdateHeader(title, true);
    UpdateStatus(L"Режим сравнения версий");
}

void MainWindow::GoBack() {
    if (m_currentView == ContentView::Diff) {
        ShowView(ContentView::History);
        UpdateHeader(L"История: " + m_selectedFileName, true);
        UpdateStatus(L"История файла: " + m_selectedFileName);
    }
    else if (m_currentView == ContentView::History) {
        if (m_selectedFolderIndex >= 0)
            OnFolderSelected(m_selectedFolderIndex);
    }
}

void MainWindow::OnCommand(int id) {
    switch (id) {
    case ChronoFile::Const::ID_BTN_ADD_FOLDER:
        MessageBoxW(m_hwnd, ChronoFile::Strings::STUB_ADD_FOLDER,
            ChronoFile::Strings::APP_NAME, MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_SETTINGS:
        MessageBoxW(m_hwnd, ChronoFile::Strings::STUB_SETTINGS,
            ChronoFile::Strings::APP_NAME, MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_ABOUT:
        MessageBoxW(m_hwnd, ChronoFile::Strings::ABOUT_TEXT,
            ChronoFile::Strings::ABOUT_TITLE, MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_BACK:
        GoBack();
        break;
    }
}

// ==================== WndProc ====================

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;

    if (msg == WM_CREATE) {
        self = (MainWindow*)((LPCREATESTRUCT)lParam)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);

        self->CreateControls(hwnd);

        RECT rc;
        GetClientRect(hwnd, &rc);
        self->LayoutControls(rc.right, rc.bottom);
        return 0;
    }

    self = (MainWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_SIZE:
        self->LayoutControls(LOWORD(lParam), HIWORD(lParam));
        return 0;

    case WM_COMMAND:
        self->OnCommand(LOWORD(wParam));
        return 0;

    case WM_NOTIFY: {
        NMHDR* hdr = (NMHDR*)lParam;

        if (hdr->idFrom == ChronoFile::Const::ID_LIST_FOLDERS) {
            if (hdr->code == NM_CLICK || hdr->code == LVN_ITEMCHANGED) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (hdr->code == NM_CLICK && lv->iItem >= 0) {
                    self->OnFolderSelected(lv->iItem);
                }
                else if (hdr->code == LVN_ITEMCHANGED &&
                    (lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0) {
                    self->OnFolderSelected(lv->iItem);
                }
            }
        }

        if (hdr->idFrom == ChronoFile::Const::ID_LIST_FILES) {
            if (hdr->code == NM_CLICK || hdr->code == NM_DBLCLK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv->iItem >= 0) self->OnFileSelected(lv->iItem);
            }
        }

        if (hdr->idFrom == ChronoFile::Const::ID_LIST_HISTORY) {
            if (hdr->code == NM_DBLCLK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv->iItem >= 0) self->OnVersionSelected(lv->iItem);
            }
        }
        return 0;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
