#pragma once
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <memory>
#include <thread>
#include "Database.h"
#include "Monitor.h"

class Storage;

// UI-структуры (отдельные от Db*)
struct UiFolderInfo {
    int64_t id = 0;
    std::wstring path;
    int fileCount = 0;
    std::wstring lastChange;
};

struct UiFileInfo {
    int64_t id = 0;
    std::wstring name;
    std::wstring fullPath;
    std::wstring date;
    std::wstring size;
    int versionCount = 0;
    bool deleted = false;
};

struct UiVersionInfo {
    int64_t id = 0;       // DB version id
    int number = 0;       // порядковый номер для UI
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
    MainWindow(Database* db, Storage* storage);
    ~MainWindow();

    HWND Create(HINSTANCE hInstance);
    void Show();
    void MinimizeToTray();
    void RunMessageLoop();

private:
    HWND m_hwnd = nullptr;
    NOTIFYICONDATAW m_nid = {};
    bool m_exitRequested = false;
    bool m_trayAdded = false;


    HWND m_hBtnAddFolder = nullptr;
    HWND m_hBtnSettings = nullptr;
    HWND m_hBtnAbout = nullptr;
    HWND m_hBtnRefresh = nullptr;
    HWND m_hBtnUnwatch = nullptr;
    HWND m_hBtnBack = nullptr;
    HWND m_hBtnFileHistory = nullptr;
    HWND m_hBtnFileOpen = nullptr;
    HWND m_hBtnFileRemove = nullptr;
    HWND m_hBtnFileCompare = nullptr;
    HWND m_hBtnRestore = nullptr;

    HWND m_hSidebar = nullptr;
    HWND m_hLabelHeader = nullptr;
    HWND m_hWelcome = nullptr;
    HWND m_hListFiles = nullptr;
    HWND m_hListHistory = nullptr;
    HWND m_hDiffPanel = nullptr;   // RichEdit — цветной diff
    HWND m_hStatusBar = nullptr;

    HWND m_hSepUnderToolbar = nullptr;
    HWND m_hSepSidebar = nullptr;
    HWND m_hSepAboveStatus = nullptr;

    HFONT m_hFont = nullptr;
    HFONT m_hFontBold = nullptr;
    HFONT m_hFontTitle = nullptr;
    HFONT m_hFontMono = nullptr;

    HBRUSH m_hbrWindow = nullptr;
    HBRUSH m_hbrSidebar = nullptr;
    HBRUSH m_hbrStatus = nullptr;
    HBRUSH m_hbrSeparator = nullptr;

    Database* m_db = nullptr;
    Storage* m_storage = nullptr;

    std::vector<std::unique_ptr<Monitor>> m_monitors;
    std::vector<std::thread> m_monitorThreads;

    std::vector<UiFolderInfo>  m_folders;
    std::vector<UiFileInfo>    m_currentFiles;
    std::vector<UiVersionInfo> m_currentVersions;

    ContentView m_currentView = ContentView::Empty;
    int m_selectedFolderIndex = -1;
    int m_selectedFileIndex = -1;
    int m_selectedVersionIndex = -1;
    std::wstring m_selectedFileName;
    std::wstring m_selectedFilePath;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void CreateControls(HWND hwnd);
    void LayoutControls(int width, int height);
    void ShowView(ContentView view);
    void UpdateHeader(const std::wstring& text, bool showBack);
    void UpdateFileActionButtons(bool enable);
    void UpdateStatus(const std::wstring& text);

    void ReloadFoldersFromDb();
    void PopulateFolderList();
    void LoadFilesForFolder(int folderIndex);
    void PopulateFilesList();
    void LoadVersionsForFile(int64_t fileId);
    void PopulateHistoryList();

    void OnFolderSelected(int index);
    void OnFileSelected(int index);
    void OnFileHistoryClicked();
    void OnFileOpenClicked();
    void OnFileRemoveClicked();
    void OnUnwatchFolder();
    void OnFileCompareClicked();
    void OnVersionSelected(int index);
    void OnRestoreClicked();
    void OnAddFolder();
    void OnRefresh();
    void StartMonitorForFolder(const std::wstring& path);
    void StopAllMonitors();
    void AddTrayIcon();
    void RemoveTrayIcon();
    void ShowFromTray();
    void EnableBackgroundAutostart();

    void GoBack();
    void OnCommand(int id);

    void ShowTextDiff(int64_t versionIdA, int64_t versionIdB);
    std::vector<std::wstring> ReadTextFileLines(const std::wstring& path);
    void SetDiffRichText(const std::wstring& plainFallback);
    void AppendDiffLine(const std::wstring& line, COLORREF color);

    LRESULT OnCtlColorStatic(WPARAM wParam, LPARAM lParam);
};
