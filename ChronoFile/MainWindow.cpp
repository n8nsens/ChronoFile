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
    if (m_hFontTitle) DeleteObject(m_hFontTitle);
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
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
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

// ==================== Создание контролов ====================

void MainWindow::CreateControls(HWND hwnd) {
    const int btnW = ChronoFile::Layout::BUTTON_WIDTH;
    const int btnH = ChronoFile::Layout::BUTTON_HEIGHT;
    const int pad = ChronoFile::Layout::PADDING_MEDIUM;
    const int sp = ChronoFile::Layout::BUTTON_SPACING;
    const int toolbarH = ChronoFile::Layout::TOOLBAR_HEIGHT;

    // ---- Кнопки тулбара ----
    m_hBtnAddFolder = CreateWindowExW(
        0, L"BUTTON", L"＋ Папка",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad, (toolbarH - btnH) / 2, 100, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_ADD_FOLDER,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnAddFolder, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnSettings = CreateWindowExW(
        0, L"BUTTON", L"⚙",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + 100 + sp, (toolbarH - btnH) / 2, 40, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_SETTINGS,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnSettings, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_hBtnAbout = CreateWindowExW(
        0, L"BUTTON", L"?",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        pad + 100 + sp + 40 + sp, (toolbarH - btnH) / 2, 40, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_ABOUT,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnAbout, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // ---- Кнопка "Назад" ----
    m_hBtnBack = CreateWindowExW(
        0, L"BUTTON", L"← Назад",
        WS_CHILD | BS_PUSHBUTTON,
        0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_BACK,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnBack, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // ---- Кнопки действий с файлом ----
    m_hBtnFileHistory = CreateWindowExW(
        0, L"BUTTON", L"История",
        WS_CHILD | BS_PUSHBUTTON,
        0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_FILE_HISTORY,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnFileHistory, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnFileHistory, FALSE);

    m_hBtnFileOpen = CreateWindowExW(
        0, L"BUTTON", L"Открыть",
        WS_CHILD | BS_PUSHBUTTON,
        0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_FILE_OPEN,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnFileOpen, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnFileOpen, FALSE);

    m_hBtnFileCompare = CreateWindowExW(
        0, L"BUTTON", L"Сравнить",
        WS_CHILD | BS_PUSHBUTTON,
        0, 0, 90, btnH,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_BTN_FILE_COMPARE,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hBtnFileCompare, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    EnableWindow(m_hBtnFileCompare, FALSE);

    // ---- Разделители ----
    m_hSepUnderToolbar = CreateWindowExW(
        0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 10, 1, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr
    );
    m_hSepSidebar = CreateWindowExW(
        0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 1, 10, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr
    );
    m_hSepAboveStatus = CreateWindowExW(
        0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
        0, 0, 10, 1, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr
    );

    // ---- Сайдбар ----
    m_hSidebar = CreateWindowExW(
        0, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_FOLDERS,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hSidebar, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hSidebar,
        LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SendMessageW(m_hSidebar, LVM_SETBKCOLOR, 0, (LPARAM)RGB(246, 247, 249));

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = (LPWSTR)L"Папка";
        col.cx = 150; col.iSubItem = 0;
        ListView_InsertColumn(m_hSidebar, 0, &col);

        col.pszText = (LPWSTR)L"Файлы";
        col.cx = 50; col.iSubItem = 1;
        ListView_InsertColumn(m_hSidebar, 1, &col);

        col.pszText = (LPWSTR)L"Изменён";
        col.cx = 95; col.iSubItem = 2;
        ListView_InsertColumn(m_hSidebar, 2, &col);
    }

    // ---- Заголовок ----
    m_hLabelHeader = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LABEL_HEADER,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hLabelHeader, WM_SETFONT, (WPARAM)m_hFontTitle, TRUE);

    // ---- Список файлов ----
    m_hListFiles = CreateWindowExW(
        0, WC_LISTVIEWW, nullptr,
        WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_FILES,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hListFiles, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hListFiles,
        LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SendMessageW(m_hListFiles, LVM_SETBKCOLOR, 0, (LPARAM)RGB(255, 255, 255));

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = (LPWSTR)L"Имя";
        col.cx = 300; col.iSubItem = 0;
        ListView_InsertColumn(m_hListFiles, 0, &col);

        col.pszText = (LPWSTR)L"Дата";
        col.cx = 150; col.iSubItem = 1;
        ListView_InsertColumn(m_hListFiles, 1, &col);

        col.pszText = (LPWSTR)L"Размер";
        col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(m_hListFiles, 2, &col);
    }

    // ---- Список истории ----
    m_hListHistory = CreateWindowExW(
        0, WC_LISTVIEWW, nullptr,
        WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_LIST_HISTORY,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hListHistory, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    ListView_SetExtendedListViewStyle(m_hListHistory,
        LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SendMessageW(m_hListHistory, LVM_SETBKCOLOR, 0, (LPARAM)RGB(255, 255, 255));

    {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = (LPWSTR)L"Версия";
        col.cx = 60; col.iSubItem = 0;
        ListView_InsertColumn(m_hListHistory, 0, &col);

        col.pszText = (LPWSTR)L"Дата";
        col.cx = 150; col.iSubItem = 1;
        ListView_InsertColumn(m_hListHistory, 1, &col);

        col.pszText = (LPWSTR)L"Размер";
        col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(m_hListHistory, 2, &col);

        col.pszText = (LPWSTR)L"Хэш";
        col.cx = 160; col.iSubItem = 3;
        ListView_InsertColumn(m_hListHistory, 3, &col);
    }

    // ---- Diff-панель (пустая, без текста-заглушки) ----
    m_hDiffPanel = CreateWindowExW(
        0, L"STATIC", L"",
        WS_CHILD | SS_CENTER,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_DIFF_PANEL,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hDiffPanel, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // ---- Статусбар ----
    m_hStatusBar = CreateWindowExW(
        0, L"STATIC", L"Готово",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0,
        hwnd, (HMENU)(INT_PTR)ChronoFile::Const::ID_STATUSBAR,
        GetModuleHandleW(nullptr), nullptr
    );
    SendMessageW(m_hStatusBar, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    LoadTestData();
    PopulateFolderList();
}

// ==================== Layout ====================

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

    int validCount = 0;
    if (m_hSidebar) validCount++;
    if (m_hSepUnderToolbar) validCount++;
    if (m_hSepSidebar) validCount++;
    if (m_hSepAboveStatus) validCount++;
    if (m_hBtnBack) validCount++;
    if (m_hLabelHeader) validCount++;
    if (m_hBtnFileHistory) validCount++;
    if (m_hBtnFileOpen) validCount++;
    if (m_hBtnFileCompare) validCount++;
    if (m_hListFiles) validCount++;
    if (m_hListHistory) validCount++;
    if (m_hDiffPanel) validCount++;
    if (m_hStatusBar) validCount++;

    if (validCount == 0) return;

    HDWP hdwp = BeginDeferWindowPos(validCount);
    if (!hdwp) return;

    if (m_hSidebar) {
        hdwp = DeferWindowPos(hdwp, m_hSidebar, nullptr,
            0, toolbarH + 1, sidebarW, middleH, SWP_NOZORDER);
    }

    if (m_hSepUnderToolbar) {
        hdwp = DeferWindowPos(hdwp, m_hSepUnderToolbar, nullptr,
            0, toolbarH, width, 1, SWP_NOZORDER);
    }
    if (m_hSepSidebar) {
        hdwp = DeferWindowPos(hdwp, m_hSepSidebar, nullptr,
            sidebarW, toolbarH + 1, 1, middleH, SWP_NOZORDER);
    }
    if (m_hSepAboveStatus) {
        hdwp = DeferWindowPos(hdwp, m_hSepAboveStatus, nullptr,
            0, height - statusH - 1, width, 1, SWP_NOZORDER);
    }

    bool showBack = (m_currentView == ContentView::History || m_currentView == ContentView::Diff);
    bool showFileActions = (m_currentView == ContentView::Files);

    if (showBack) {
        if (m_hBtnBack) {
            hdwp = DeferWindowPos(hdwp, m_hBtnBack, nullptr,
                contentX + pad, toolbarH + 1 + (headerH - btnH) / 2,
                90, btnH, SWP_NOZORDER);
        }
        if (m_hLabelHeader) {
            hdwp = DeferWindowPos(hdwp, m_hLabelHeader, nullptr,
                contentX + pad + 100, toolbarH + 1, contentW - pad - 110, headerH, SWP_NOZORDER);
        }
    }
    else if (showFileActions) {
        int labelWidth = contentW - 310 - pad * 2;
        if (labelWidth < 100) labelWidth = 100;

        if (m_hLabelHeader) {
            hdwp = DeferWindowPos(hdwp, m_hLabelHeader, nullptr,
                contentX + pad, toolbarH + 1, labelWidth, headerH, SWP_NOZORDER);
        }
        if (m_hBtnFileHistory) {
            hdwp = DeferWindowPos(hdwp, m_hBtnFileHistory, nullptr,
                contentX + pad + labelWidth + 10, toolbarH + 1 + (headerH - btnH) / 2,
                90, btnH, SWP_NOZORDER);
        }
        if (m_hBtnFileOpen) {
            hdwp = DeferWindowPos(hdwp, m_hBtnFileOpen, nullptr,
                contentX + pad + labelWidth + 110, toolbarH + 1 + (headerH - btnH) / 2,
                90, btnH, SWP_NOZORDER);
        }
        if (m_hBtnFileCompare) {
            hdwp = DeferWindowPos(hdwp, m_hBtnFileCompare, nullptr,
                contentX + pad + labelWidth + 210, toolbarH + 1 + (headerH - btnH) / 2,
                90, btnH, SWP_NOZORDER);
        }
    }
    else {
        if (m_hLabelHeader) {
            hdwp = DeferWindowPos(hdwp, m_hLabelHeader, nullptr,
                contentX + pad, toolbarH + 1, contentW - pad * 2, headerH, SWP_NOZORDER);
        }
    }

    if (m_hListFiles) {
        hdwp = DeferWindowPos(hdwp, m_hListFiles, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    }
    if (m_hListHistory) {
        hdwp = DeferWindowPos(hdwp, m_hListHistory, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    }
    if (m_hDiffPanel) {
        hdwp = DeferWindowPos(hdwp, m_hDiffPanel, nullptr, contentX, listY, contentW, listH, SWP_NOZORDER);
    }

    if (m_hStatusBar) {
        hdwp = DeferWindowPos(hdwp, m_hStatusBar, nullptr,
            0, height - statusH, width, statusH, SWP_NOZORDER);
    }

    EndDeferWindowPos(hdwp);
}

// ==================== Навигация ====================

void MainWindow::ShowView(ContentView view) {
    m_currentView = view;

    ShowWindow(m_hListFiles, SW_HIDE);
    ShowWindow(m_hListHistory, SW_HIDE);
    ShowWindow(m_hDiffPanel, SW_HIDE);
    ShowWindow(m_hBtnFileHistory, SW_HIDE);
    ShowWindow(m_hBtnFileOpen, SW_HIDE);
    ShowWindow(m_hBtnFileCompare, SW_HIDE);

    switch (view) {
    case ContentView::Empty:
        break;
    case ContentView::Files:
        ShowWindow(m_hListFiles, SW_SHOW);
        ShowWindow(m_hBtnFileHistory, SW_SHOW);
        ShowWindow(m_hBtnFileOpen, SW_SHOW);
        ShowWindow(m_hBtnFileCompare, SW_SHOW);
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

void MainWindow::UpdateFileActionButtons(bool enable) {
    EnableWindow(m_hBtnFileHistory, enable);
    EnableWindow(m_hBtnFileOpen, enable);
    EnableWindow(m_hBtnFileCompare, enable);
}

void MainWindow::UpdateStatus(const std::wstring& text) {
    if (m_hStatusBar) SetWindowTextW(m_hStatusBar, text.c_str());
}

// ==================== Данные ====================

void MainWindow::LoadTestData() {
    m_folders.clear();
    m_folders.push_back({ L"C:\\Users\\User\\Documents", 4, L"15.03.2026" });
    m_folders.push_back({ L"C:\\Users\\User\\Work", 3, L"14.03.2026" });
    m_folders.push_back({ L"C:\\Projects\\ChronoFile", 6, L"15.03.2026" });
    m_folders.push_back({ L"D:\\Kours_SP_3\\Test", 2, L"06.12.2026" });
}

void MainWindow::PopulateFolderList() {
    if (!m_hSidebar) return;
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
    }
    m_selectedFileIndex = -1;
    UpdateFileActionButtons(false);
}

void MainWindow::LoadVersionsForFile(const std::wstring&) {
    m_currentVersions.clear();
    m_currentVersions.push_back({ 5, L"15.03.2026 14:20", L"245 КБ", L"a3f8c2e1" });
    m_currentVersions.push_back({ 4, L"14.03.2026 18:05", L"240 КБ", L"b7d1a9f0" });
    m_currentVersions.push_back({ 3, L"13.03.2026 09:30", L"238 КБ", L"c4e2b8d3" });
    m_currentVersions.push_back({ 2, L"12.03.2026 16:40", L"210 КБ", L"d9f5c1a7" });
    m_currentVersions.push_back({ 1, L"10.03.2026 11:00", L"180 КБ", L"e2a6d4b9" });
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

    wchar_t buf[64];
    swprintf_s(buf, L"%d элементов", f.fileCount);
    UpdateStatus(buf);
}

void MainWindow::OnFileSelected(int index) {
    if (index < 0 || index >= (int)m_currentFiles.size()) return;
    m_selectedFileIndex = index;
    m_selectedFileName = m_currentFiles[index].name;
    UpdateFileActionButtons(true);
}

void MainWindow::OnFileHistoryClicked() {
    if (m_selectedFileIndex < 0) return;

    LoadVersionsForFile(m_selectedFileName);
    PopulateHistoryList();

    if (m_currentView != ContentView::History) {
        ShowView(ContentView::History);
    }

    UpdateHeader(L"История: " + m_selectedFileName, true);

    wchar_t buf[128];
    swprintf_s(buf, L"%d версий", (int)m_currentVersions.size());
    UpdateStatus(buf);
}

void MainWindow::OnFileOpenClicked() {
    if (m_selectedFileIndex < 0) return;

    MessageBoxW(m_hwnd,
        (L"Открытие файла в программе по умолчанию:\n" + m_selectedFileName).c_str(),
        L"ChronoFile", MB_OK | MB_ICONINFORMATION);
}

void MainWindow::OnFileCompareClicked() {
    if (m_selectedFileIndex < 0) return;

    LoadVersionsForFile(m_selectedFileName);

    // Проверяем, что есть хотя бы 2 версии для сравнения
    if (m_currentVersions.size() < 2) {
        MessageBoxW(m_hwnd, L"Недостаточно версий для сравнения", L"ChronoFile", MB_OK | MB_ICONWARNING);
        return;
    }

    ShowView(ContentView::Diff);

    std::wstring title = L"Сравнение: " + m_selectedFileName + L" (v" +
        std::to_wstring(m_currentVersions[0].number) + L" ↔ v" +
        std::to_wstring(m_currentVersions[1].number) + L")";
    UpdateHeader(title, true);
    UpdateStatus(L"Режим сравнения версий");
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
        MessageBoxW(m_hwnd, L"Добавление папки (заглушка)", L"ChronoFile", MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_SETTINGS:
        MessageBoxW(m_hwnd, L"Настройки (заглушка)", L"ChronoFile", MB_OK | MB_ICONINFORMATION);
        break;
    case ChronoFile::Const::ID_BTN_ABOUT:
        MessageBoxW(m_hwnd, L"ChronoFile v0.1\n\nСистема версионирования файлов.\nКурсовой проект.\n\n© 2026",
            L"О программе", MB_OK | MB_ICONINFORMATION);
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
    case ChronoFile::Const::ID_BTN_FILE_COMPARE:
        OnFileCompareClicked();
        break;
    }
}

// ==================== Окраска ====================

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
    if (hCtl == m_hDiffPanel) {
        SetTextColor(hdc, RGB(110, 110, 115));
        return (LRESULT)m_hbrWindow;
    }
    if (hCtl == m_hSepUnderToolbar || hCtl == m_hSepSidebar || hCtl == m_hSepAboveStatus) {
        return (LRESULT)m_hbrSeparator;
    }

    return (LRESULT)m_hbrWindow;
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

    case WM_CTLCOLORSTATIC:
        return self->OnCtlColorStatic(wParam, lParam);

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
            if (hdr->code == NM_CLICK || hdr->code == LVN_ITEMCHANGED) {
                NMLISTVIEW* lv = (NMLISTVIEW*)lParam;
                if (hdr->code == NM_CLICK && lv->iItem >= 0) {
                    self->OnFileSelected(lv->iItem);
                }
                else if (hdr->code == LVN_ITEMCHANGED &&
                    (lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0) {
                    self->OnFileSelected(lv->iItem);
                }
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