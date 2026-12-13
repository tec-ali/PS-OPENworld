#pragma once

#include "downloads.h"
#include "fs.h"
#include "gfx.h"
#include "html.h"
#include "webproxy.h"
#include "updater.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#define APP_NAME    "OpenWorld"
#ifndef APP_VERSION
#define APP_VERSION "1.6.1"
#endif
#define APP_AUTHOR  "tec-ali"

struct Settings {
    std::string pkgDir;
    std::string otherDir;
    bool        confirmDownloads = true;
    bool        notifications = true;
    bool        showHidden = false;
    bool        adBlock = true;
    int         confirmButton = -1; // -1 = automatic (console setting), 0 = Cross, 1 = Circle
    int         language = -1; // -1 = automatic (system language), 0 = English, 1 = German
};

struct Bookmark {
    std::string title;
    std::string url;
};

class App {
public:
    int run();

private:
    enum Tab { TAB_BROWSER, TAB_DOWNLOADS, TAB_FILES, TAB_SETTINGS, TAB_COUNT };

    // ---- lifecycle / persistence
    void loadSettings();
    void saveSettings();
    void loadBookmarks();
    void saveBookmarks();
    void applyLanguage();
    void applyConfirmButton();
    std::string accessText() const;

    // ---- frame
    void frame(bool handleInput);
    void handleInput(uint32_t pressed);
    void render();
    void renderBackground();
    void renderHeader();
    void renderDownloadWidget(int x, int y, int w, int h);
    void renderFooter();
    void renderToasts();
    void renderModal();
    void renderBrowser();
    void renderDownloads();
    void renderFiles();
    void renderSettings();
    void renderPanel(int x, int y, int w, int h);
    void renderScrollbar(int x, int y, int h, float scroll, float content, float view);

    // ---- browser
    struct Row { int block; int y; int h; };
    struct HistoryEntry { Page page; int sel; float scroll; };
    void browserInput(uint32_t p);
    void openHome();
    void navigate(const std::string& url, bool pushHistory = true);
    void setPage(const Page& page);
    void layoutPage();
    void pollPageLoad();
    void openSelected();
    void editAddress();
    void requestDownload(const std::string& url, const std::string& name, int64_t size);
    void startDownload(const std::string& url, const std::string& name);
    void browserMenu();
    void showWebsite(const std::string& url, bool direct = false);
    std::string targetDirFor(const std::string& name);
    int  nextSelectable(int from, int dir);

    // ---- downloads tab
    void downloadsInput(uint32_t p);

    // ---- files tab
    void filesInput(uint32_t p);
    void openDir(const std::string& path, const std::string& selectName = "");
    void refreshDir();
    void deleteSelected();
    void filesMenu();

    // ---- settings tab
    void settingsInput(uint32_t p);

    // ---- modal & toast helpers
    struct Modal {
        bool                      open = false;
        bool                      menu = false;
        bool                      danger = false;
        Icon                      icon = ICON_WARN;
        std::string               title;
        std::string               message;
        std::vector<std::string>  options;
        int                       sel = 0;
        std::function<void(int)>  cb;
    };
    void confirm(const std::string& title, const std::string& message, const std::vector<std::string>& buttons,
                 std::function<void(int)> cb, bool danger = false, Icon icon = ICON_WARN, int defaultSel = 0);
    void menu(const std::string& title, const std::vector<std::string>& options, std::function<void(int)> cb);
    void toast(const std::string& text, Color color, Icon icon = ICON_CHECK);
    bool askText(const std::string& title, const std::string& initial, std::string& out, bool url);

    struct Toast { std::string text; Color color; Icon icon; uint64_t at; };

    Gfx       gfx_;
    Settings  settings_;
    std::vector<Bookmark> bookmarks_;
    DownloadManager downloads_;
    WebProxy        proxy_;
    struct WebDownload { std::string url, name; };
    std::mutex               webDlMtx_;
    std::vector<WebDownload> webDls_;
    bool                     inWebView_ = false;

    // updates
    std::mutex  updMtx_;
    UpdateInfo  upd_;
    bool        updReady_ = false;    // a check finished (guarded by updMtx_)
    bool        updChecking_ = false;
    bool        updManual_ = false;
    bool        updPrompted_ = false;
    int         updDlId_ = -1;
    std::string updStatus_;
    void checkForUpdates(bool manual);
    void pollUpdate();
    void askToUpdate(const UpdateInfo& u);
    void startUpdate(const UpdateInfo& u);
    void installUpdate(const std::string& path);
    void removeOldUpdateFiles();
    void drainWebDownloads();

    bool      quit_ = false;
    Tab       tab_ = TAB_BROWSER;
    float     tabAnim_ = 0;
    uint32_t  held_ = 0;
    uint64_t  repeatAt_ = 0;
    uint64_t  now_ = 0;
    uint64_t  lastRender_ = 0;
    bool      dirty_ = true;
    Modal     modal_;
    std::vector<Toast> toasts_;
    bool      fullAccess_ = false;
    std::string accessStatus_;
    std::string busyText_;

    // browser state
    Page      page_;
    bool      isHome_ = true;
    std::vector<Row> rows_;
    int       contentH_ = 0;
    int       sel_ = 0;
    float     scroll_ = 0, scrollTarget_ = 0;
    std::vector<HistoryEntry> history_;
    std::thread loadThread_;
    std::mutex  loadMtx_;
    bool        loading_ = false;
    std::atomic<int> loadToken_{0};
    bool        loadReady_ = false;
    bool        crumbIdlePending_ = false;
    std::string loadUrl_;
    std::string loadError_;
    Page        loadPage_;
    bool        loadIsFile_ = false;
    std::string loadFileName_;
    int64_t     loadFileSize_ = -1;
    bool        loadPush_ = true;

    // downloads tab state
    int       dlSel_ = 0;
    float     dlScroll_ = 0;

    // files state
    std::string cwd_ = "/";
    std::vector<FsEntry> entries_;
    std::string dirError_;
    int       fileSel_ = 0;
    float     fileScroll_ = 0;

    // settings state
    int       setSel_ = 0;
};
