#include "MainWindow.h"
#include "Storage.h"
#include "Strings.h"
#include "Layout.h"
#include "Constants.h"
#include "Colors.h"
#include "Utils.h"
#include "MyersDiff.h"
#include "TextExtractor.h"
#include "OfficeParser.h"
#include "OfficeDiff.h"
#include <richedit.h>
#include <stdio.h>
#include <shellapi.h>
#include <fstream>
#include <sstream>

MainWindow::MainWindow(Database* db, Storage* storage)
    : m_db(db), m_storage(storage) {
}

MainWindow::~MainWindow() {
    StopAllMonitors();
    if (m_hFont) DeleteObject(m_hFont);
    if (m_hFontBold) DeleteObject(m_hFontBold);
    if (m_hFontTitle) DeleteObject(m_hFontTitle);
    if (m_hFontMono) DeleteObject(m_hFontMono);
    if (m_hbrWindow) DeleteObject(m_hbrWindow);
    if (m_hbrSidebar) DeleteObject(m_hbrSidebar);
    if (m_hbrStatus) DeleteObject(m_hbrStatus);
    if (m_hbrSeparator) DeleteObject(m_hbrSeparator);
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
        -MulDiv(ChronoFile::Layout::FONT_SIZE_NORMAL, 96, 72),
        0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        ChronoFile::Layout::FONT_FAMILY
    );
    m_hFontTitle = CreateFontW(
        -MulDiv(ChronoFile::Layout::FONT_SIZE_NORMAL + 2, 96, 72),
        0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
        ChronoFile::Layout::FONT_FAMILY
    );
    m_hFontMono = CreateFontW(
        -MulDiv(9, 96, 72),
        0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN,
        L"Consolas"
    );

    m_hbrWindow = CreateSolidBrush(RGB(255, 255, 255));
    m_hbrSidebar = CreateSolidBrush(RGB(246, 247, 249));
    m_hbrStatus = CreateSolidBrush(RGB(243, 244, 246));
    m_hbrSeparator = CreateSolidBrush(RGB(220, 220, 225));

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = ChronoFile::Strings::APP_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    {
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring dir(exePath);
        size_t slash = dir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) dir = dir.substr(0, slash);
        std::wstring icoPath = dir + L"/app.ico";
        HICON hIcon = (HICON)LoadImageW(nullptr, icoPath.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
        if (!hIcon) hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wc.hIcon = hIcon;
        wc.hIconSm = hIcon;
    }
    wc.hbrBackground = m_hbrWindow;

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
        ShowWindow(m_hwnd, SW_MAXIMIZE);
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

void MainWindow::CreateControls(HWND hwnd) {
    // ChronoUI_20261209 — маркер актуальной версии UI
    // Rich Edit 4.1 для цветного diff
    LoadLibraryW(L"Msftedit.dll");

    const int btnW = ChronoFile::Layout::BUTTON_WIDTH;
    const int btnH = ChronoFile::Layout::BUTTON_HEIGHT;
    const int pad = ChronoFile::Layout::PADDING_MEDIUM;
    const int sp = ChronoFile::Layout::BUTTON_SPACING;
    const int toolbarH = ChronoFile::Layout::TOOLBAR_HEIGHT;

    m_hBtnAddFolder = CreateWindowExW(0, L"BUTTON", L"Добавить папку",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad, (toolbarH - btnH) / 2, 130, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_ADD_FOLDER,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnAddFolder, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnUnwatch = CreateWindowExW(0, L"BUTTON", L"Убрать папку",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + 130 + sp, (toolbarH - btnH) / 2, 120, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_UNWATCH,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnUnwatch, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnUnwatch, FALSE);

    m_hBtnRefresh = CreateWindowExW(0, L"BUTTON", L"Обновить",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + 130 + sp + 120 + sp, (toolbarH - btnH) / 2, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_REFRESH,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnRefresh, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnAbout = CreateWindowExW(0, L"BUTTON", L"О программе",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + 130 + sp + 120 + sp + 90 + sp, (toolbarH - btnH) / 2, 120, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_ABOUT,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnAbout, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnSettings = nullptr;

    m_hBtnBack = CreateWindowExW(0, L"BUTTON", L"← Назад",
        WS_CHILD | BS_PUSHBUTTON,
        0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_BACK,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnBack, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnFileHistory = CreateWindowExW(0, L"BUTTON", L"История",
        WS_CHILD | BS_PUSHBUTTON, 0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_FILE_HISTORY,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnFileHistory, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnFileHistory, FALSE);

    m_hBtnFileOpen = CreateWindowExW(0, L"BUTTON", L"Открыть версию",
        WS_CHILD | BS_PUSHBUTTON, 0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_FILE_OPEN,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnFileOpen, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnFileOpen, FALSE);

    m_hBtnFileRemove = CreateWindowExW(0, L"BUTTON", L"Очистить запись",
        WS_CHILD | BS_PUSHBUTTON, 0, 0, 130, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_FILE_REMOVE,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnFileRemove, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnFileRemove, FALSE);

    m_hBtnFileCompare = nullptr;

    m_hBtnRestore = CreateWindowExW(0, L"BUTTON", L"Восстановить",
        WS_CHILD | BS_PUSHBUTTON, 0, 0, 110, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_RESTORE,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hBtnRestore, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnRestore, FALSE);

    m_hSepUnderToolbar = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 10, 1, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    m_hSepSidebar = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 1, 10, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    m_hSepAboveStatus = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 10, 1, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);

    m_hSidebar = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_FOLDERS,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hSidebar, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hSidebar, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SendMessageW(m_hSidebar, LVM_SETBKCOLOR, 0, (LPARAM)RGB(246, 247, 249));

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = (LPWSTR)L"Папка"; col.cx = 150; col.iSubItem = 0;
        ListView_InsertColumn(m_hSidebar, 0, &col);
        col.pszText = (LPWSTR)L"Файлы"; col.cx = 50; col.iSubItem = 1;
        ListView_InsertColumn(m_hSidebar, 1, &col);
        col.pszText = (LPWSTR)L"Изменён"; col.cx = 120; col.iSubItem = 2;
        ListView_InsertColumn(m_hSidebar, 2, &col);
    }

    m_hLabelHeader = CreateWindowExW(0, L"STATIC", L"Добро пожаловать",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LABEL_HEADER,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hLabelHeader, WM_SETFONT, (WPARAM)m_hFontTitle, TRUE);

    m_hWelcome = CreateWindowExW(0, L"EDIT", ChronoFile::Strings::WELCOME_TEXT,
        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        0, 0, 200, 200, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hWelcome, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hListFiles = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
        WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_FILES,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hListFiles, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hListFiles, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = (LPWSTR)L"Имя"; col.cx = 280; col.iSubItem = 0;
        ListView_InsertColumn(m_hListFiles, 0, &col);
        col.pszText = (LPWSTR)L"Дата"; col.cx = 150; col.iSubItem = 1;
        ListView_InsertColumn(m_hListFiles, 1, &col);
        col.pszText = (LPWSTR)L"Размер"; col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(m_hListFiles, 2, &col);
        col.pszText = (LPWSTR)L"Статус"; col.cx = 70; col.iSubItem = 3;
        ListView_InsertColumn(m_hListFiles, 3, &col);
    }

    m_hListHistory = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
        WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_HISTORY,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hListHistory, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hListHistory, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = (LPWSTR)L"№"; col.cx = 50; col.iSubItem = 0;
        ListView_InsertColumn(m_hListHistory, 0, &col);
        col.pszText = (LPWSTR)L"Дата"; col.cx = 150; col.iSubItem = 1;
        ListView_InsertColumn(m_hListHistory, 1, &col);
        col.pszText = (LPWSTR)L"Размер"; col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(m_hListHistory, 2, &col);
        col.pszText = (LPWSTR)L"Хэш"; col.cx = 200; col.iSubItem = 3;
        ListView_InsertColumn(m_hListHistory, 3, &col);
    }

    // Diff: RichEdit (цветные строки)
    m_hDiffPanel = CreateWindowExW(
        WS_EX_CLIENTEDGE, MSFTEDIT_CLASS, L"",
        WS_CHILD | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_DIFF_PANEL,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hDiffPanel, WM_SETFONT, (WPARAM)m_hFontMono, TRUE);
    // фон
    SendMessageW(m_hDiffPanel, EM_SETBKGNDCOLOR, 0, (LPARAM)RGB(255, 255, 255));

    m_hStatusBar = CreateWindowExW(0, L"STATIC", L"Готово",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_STATUSBAR,
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(m_hStatusBar, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    ReloadFoldersFromDb();
    PopulateFolderList();
    // Стартуем мониторы для уже известных папок (без перезапуска)
    for (const auto& f : m_folders) {
        StartMonitorForFolder(f.path);
    }
    ShowView(ContentView::Empty);
}

void MainWindow::LayoutControls(int width, int height) {
    if (!m_hwnd || width < 200 || height < 150) return;

    const int toolbarH = ChronoFile::Layout::TOOLBAR_HEIGHT;
    const int statusH = ChronoFile::Layout::STATUSBAR_HEIGHT;
    const int sidebarW = ChronoFile::Layout::SIDEBAR_WIDTH;
    const int headerH = ChronoFile::Layout::HEADER_HEIGHT;
    const int pad = ChronoFile::Layout::PADDING_MEDIUM;
    const int btnH = ChronoFile::Layout::BUTTON_HEIGHT;

    int middleH = height - toolbarH - statusH - 2;
    int contentX = sidebarW + 1;
    int contentW = width - sidebarW - 1;
    int listY = toolbarH + 1 + headerH;
    int listH = middleH - headerH;
    if (listH < 40) listH = 40;

    HDWP hdwp = BeginDeferWindowPos(16);
    if (!hdwp) return;

    if (m_hSidebar)
        hdwp = DeferWindowPos(hdwp, m_hSidebar, nullptr, 0, toolbarH + 1, sidebarW, middleH, SWP_NOZORDER);

    // Подогнать ширины колонок сайдбара под ширину панели (без обрезки даты)
    if (m_hSidebar) {
        // вычитаем рамку и возможный скролл
        RECT src = {};
        GetClientRect(m_hSidebar, &src);
        int inner = src.right - src.left;
        if (inner < 180) inner = sidebarW;
        int wFiles = 48;
        int wDate = 118;
        int wFolder = inner - wFiles - wDate;
        if (wFolder < 70) wFolder = 70;
        ListView_SetColumnWidth(m_hSidebar, 0, wFolder);
        ListView_SetColumnWidth(m_hSidebar, 1, wFiles);
        ListView_SetColumnWidth(m_hSidebar, 2, wDate);
    }
    if (m_hSepUnderToolbar)
        hdwp = DeferWindowPos(hdwp, m_hSepUnderToolbar, nullptr, 0, toolbarH, width, 1, SWP_NOZORDER);
    if (m_hSepSidebar)
        hdwp = DeferWindowPos(hdwp, m_hSepSidebar, nullptr, sidebarW, toolbarH + 1, 1, middleH, SWP_NOZORDER);
    if (m_hSepAboveStatus)
        hdwp = DeferWindowPos(hdwp, m_hSepAboveStatus, nullptr, 0, height - statusH - 1, width, 1, SWP_NOZORDER);

    bool showBack = (m_currentView == ContentView::History || m_currentView == ContentView::Diff);
    bool showFileActions = (m_currentView == ContentView::Files);
    bool showRestore = (m_currentView == ContentView::History);

    if (showBack) {
        if (m_hBtnBack)
            hdwp = DeferWindowPos(hdwp, m_hBtnBack, nullptr,
                contentX + pad, toolbarH + 1 + (headerH - btnH) / 2, 90, btnH, SWP_NOZORDER);
        int labelX = contentX + pad + 100;
        int labelW = contentW - pad - 110;
        if (showRestore) {
            labelW -= 250;
            if (m_hBtnFileOpen)
                hdwp = DeferWindowPos(hdwp, m_hBtnFileOpen, nullptr,
                    contentX + contentW - pad - 250, toolbarH + 1 + (headerH - btnH) / 2,
                    130, btnH, SWP_NOZORDER);
            if (m_hBtnRestore)
                hdwp = DeferWindowPos(hdwp, m_hBtnRestore, nullptr,
                    contentX + contentW - pad - 110, toolbarH + 1 + (headerH - btnH) / 2,
                    110, btnH, SWP_NOZORDER);
        }
        if (m_hLabelHeader)
            hdwp = DeferWindowPos(hdwp, m_hLabelHeader, nullptr,
                labelX, toolbarH + 1, labelW, headerH, SWP_NOZORDER);
    }
    else if (showFileActions) {
        int labelWidth = contentW - 250 - pad * 2;
        if (labelWidth < 100) labelWidth = 100;
        if (m_hLabelHeader)
            hdwp = DeferWindowPos(hdwp, m_hLabelHeader, nullptr,
                contentX + pad, toolbarH + 1, labelWidth, headerH, SWP_NOZORDER);
        if (m_hBtnFileHistory)
            hdwp = DeferWindowPos(hdwp, m_hBtnFileHistory, nullptr,
                contentX + pad + labelWidth + 10, toolbarH + 1 + (headerH - btnH) / 2, 90, btnH, SWP_NOZORDER);
        if (m_hBtnFileRemove)
            hdwp = DeferWindowPos(hdwp, m_hBtnFileRemove, nullptr,
                contentX + pad + labelWidth + 110, toolbarH + 1 + (headerH - btnH) / 2, 130, btnH, SWP_NOZORDER);
    }
    else {
        if (m_hLabelHeader)
            hdwp = DeferWindowPos(hdwp, m_hLabelHeader, nullptr,
                contentX + pad, toolbarH + 1, contentW - pad * 2, headerH, SWP_NOZORDER);
    }

    if (m_hWelcome)
        hdwp = DeferWindowPos(hdwp, m_hWelcome, nullptr, contentX + 16, listY + 8, contentW - 32, listH - 16, SWP_NOZORDER);
    if (m_hListFiles)
        hdwp = DeferWindowPos(hdwp, m_hListFiles, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    if (m_hListHistory)
        hdwp = DeferWindowPos(hdwp, m_hListHistory, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    if (m_hDiffPanel)
        hdwp = DeferWindowPos(hdwp, m_hDiffPanel, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    if (m_hStatusBar)
        hdwp = DeferWindowPos(hdwp, m_hStatusBar, nullptr, 0, height - statusH, width, statusH, SWP_NOZORDER);

    EndDeferWindowPos(hdwp);
}

void MainWindow::ShowView(ContentView view) {
    m_currentView = view;

    ShowWindow(m_hListFiles, SW_HIDE);
    ShowWindow(m_hListHistory, SW_HIDE);
    ShowWindow(m_hDiffPanel, SW_HIDE);
    ShowWindow(m_hWelcome, SW_HIDE);
    ShowWindow(m_hBtnFileHistory, SW_HIDE);
    ShowWindow(m_hBtnFileOpen, SW_HIDE);
    ShowWindow(m_hBtnFileRemove, SW_HIDE);
    ShowWindow(m_hBtnRestore, SW_HIDE);
    ShowWindow(m_hBtnBack, SW_HIDE);

    switch (view) {
    case ContentView::Empty:
        ShowWindow(m_hWelcome, SW_SHOW);
        UpdateHeader(L"Добро пожаловать", false);
        break;
    case ContentView::Files:
        ShowWindow(m_hListFiles, SW_SHOW);
        ShowWindow(m_hBtnFileHistory, SW_SHOW);
        ShowWindow(m_hBtnFileRemove, SW_SHOW);
        break;
    case ContentView::History:
        ShowWindow(m_hListHistory, SW_SHOW);
        ShowWindow(m_hBtnFileOpen, SW_SHOW);
        ShowWindow(m_hBtnRestore, SW_SHOW);
        ShowWindow(m_hBtnBack, SW_SHOW);
        EnableWindow(m_hBtnFileOpen, m_selectedVersionIndex >= 0);
        EnableWindow(m_hBtnRestore, m_selectedVersionIndex >= 0);
        break;
    case ContentView::Diff:
        ShowWindow(m_hDiffPanel, SW_SHOW);
        ShowWindow(m_hBtnBack, SW_SHOW);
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

void MainWindow::UpdateFileActionButtons(bool enable) {
    EnableWindow(m_hBtnFileHistory, enable);
    bool canRemove = false;
    if (enable && m_selectedFileIndex >= 0 && m_selectedFileIndex < (int)m_currentFiles.size())
        canRemove = m_currentFiles[m_selectedFileIndex].deleted;
    if (m_hBtnFileRemove)
        EnableWindow(m_hBtnFileRemove, canRemove);
}

void MainWindow::UpdateStatus(const std::wstring& text) {
    (void)text;
    // Статусбар намеренно не показываем служебные счётчики
    if (m_hStatusBar) SetWindowTextW(m_hStatusBar, L"");
}

void MainWindow::ReloadFoldersFromDb() {
    m_folders.clear();
    if (!m_db) return;

    auto folders = m_db->GetAllWatchFolders();
    for (const auto& f : folders) {
        UiFolderInfo ui;
        ui.id = f.id;
        ui.path = f.path;
        ui.fileCount = m_db->GetFileCountInFolder(f.id);
        int64_t last = m_db->GetLastChangeInFolder(f.id);
        ui.lastChange = last > 0 ? Utils::UnixToTimestamp(last) : L"—";
        m_folders.push_back(ui);
    }
}

void MainWindow::PopulateFolderList() {
    if (!m_hSidebar) return;
    ListView_DeleteAllItems(m_hSidebar);
    for (size_t i = 0; i < m_folders.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        // показываем только имя папки
        std::wstring name = Utils::GetFileName(m_folders[i].path);
        if (name.empty()) name = m_folders[i].path;
        item.pszText = (LPWSTR)name.c_str();
        ListView_InsertItem(m_hSidebar, &item);

        wchar_t buf[32];
        swprintf_s(buf, L"%d", m_folders[i].fileCount);
        ListView_SetItemText(m_hSidebar, (int)i, 1, buf);
        ListView_SetItemText(m_hSidebar, (int)i, 2, (LPWSTR)m_folders[i].lastChange.c_str());
    }
}

void MainWindow::LoadFilesForFolder(int folderIndex) {
    m_currentFiles.clear();
    if (folderIndex < 0 || folderIndex >= (int)m_folders.size() || !m_db) return;

    auto files = m_db->GetFilesInFolder(m_folders[folderIndex].id);
    for (const auto& f : files) {
        UiFileInfo ui;
        ui.id = f.id;
        ui.fullPath = f.path;
        ui.name = Utils::GetFileName(f.path);
        ui.date = f.lastModified > 0 ? Utils::UnixToTimestamp(f.lastModified) : L"—";
        ui.size = Utils::FormatFileSize(f.size);
        ui.versionCount = f.versionCount;
        DWORD attr = GetFileAttributesW(f.path.c_str());
        ui.deleted = (attr == INVALID_FILE_ATTRIBUTES);
        m_currentFiles.push_back(ui);
    }
}

void MainWindow::PopulateFilesList() {
    if (!m_hListFiles) return;
    ListView_DeleteAllItems(m_hListFiles);
    for (size_t i = 0; i < m_currentFiles.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        item.pszText = (LPWSTR)m_currentFiles[i].name.c_str();
        ListView_InsertItem(m_hListFiles, &item);
        ListView_SetItemText(m_hListFiles, (int)i, 1, (LPWSTR)m_currentFiles[i].date.c_str());
        ListView_SetItemText(m_hListFiles, (int)i, 2, (LPWSTR)m_currentFiles[i].size.c_str());
        std::wstring verCol;
        if (m_currentFiles[i].deleted) {
            verCol = L"удалён";
        }
        else {
            verCol = std::to_wstring(m_currentFiles[i].versionCount);
        }
        ListView_SetItemText(m_hListFiles, (int)i, 3, (LPWSTR)verCol.c_str());
    }
    m_selectedFileIndex = -1;
    UpdateFileActionButtons(false);
}

void MainWindow::LoadVersionsForFile(int64_t fileId) {
    m_currentVersions.clear();
    if (!m_db || fileId < 0) return;

    auto versions = m_db->GetVersions(fileId);
    int num = (int)versions.size();
    for (size_t i = 0; i < versions.size(); ++i) {
        UiVersionInfo ui;
        ui.id = versions[i].id;
        ui.number = num - (int)i; // новее = больший номер
        ui.date = Utils::UnixToTimestamp(versions[i].created_at);
        ui.hash = Utils::Utf8ToWString(versions[i].sha256);
        if (ui.hash.size() > 12) ui.hash = ui.hash.substr(0, 12) + L"…";
        int64_t sz = m_db->GetBlobSize(versions[i].sha256);
        ui.size = Utils::FormatFileSize(sz);
        m_currentVersions.push_back(ui);
    }
}

void MainWindow::PopulateHistoryList() {
    if (!m_hListHistory) return;
    ListView_DeleteAllItems(m_hListHistory);
    for (size_t i = 0; i < m_currentVersions.size(); ++i) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        std::wstring numStr = std::to_wstring(m_currentVersions[i].number);
        item.pszText = (LPWSTR)numStr.c_str();
        ListView_InsertItem(m_hListHistory, &item);
        ListView_SetItemText(m_hListHistory, (int)i, 1, (LPWSTR)m_currentVersions[i].date.c_str());
        ListView_SetItemText(m_hListHistory, (int)i, 2, (LPWSTR)m_currentVersions[i].size.c_str());
        ListView_SetItemText(m_hListHistory, (int)i, 3, (LPWSTR)m_currentVersions[i].hash.c_str());
    }
    m_selectedVersionIndex = -1;
    EnableWindow(m_hBtnRestore, FALSE);
}

void MainWindow::OnFolderSelected(int index) {
    if (index < 0 || index >= (int)m_folders.size()) return;
    m_selectedFolderIndex = index;
    const auto& f = m_folders[index];

    LoadFilesForFolder(index);
    PopulateFilesList();
    ShowView(ContentView::Files);
    UpdateHeader(L"Файлы: " + f.path, false);

    wchar_t buf[64];
    swprintf_s(buf, L"%d файлов", (int)m_currentFiles.size());
    UpdateStatus(buf);
    if (m_hBtnUnwatch)
        EnableWindow(m_hBtnUnwatch, TRUE);
}

void MainWindow::OnFileSelected(int index) {
    if (index < 0 || index >= (int)m_currentFiles.size()) return;
    m_selectedFileIndex = index;
    m_selectedFileName = m_currentFiles[index].name;
    m_selectedFilePath = m_currentFiles[index].fullPath;
    UpdateFileActionButtons(true);
}

void MainWindow::OnFileHistoryClicked() {
    if (m_selectedFileIndex < 0) return;
    int64_t fileId = m_currentFiles[m_selectedFileIndex].id;

    LoadVersionsForFile(fileId);
    PopulateHistoryList();
    ShowView(ContentView::History);
    UpdateHeader(L"История: " + m_selectedFileName, true);

    wchar_t buf[128];
    swprintf_s(buf, L"%d версий", (int)m_currentVersions.size());
    UpdateStatus(buf);
}

void MainWindow::OnFileOpenClicked() {
    if (!m_storage) return;
    if (m_selectedVersionIndex < 0 || m_selectedVersionIndex >= (int)m_currentVersions.size()) {
        MessageBoxW(m_hwnd, L"Выберите версию в списке истории.", L"ChronoFile",
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    int64_t vid = m_currentVersions[m_selectedVersionIndex].id;
    std::wstring path = m_storage->MaterializeVersion(vid);
    if (path.empty()) {
        MessageBoxW(m_hwnd, L"Не удалось подготовить файл версии из хранилища.",
            L"ChronoFile", MB_OK | MB_ICONERROR);
        return;
    }
    HINSTANCE hi = ShellExecuteW(m_hwnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)hi <= 32) {
        MessageBoxW(m_hwnd, L"Не удалось открыть файл. Смотрите папку storage/temp.",
            L"ChronoFile", MB_OK | MB_ICONWARNING);
    }
}

void MainWindow::OnFileRemoveClicked() {
    if (m_selectedFileIndex < 0 || m_selectedFileIndex >= (int)m_currentFiles.size() || !m_db)
        return;
    const auto& f = m_currentFiles[m_selectedFileIndex];
    if (!f.deleted) {
        MessageBoxW(m_hwnd,
            L"Очистить запись можно только для файлов, которых уже нет на диске.\n"
            L"Удалите файл в проводнике, затем нажмите «Обновить».",
            L"ChronoFile", MB_OK | MB_ICONINFORMATION);
        return;
    }
    std::wstring msg =
        L"Удалить из истории все версии файла\n\n" + f.name +
        L"\n\nВерсии в хранилище будут удалены, если больше нигде не используются.";
    if (MessageBoxW(m_hwnd, msg.c_str(), L"Очистить запись", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    if (m_db->DeleteFileRecord(f.id)) {
        if (m_selectedFolderIndex >= 0)
            OnFolderSelected(m_selectedFolderIndex);
    }
    else {
        MessageBoxW(m_hwnd, L"Не удалось удалить запись.", L"ChronoFile", MB_OK | MB_ICONERROR);
    }
}

void MainWindow::OnUnwatchFolder() {
    if (m_selectedFolderIndex < 0 || m_selectedFolderIndex >= (int)m_folders.size() || !m_db) {
        MessageBoxW(m_hwnd, L"Сначала выберите папку в списке слева.", L"ChronoFile",
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    const auto folder = m_folders[m_selectedFolderIndex];
    std::wstring msg =
        L"Убрать папку из отслеживания?\n\n" + folder.path +
        L"\n\nВНИМАНИЕ: будут удалены все записи о файлах и все сохранённые версии этой папки.\n"
        L"Сами файлы на диске не изменятся.";
    if (MessageBoxW(m_hwnd, msg.c_str(), L"Убрать папку", MB_YESNO | MB_ICONWARNING) != IDYES)
        return;

    int64_t id = folder.id;
    m_db->UnwatchFolderCascade(id);

    StopAllMonitors();
    m_selectedFolderIndex = -1;
    m_selectedFileIndex = -1;
    m_currentFiles.clear();
    m_currentVersions.clear();
    ReloadFoldersFromDb();
    for (const auto& f : m_folders)
        StartMonitorForFolder(f.path);
    PopulateFolderList();
    ShowView(ContentView::Empty);
    if (m_hBtnUnwatch)
        EnableWindow(m_hBtnUnwatch, FALSE);
}


void MainWindow::OnFileCompareClicked() {
    if (m_selectedFileIndex < 0) return;
    int64_t fileId = m_currentFiles[m_selectedFileIndex].id;
    LoadVersionsForFile(fileId);

    if (m_currentVersions.size() < 2) {
        MessageBoxW(m_hwnd, L"Недостаточно версий для сравнения (нужно минимум 2).",
            L"ChronoFile", MB_OK | MB_ICONWARNING);
        return;
    }

    // Сравниваем две последние версии
    ShowTextDiff(m_currentVersions[1].id, m_currentVersions[0].id);

    std::wstring title = L"Сравнение: " + m_selectedFileName + L" (v" +
        std::to_wstring(m_currentVersions[0].number) + L" ↔ v" +
        std::to_wstring(m_currentVersions[1].number) + L")";
    UpdateHeader(title, true);
    UpdateStatus(L"Режим сравнения версий");
}

void MainWindow::OnVersionSelected(int index) {
    if (index < 0 || index >= (int)m_currentVersions.size()) return;
    m_selectedVersionIndex = index;
    if (m_hBtnRestore) EnableWindow(m_hBtnRestore, TRUE);
    if (m_hBtnFileOpen) EnableWindow(m_hBtnFileOpen, TRUE);

    // Двойной клик — сравнение с предыдущей
    if (index + 1 < (int)m_currentVersions.size()) {
        ShowTextDiff(m_currentVersions[index + 1].id, m_currentVersions[index].id);
        std::wstring title = L"Сравнение: v" + std::to_wstring(m_currentVersions[index].number) +
            L" ↔ v" + std::to_wstring(m_currentVersions[index + 1].number);
        UpdateHeader(title, true);
        UpdateStatus(L"Режим сравнения версий");
    }
    else {
        // Только одна версия / самая старая — показываем содержимое
        ShowTextDiff(m_currentVersions[index].id, m_currentVersions[index].id);
        UpdateHeader(L"Версия v" + std::to_wstring(m_currentVersions[index].number), true);
    }
}

void MainWindow::OnRestoreClicked() {
    if (m_selectedVersionIndex < 0 || !m_storage) return;
    int64_t versionId = m_currentVersions[m_selectedVersionIndex].id;

    int answer = MessageBoxW(m_hwnd,
        L"Восстановить выбранную версию?\nТекущий файл на диске будет перезаписан.",
        L"ChronoFile — восстановление", MB_YESNO | MB_ICONQUESTION);
    if (answer != IDYES) return;

    if (m_storage->RestoreVersion(versionId)) {
        MessageBoxW(m_hwnd, L"Версия успешно восстановлена.", L"ChronoFile", MB_OK | MB_ICONINFORMATION);
        UpdateStatus(L"Версия восстановлена");
    }
    else {
        MessageBoxW(m_hwnd, L"Не удалось восстановить версию.\nВозможно, файл занят другой программой.",
            L"ChronoFile", MB_OK | MB_ICONERROR);
    }
}

void MainWindow::OnAddFolder() {
    std::wstring path = Utils::BrowseForFolder(m_hwnd, L"Выберите папку для отслеживания");
    if (path.empty() || !m_db) return;

    // уже есть?
    for (const auto& f : m_folders) {
        if (_wcsicmp(f.path.c_str(), path.c_str()) == 0) {
            MessageBoxW(m_hwnd, L"Эта папка уже отслеживается.", L"ChronoFile", MB_OK | MB_ICONINFORMATION);
            return;
        }
    }

    m_db->AddWatchFolder(path);
    StartMonitorForFolder(path);
    ReloadFoldersFromDb();
    PopulateFolderList();

    MessageBoxW(m_hwnd,
        (L"Папка добавлена и мониторинг запущен:\n" + path).c_str(),
        L"ChronoFile", MB_OK | MB_ICONINFORMATION);
}

void MainWindow::OnRefresh() {
    // Обновить данные из БД и перерисовать текущий вид
    int savedFolder = m_selectedFolderIndex;
    int savedFile = m_selectedFileIndex;
    std::wstring savedFileName = m_selectedFileName;
    ContentView view = m_currentView;

    ReloadFoldersFromDb();
    PopulateFolderList();

    if (savedFolder >= 0 && savedFolder < (int)m_folders.size()) {
        // восстановить выбор папки
        ListView_SetItemState(m_hSidebar, savedFolder, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        LoadFilesForFolder(savedFolder);
        PopulateFilesList();

        if (view == ContentView::Files || view == ContentView::Empty) {
            ShowView(ContentView::Files);
            UpdateHeader(L"Файлы: " + m_folders[savedFolder].path, false);
        }
        else if (view == ContentView::History || view == ContentView::Diff) {
            // найти файл снова
            int fileIdx = -1;
            for (size_t i = 0; i < m_currentFiles.size(); ++i) {
                if (m_currentFiles[i].name == savedFileName) {
                    fileIdx = (int)i;
                    break;
                }
            }
            if (fileIdx >= 0) {
                m_selectedFileIndex = fileIdx;
                m_selectedFileName = m_currentFiles[fileIdx].name;
                m_selectedFilePath = m_currentFiles[fileIdx].fullPath;
                LoadVersionsForFile(m_currentFiles[fileIdx].id);
                PopulateHistoryList();
                ShowView(ContentView::History);
                UpdateHeader(L"История: " + m_selectedFileName, true);
            }
            else {
                ShowView(ContentView::Files);
                UpdateHeader(L"Файлы: " + m_folders[savedFolder].path, false);
            }
        }
    }
    else {
        ShowView(ContentView::Empty);
        UpdateHeader(L"Добро пожаловать", false);
    }

    UpdateStatus(L"");
}

void MainWindow::StartMonitorForFolder(const std::wstring& path) {
    if (!m_storage) return;
    auto mon = std::make_unique<Monitor>(path, m_storage);
    Monitor* raw = mon.get();
    m_monitorThreads.emplace_back([raw]() {
        raw->Start();
        });
    m_monitors.push_back(std::move(mon));
}

void MainWindow::StopAllMonitors() {
    for (auto& m : m_monitors) {
        if (m) m->Stop();
    }
    for (auto& t : m_monitorThreads) {
        if (t.joinable()) t.join();
    }
    m_monitorThreads.clear();
    m_monitors.clear();
}

void MainWindow::AddTrayIcon() {
    m_nid.cbSize = sizeof(NOTIFYICONDATAW);
    m_nid.hWnd = m_hwnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = ChronoFile::Const::WM_TRAYICON;
    {
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring dir(exePath);
        size_t slash = dir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) dir = dir.substr(0, slash);
        std::wstring icoPath = dir + L"/app.ico";
        HICON hIcon = (HICON)LoadImageW(nullptr, icoPath.c_str(), IMAGE_ICON, 16, 16, LR_LOADFROMFILE);
        if (!hIcon) hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        m_nid.hIcon = hIcon;
    }
    wcscpy_s(m_nid.szTip, L"ChronoFile — мониторинг папок");
    if (m_trayAdded) {
        Shell_NotifyIconW(NIM_MODIFY, &m_nid);
    }
    else {
        Shell_NotifyIconW(NIM_ADD, &m_nid);
        m_trayAdded = true;
    }
}

void MainWindow::RemoveTrayIcon() {
    if (m_trayAdded) {
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        m_trayAdded = false;
    }
    ZeroMemory(&m_nid, sizeof(m_nid));
}

void MainWindow::MinimizeToTray() {
    AddTrayIcon();
    ShowWindow(m_hwnd, SW_HIDE);
}

void MainWindow::ShowFromTray() {
    ShowWindow(m_hwnd, SW_SHOW);
    ShowWindow(m_hwnd, SW_MAXIMIZE);
    SetForegroundWindow(m_hwnd);
}

void MainWindow::EnableBackgroundAutostart() {
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring cmd = std::wstring(L"\"") + exePath + L"\" /background";
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(key, L"ChronoFile", 0, REG_SZ,
            (const BYTE*)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(key);
    }
}




void MainWindow::GoBack() {
    if (m_currentView == ContentView::Diff) {
        ShowView(ContentView::History);
        UpdateHeader(L"История: " + m_selectedFileName, true);
        wchar_t buf[128];
        swprintf_s(buf, L"%d версий", (int)m_currentVersions.size());
        UpdateStatus(buf);
    }
    else if (m_currentView == ContentView::History) {
        if (m_selectedFolderIndex >= 0)
            OnFolderSelected(m_selectedFolderIndex);
    }
}

void MainWindow::OnCommand(int id) {
    switch (id) {
    case ChronoFile::Const::ID_BTN_ADD_FOLDER:
        OnAddFolder();
        break;
    case ChronoFile::Const::ID_BTN_REFRESH:
        OnRefresh();
        break;
    case ChronoFile::Const::ID_BTN_UNWATCH:
        OnUnwatchFolder();
        break;
    case ChronoFile::Const::ID_BTN_SETTINGS:
        MessageBoxW(m_hwnd,
            L"Настройки (базовая версия)\n\n"
            L"• Debounce: 2 сек\n"
            L"• Хранилище: storage/hot\n"
            L"• Дедупликация: SHA-256\n"
            L"• Сжатие Hot/Warm/Cold — в разработке",
            L"Настройки", MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_ABOUT:
        MessageBoxW(m_hwnd, ChronoFile::Strings::ABOUT_TEXT,
            ChronoFile::Strings::ABOUT_TITLE, MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_BACK:
        GoBack();
        break;
    case ChronoFile::Const::ID_BTN_FILE_HISTORY:
        OnFileHistoryClicked();
        break;
    case ChronoFile::Const::ID_BTN_FILE_OPEN:
        OnFileOpenClicked();
        break;
    case ChronoFile::Const::ID_BTN_FILE_REMOVE:
        OnFileRemoveClicked();
        break;
    case ChronoFile::Const::ID_BTN_RESTORE:
        OnRestoreClicked();
        break;
    }
}

std::vector<std::wstring> MainWindow::ReadTextFileLines(const std::wstring& path) {
    return TextExtractor::ExtractLines(path);
}

void MainWindow::AppendDiffLine(const std::wstring& line, COLORREF color) {
    GETTEXTLENGTHEX gtl = {};
    gtl.flags = GTL_DEFAULT;
    gtl.codepage = 1200;
    int len = (int)SendMessageW(m_hDiffPanel, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    CHARRANGE cr = { len, len };
    SendMessageW(m_hDiffPanel, EM_EXSETSEL, 0, (LPARAM)&cr);

    CHARFORMAT2W cf = {};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR | CFM_BACKCOLOR | CFM_FACE | CFM_SIZE | CFM_BOLD;
    cf.dwEffects = 0;
    cf.crTextColor = color;
    cf.yHeight = 180;
    wcscpy_s(cf.szFaceName, L"Consolas");

    if (color == RGB(180, 30, 30)) {
        cf.crBackColor = RGB(255, 210, 210);
        cf.dwEffects = CFE_BOLD;
    }
    else if (color == RGB(20, 120, 40)) {
        cf.crBackColor = RGB(210, 255, 210);
        cf.dwEffects = CFE_BOLD;
    }
    else {
        cf.crBackColor = RGB(255, 255, 255);
    }

    SendMessageW(m_hDiffPanel, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

    std::wstring withNl = line + L"\r\n";
    SendMessageW(m_hDiffPanel, EM_REPLACESEL, FALSE, (LPARAM)withNl.c_str());
}

void MainWindow::ShowTextDiff(int64_t versionIdA, int64_t versionIdB) {
    ShowView(ContentView::Diff);
    SetWindowTextW(m_hDiffPanel, L"");

    if (!m_storage) {
        SetWindowTextW(m_hDiffPanel, L"Storage недоступен");
        return;
    }

    std::wstring pathA = m_storage->MaterializeVersion(versionIdA);
    std::wstring pathB = m_storage->MaterializeVersion(versionIdB);

    if (pathA.empty() || pathB.empty()) {
        std::wstring msg = L"Не удалось загрузить версии из хранилища.\r\n\r\n"
            L"Проверьте:\r\n"
            L"1) Файл успел сохраниться (debounce ~2 сек после изменения)\r\n"
            L"2) Рядом с .exe есть папка storage\\hot с .bin файлами\r\n"
            L"3) В консоли есть строки [STORAGE] и [MATERIALIZE]\r\n\r\n";
        if (m_storage) {
            msg += L"Корень хранилища: " + m_storage->GetStorageRoot();
        }
        SetWindowTextW(m_hDiffPanel, msg.c_str());
        return;
    }

    SetWindowTextW(m_hDiffPanel, L"Анализ…");

    SetFileAttributesW(pathA.c_str(), FILE_ATTRIBUTE_NORMAL);
    SetFileAttributesW(pathB.c_str(), FILE_ATTRIBUTE_NORMAL);

    const COLORREF colEqual = RGB(40, 40, 40);
    const COLORREF colDelete = RGB(180, 30, 30);
    const COLORREF colInsert = RGB(20, 120, 40);
    const COLORREF colModify = RGB(160, 100, 0);
    const COLORREF colMeta = RGB(100, 100, 110);

    std::vector<std::wstring> linesA;
    std::vector<std::wstring> linesB;

    if (OfficeParser::IsOfficePath(pathA) || OfficeParser::IsOfficePath(pathB)) {
        auto docA = OfficeParser::ParseFile(pathA);
        auto docB = OfficeParser::ParseFile(pathB);
        linesA = OfficeDiff::Flatten(docA);
        linesB = OfficeDiff::Flatten(docB);
    }
    else {
        linesA = ReadTextFileLines(pathA);
        linesB = ReadTextFileLines(pathB);
    }

    SetWindowTextW(m_hDiffPanel, L"");
    SendMessageW(m_hDiffPanel, WM_SETREDRAW, FALSE, 0);

    if (linesA.empty() && linesB.empty()) {
        AppendDiffLine(L"Файл бинарный или пустой. Текстовый diff: TXT, код, md, json…", colMeta);
        AppendDiffLine(L"DOCX/XLSX: структурное сравнение (абзацы, таблицы, ячейки, изображения).", colMeta);
        SendMessageW(m_hDiffPanel, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(m_hDiffPanel, nullptr, TRUE);
        return;
    }

    if (versionIdA == versionIdB) {
        AppendDiffLine(L"  Содержимое версии:", colMeta);
        AppendDiffLine(L"────────────────────────────────────────", colMeta);
        for (size_t i = 0; i < linesA.size(); ++i) {
            wchar_t num[32];
            swprintf_s(num, L"  %4zu | ", i + 1);
            AppendDiffLine(std::wstring(num) + linesA[i], colEqual);
        }
        SendMessageW(m_hDiffPanel, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(m_hDiffPanel, nullptr, TRUE);
        return;
    }

    auto result = ChronoFile::MyersDiff::Compute(linesA, linesB);
    if (result.status == ChronoFile::MyersDiff::Result::Status::TOO_LARGE) {
        SendMessageW(m_hDiffPanel, WM_SETREDRAW, TRUE, 0);
        SetWindowTextW(m_hDiffPanel, result.errorMessage.c_str());
        return;
    }

    AppendDiffLine(L"  [ ] без изменений    [-] удалено    [+] добавлено", colMeta);
    AppendDiffLine(L"────────────────────────────────────────────────────────────", colMeta);

    int lineCount = 0;
    for (const auto& h : result.hunks) {
        if (h.type == ChronoFile::DiffType::DT_EQUAL) {
            for (int i = 0; i < h.oldCount; ++i) {
                int idx = h.oldStart + i;
                if (idx >= 0 && idx < (int)linesA.size()) {
                    wchar_t num[32];
                    swprintf_s(num, L"  %4d | ", idx + 1);
                    AppendDiffLine(std::wstring(num) + linesA[idx], colEqual);
                    if (++lineCount > 8000) goto done;
                }
            }
        }
        else if (h.type == ChronoFile::DiffType::DT_DELETE) {
            for (int i = 0; i < h.oldCount; ++i) {
                int idx = h.oldStart + i;
                if (idx >= 0 && idx < (int)linesA.size()) {
                    wchar_t num[32];
                    swprintf_s(num, L"- %4d | ", idx + 1);
                    AppendDiffLine(std::wstring(num) + linesA[idx], colDelete);
                    if (++lineCount > 8000) goto done;
                }
            }
        }
        else if (h.type == ChronoFile::DiffType::DT_INSERT) {
            for (int i = 0; i < h.newCount; ++i) {
                int idx = h.newStart + i;
                if (idx >= 0 && idx < (int)linesB.size()) {
                    wchar_t num[32];
                    swprintf_s(num, L"+ %4d | ", idx + 1);
                    AppendDiffLine(std::wstring(num) + linesB[idx], colInsert);
                    if (++lineCount > 8000) goto done;
                }
            }
        }
    }
done:
    if (lineCount > 8000)
        AppendDiffLine(L"… (вывод обрезан)", colMeta);

    SendMessageW(m_hDiffPanel, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(m_hDiffPanel, nullptr, TRUE);

    // курсор в начало
    CHARRANGE top = { 0, 0 };
    SendMessageW(m_hDiffPanel, EM_EXSETSEL, 0, (LPARAM)&top);
    SendMessageW(m_hDiffPanel, EM_SCROLLCARET, 0, 0);
}

LRESULT MainWindow::OnCtlColorStatic(WPARAM wParam, LPARAM lParam) {
    HDC hdc = (HDC)wParam;
    HWND hCtl = (HWND)lParam;
    SetBkMode(hdc, OPAQUE);

    if (hCtl == m_hStatusBar) {
        SetTextColor(hdc, RGB(90, 90, 95));
        return (LRESULT)m_hbrStatus;
    }
    if (hCtl == m_hLabelHeader) {
        SetTextColor(hdc, RGB(40, 40, 42));
        return (LRESULT)m_hbrWindow;
    }
    if (hCtl == m_hSepUnderToolbar || hCtl == m_hSepSidebar || hCtl == m_hSepAboveStatus) {
        return (LRESULT)m_hbrSeparator;
    }
    return (LRESULT)m_hbrWindow;
}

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

    case WM_CTLCOLORSTATIC:
        return self->OnCtlColorStatic(wParam, lParam);

    case WM_COMMAND:
        self->OnCommand(LOWORD(wParam));
        return 0;

    case WM_NOTIFY: {
        NMHDR* hdr = (NMHDR*)lParam;
        if (!hdr) return 0;

        if (hdr->code == HDN_BEGINTRACKW || hdr->code == HDN_BEGINTRACKA ||
            hdr->code == HDN_DIVIDERDBLCLICKW || hdr->code == HDN_DIVIDERDBLCLICKA) {
            HWND hHdr = ListView_GetHeader(self->m_hSidebar);
            if (hHdr && hdr->hwndFrom == hHdr)
                return TRUE;
        }

        if (hdr->idFrom == ChronoFile::Const::ID_LIST_FOLDERS) {
            if (hdr->code == NM_CLICK || hdr->code == LVN_ITEMCHANGED) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv && hdr->code == NM_CLICK && lv->iItem >= 0)
                    self->OnFolderSelected(lv->iItem);
                else if (lv && hdr->code == LVN_ITEMCHANGED &&
                    (lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0)
                    self->OnFolderSelected(lv->iItem);
            }
        }

        if (hdr->idFrom == ChronoFile::Const::ID_LIST_FILES) {
            if (hdr->code == NM_CLICK || hdr->code == LVN_ITEMCHANGED) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv && hdr->code == NM_CLICK && lv->iItem >= 0)
                    self->OnFileSelected(lv->iItem);
                else if (lv && hdr->code == LVN_ITEMCHANGED &&
                    (lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0)
                    self->OnFileSelected(lv->iItem);
            }
            if (hdr->code == NM_DBLCLK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv && lv->iItem >= 0) {
                    self->OnFileSelected(lv->iItem);
                    self->OnFileHistoryClicked();
                }
            }
        }

        if (hdr->idFrom == ChronoFile::Const::ID_LIST_HISTORY) {
            if (hdr->code == LVN_ITEMCHANGED || hdr->code == NM_CLICK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv && lv->iItem >= 0) {
                    if (hdr->code == NM_CLICK || (lv->uNewState & LVIS_SELECTED)) {
                        self->m_selectedVersionIndex = lv->iItem;
                        if (self->m_hBtnRestore) EnableWindow(self->m_hBtnRestore, TRUE);
                        if (self->m_hBtnFileOpen) EnableWindow(self->m_hBtnFileOpen, TRUE);
                    }
                }
            }
            if (hdr->code == NM_DBLCLK) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (lv && lv->iItem >= 0)
                    self->OnVersionSelected(lv->iItem);
            }
        }
        return 0;
    }

    case WM_CLOSE:
        if (!self->m_exitRequested) {
            self->MinimizeToTray();
            return 0;
        }
        self->RemoveTrayIcon();
        DestroyWindow(hwnd);
        return 0;

    case ChronoFile::Const::WM_TRAYICON:
        if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
            self->ShowFromTray();
        }
        else if (lParam == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, ChronoFile::Const::ID_TRAY_SHOW, L"Открыть ChronoFile");
            AppendMenuW(menu, MF_STRING, ChronoFile::Const::ID_TRAY_EXIT, L"Выход");
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_RIGHTALIGN,
                pt.x, pt.y, 0, hwnd, nullptr);
            DestroyMenu(menu);
            if (cmd == ChronoFile::Const::ID_TRAY_SHOW)
                self->ShowFromTray();
            else if (cmd == ChronoFile::Const::ID_TRAY_EXIT) {
                self->m_exitRequested = true;
                self->RemoveTrayIcon();
                DestroyWindow(hwnd);
            }
        }
        return 0;

    case WM_DESTROY:
        self->RemoveTrayIcon();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
