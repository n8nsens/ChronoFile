#pragma once
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>

struct FolderInfo {
    std::wstring path;
    int fileCount;
    std::wstring lastChange;
};

struct FileInfo {
    std::wstring name;
    std::wstring date;
    std::wstring size;
};

struct VersionInfo {
    int number;
    std::wstring date;
    std::wstring size;
    std::wstring hash;
};

enum class ContentView {
    Empty,
    Files,
    History,
    Diff
};

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    HWND Create(HINSTANCE hInstance);
    void Show();
    void RunMessageLoop();

private:
    HWND m_hwnd = nullptr;

    // Кнопки тулбара
    HWND m_hBtnAddFolder = nullptr;
    HWND m_hBtnSettings = nullptr;
    HWND m_hBtnAbout = nullptr;

    // Кнопки действий с файлом (справа от заголовка)
    HWND m_hBtnFileHistory = nullptr;
    HWND m_hBtnFileOpen = nullptr;

    // Кнопка "Назад"
    HWND m_hBtnBack = nullptr;

    // Основные контролы
    HWND m_hSidebar = nullptr;
    HWND m_hLabelHeader = nullptr;
    HWND m_hListFiles = nullptr;
    HWND m_hListHistory = nullptr;
    HWND m_hDiffPanel = nullptr;
    HWND m_hStatusBar = nullptr;

    // Разделители
    HWND m_hSepUnderToolbar = nullptr;
    HWND m_hSepSidebar = nullptr;
    HWND m_hSepAboveStatus = nullptr;

    HFONT m_hFont = nullptr;
    HFONT m_hFontBold = nullptr;
    HFONT m_hFontTitle = nullptr;

    // Кисти
    HBRUSH m_hbrWindow = nullptr;
    HBRUSH m_hbrSidebar = nullptr;
    HBRUSH m_hbrStatus = nullptr;
    HBRUSH m_hbrSeparator = nullptr;

    // Данные
    std::vector<FolderInfo>  m_folders;
    std::vector<FileInfo>    m_currentFiles;
    std::vector<VersionInfo> m_currentVersions;

    // Состояние
    ContentView m_currentView = ContentView::Empty;
    int m_selectedFolderIndex = -1;
    int m_selectedFileIndex = -1;  // индекс выбранного файла
    std::wstring m_selectedFileName;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void CreateControls(HWND hwnd);
    void LayoutControls(int width, int height);
    void ShowView(ContentView view);
    void UpdateHeader(const std::wstring& text, bool showBack);
    void UpdateFileActionButtons(bool enable);

    void LoadTestData();
    void PopulateFolderList();
    void LoadFilesForFolder(int folderIndex);
    void PopulateFilesList();
    void LoadVersionsForFile(const std::wstring& fileName);
    void PopulateHistoryList();

    void OnFolderSelected(int index);
    void OnFileSelected(int index);
    void OnFileHistoryClicked();
    void OnFileOpenClicked();
    void OnVersionSelected(int index);
    void GoBack();
    void OnCommand(int id);
    void UpdateStatus(const std::wstring& text);

    LRESULT OnCtlColorStatic(WPARAM wParam, LPARAM lParam);
};