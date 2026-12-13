#include "app.h"
#include "i18n.h"
#include "platform.h"
#include "startup.h"
#include "thread.h"
#include "util.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

// ---------------------------------------------------------------------------
// Theme
// ---------------------------------------------------------------------------
namespace theme {
const Color bgTop     = rgb(0x0a0f1f);
const Color bgBottom  = rgb(0x0e1630);
const Color panel     = rgb(0x121a33);
const Color panel2    = rgb(0x18223f);
const Color raised    = rgb(0x1f2a4d);
const Color line      = rgb(0x26315a);
const Color text      = rgb(0xeef2ff);
const Color dim       = rgb(0x9aa5c8);
const Color faint     = rgb(0x5f6a92);
const Color accent    = rgb(0x5b7cfa);
const Color accent2   = rgb(0x9b6cf6);
const Color green     = rgb(0x2fd3a0);
const Color orange    = rgb(0xffb547);
const Color red       = rgb(0xff5d6c);
const Color folder    = rgb(0xf6c453);
const Color link      = rgb(0x86a8ff);
} // namespace theme

static const int W = 1920, H = 1080;
static const int MARGIN = 60;
static const int CONTENT_Y = 150;
static const int FOOTER_Y = 1004;

static const char* TAB_NAMES[] = {"Browser", "Downloads", "Files", "Settings"};
static const Icon  TAB_ICONS[] = {ICON_GLOBE, ICON_DOWNLOAD, ICON_FOLDER, ICON_SETTINGS};

static const uint32_t REPEATABLE = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_L2 | BTN_R2;

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------
void App::loadSettings()
{
    settings_.pkgDir = plat::defaultPkgDir();
    settings_.otherDir = util::joinPath(util::parentPath(plat::defaultPkgDir()), "downloads");
    std::ifstream f(util::joinPath(plat::configDir(), "settings.ini"));
    std::string line;
    while (std::getline(f, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = util::trim(line.substr(0, eq)), v = util::trim(line.substr(eq + 1));
        if (k == "pkg_dir" && !v.empty()) settings_.pkgDir = v;
        else if (k == "other_dir" && !v.empty()) settings_.otherDir = v;
        else if (k == "confirm_downloads") settings_.confirmDownloads = v == "1";
        else if (k == "notifications") settings_.notifications = v == "1";
        else if (k == "show_hidden") settings_.showHidden = v == "1";
        else if (k == "ad_block") settings_.adBlock = v == "1";
        else if (k == "confirm_button") settings_.confirmButton = v == "cross" ? 0 : (v == "circle" ? 1 : -1);
        else if (k == "language") settings_.language = v == "en" ? 0 : (v == "de" ? 1 : -1);
    }
}

void App::saveSettings()
{
    util::mkdirs(plat::configDir());
    std::ofstream f(util::joinPath(plat::configDir(), "settings.ini"));
    f << "pkg_dir=" << settings_.pkgDir << "\n"
      << "other_dir=" << settings_.otherDir << "\n"
      << "confirm_downloads=" << (settings_.confirmDownloads ? 1 : 0) << "\n"
      << "notifications=" << (settings_.notifications ? 1 : 0) << "\n"
      << "show_hidden=" << (settings_.showHidden ? 1 : 0) << "\n"
      << "ad_block=" << (settings_.adBlock ? 1 : 0) << "\n"
      << "confirm_button=" << (settings_.confirmButton == 0 ? "cross" : settings_.confirmButton == 1 ? "circle" : "auto") << "\n"
      << "language=" << (settings_.language == 0 ? "en" : settings_.language == 1 ? "de" : "auto") << "\n";
}

void App::applyConfirmButton()
{
    bool circle = settings_.confirmButton == -1 ? plat::systemCircleIsEnter() : settings_.confirmButton == 1;
    plat::setCircleConfirm(circle);
    gfx_.setSwapConfirm(circle);
    held_ = plat::readButtons(); // don't treat the held button as a new press
}

void App::applyLanguage()
{
    if (settings_.language == 0) setLanguage(LANG_ENGLISH);
    else if (settings_.language == 1) setLanguage(LANG_GERMAN);
    else setLanguage(plat::systemLanguageIsGerman() ? LANG_GERMAN : LANG_ENGLISH);
}

std::string App::accessText() const
{
    const std::string prefix = "Full access via GoldHEN SDK";
    if (util::startsWith(accessStatus_, prefix)) return T(prefix.c_str()) + accessStatus_.substr(prefix.size());
    return T(accessStatus_.c_str());
}

void App::loadBookmarks()
{
    bookmarks_.clear();
    std::ifstream f(util::joinPath(plat::configDir(), "bookmarks.txt"));
    if (!f) {
        bookmarks_.push_back({"Local PC (python -m http.server)", "http://192.168.1.100:8000/"});
        bookmarks_.push_back({"DuckDuckGo Lite search", "https://lite.duckduckgo.com/lite/"});
        return;
    }
    std::string line;
    while (std::getline(f, line)) {
        size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        bookmarks_.push_back({line.substr(0, tab), line.substr(tab + 1)});
    }
}

void App::saveBookmarks()
{
    util::mkdirs(plat::configDir());
    std::ofstream f(util::joinPath(plat::configDir(), "bookmarks.txt"));
    for (auto& b : bookmarks_) f << b.title << "\t" << b.url << "\n";
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------
int App::run()
{
    startup::begin();
    startup::step("platform init");
    if (!plat::init()) {
        startup::fail(std::string("platform init failed: ") + SDL_GetError());
        return 1;
    }
    startup::step("video init");
    SDL_Surface* surface = plat::videoInit(W, H);
    if (!surface) {
        startup::fail(std::string("video init failed: ") + SDL_GetError());
        return 2;
    }
    startup::step("present test frame");
    {
        SDL_FillRect(surface, nullptr, SDL_MapRGB(surface->format, 12, 18, 38));
        plat::videoPresent();
    }
    startup::step("graphics and fonts");
    if (!gfx_.init(surface, util::joinPath(plat::assetDir(), "fonts"))) {
        startup::fail("could not load fonts from " + plat::assetDir() + "/fonts (" + SDL_GetError() + ")");
        return 3;
    }

    startup::step("jailbreak");
    fullAccess_ = plat::jailbreak(accessStatus_);
    startup::step(accessStatus_.c_str());
    startup::step("settings");
    loadSettings();
    applyLanguage();
    applyConfirmButton();
    loadBookmarks();
    startup::step("pkg folder");
    util::mkdirs(settings_.pkgDir);
    startup::step("download thread");
    downloads_.start();
    startup::step("start page");
    openHome();
    startup::step("file list");
    openDir(fullAccess_ ? "/" : settings_.pkgDir);
    startup::step("first frame");
    gfx_.trace = [](const std::string& s) { startup::step(s); };
    frame(true);
    gfx_.trace = nullptr;
    startup::done();
    removeOldUpdateFiles();
    checkForUpdates(false);

    while (!quit_ && !plat::quitRequested()) frame(true);

    downloads_.stop();
    loadToken_++;
    gfx_.shutdown();
    plat::shutdown();
    return 0;
}

void App::frame(bool withInput)
{
    uint64_t start = plat::ticksMs();
    now_ = start;

    if (startup::active()) startup::step("read controller");
    uint32_t b = plat::readButtons();
    uint32_t pressed = b & ~held_;
    if (pressed & REPEATABLE) repeatAt_ = now_ + 380;
    else if ((b & REPEATABLE) && now_ >= repeatAt_ && repeatAt_ != 0) {
        pressed |= b & REPEATABLE;
        repeatAt_ = now_ + 65;
    }
    held_ = b;
    if (pressed) dirty_ = true;

    if (startup::active()) startup::step("page loader");
    pollPageLoad();
    drainWebDownloads();
    pollUpdate();
    if (startup::active()) startup::step("download events");
    for (auto& ev : downloads_.takeFinishedEvents()) {
        dirty_ = true;
        if (ev.id == updDlId_) {
            updDlId_ = -1;
            if (ev.state == DlState::Done) installUpdate(ev.path);
            else if (ev.state == DlState::Failed) {
                updStatus_ = T("Update download failed");
                toast(T("Update download failed") + (ev.error.empty() ? "" : ": " + ev.error), theme::red, ICON_WARN);
            }
            continue;
        }
        if (ev.state == DlState::Done) {
            toast(TF("Download complete: {1}", ev.name), theme::green, ICON_CHECK);
            if (settings_.notifications) plat::notify(TF("Download complete: {1}", ev.name));
            if (tab_ == TAB_FILES) refreshDir();
        } else if (ev.state == DlState::Failed) {
            toast(TF("Download failed: {1}", ev.name), theme::red, ICON_WARN);
            if (settings_.notifications) plat::notify(TF("Download failed: {1}", ev.name));
        }
    }

    if (withInput && pressed) handleInput(pressed);

    // animations
    float tabTarget = (float)tab_;
    if (fabsf(tabAnim_ - tabTarget) > 0.001f) { tabAnim_ += (tabTarget - tabAnim_) * 0.3f; dirty_ = true; }
    else tabAnim_ = tabTarget;
    if (fabsf(scroll_ - scrollTarget_) > 0.5f) { scroll_ += (scrollTarget_ - scroll_) * 0.3f; dirty_ = true; }
    else scroll_ = scrollTarget_;

    if (startup::active()) startup::step("download status");
    DownloadStats st = downloads_.stats();
    bool animating = loading_ || st.active > 0 || !toasts_.empty() || !busyText_.empty();
    uint64_t interval = animating ? 33 : 500;
    if (dirty_ || now_ - lastRender_ >= interval) {
        render();
        if (startup::active()) startup::step("present frame");
        plat::videoPresent();
        lastRender_ = now_;
        dirty_ = false;
        if (crumbIdlePending_ && !loading_ && st.active == 0) {
            crumbIdlePending_ = false;
            startup::idle();
        }
    }

    uint64_t elapsed = plat::ticksMs() - start;
    if (elapsed < 16) plat::sleepMs((uint32_t)(16 - elapsed));
}

void App::handleInput(uint32_t p)
{
    if (modal_.open) {
        int n = (int)modal_.options.size();
        uint32_t prev = modal_.menu ? BTN_UP : BTN_LEFT;
        uint32_t next = modal_.menu ? BTN_DOWN : BTN_RIGHT;
        if ((p & prev) && n) modal_.sel = (modal_.sel + n - 1) % n;
        if ((p & next) && n) modal_.sel = (modal_.sel + 1) % n;
        if (p & (BTN_CROSS | BTN_CIRCLE)) {
            int result = (p & BTN_CROSS) ? modal_.sel : -1;
            auto cb = modal_.cb;
            modal_ = Modal();
            if (cb) cb(result);
        }
        return;
    }
    if (p & BTN_L1) { tab_ = (Tab)((tab_ + TAB_COUNT - 1) % TAB_COUNT); if (tab_ == TAB_FILES) refreshDir(); return; }
    if (p & BTN_R1) { tab_ = (Tab)((tab_ + 1) % TAB_COUNT); if (tab_ == TAB_FILES) refreshDir(); return; }
    switch (tab_) {
    case TAB_BROWSER: browserInput(p); break;
    case TAB_DOWNLOADS: downloadsInput(p); break;
    case TAB_FILES: filesInput(p); break;
    case TAB_SETTINGS: settingsInput(p); break;
    default: break;
    }
}

// ---------------------------------------------------------------------------
// Modals, toasts, keyboard
// ---------------------------------------------------------------------------
void App::confirm(const std::string& title, const std::string& message, const std::vector<std::string>& buttons,
                  std::function<void(int)> cb, bool danger, Icon icon, int defaultSel)
{
    modal_ = Modal();
    modal_.open = true;
    modal_.title = title;
    modal_.message = message;
    modal_.options = buttons;
    modal_.cb = cb;
    modal_.danger = danger;
    modal_.icon = icon;
    modal_.sel = defaultSel;
    dirty_ = true;
}

void App::menu(const std::string& title, const std::vector<std::string>& options, std::function<void(int)> cb)
{
    modal_ = Modal();
    modal_.open = true;
    modal_.menu = true;
    modal_.title = title;
    modal_.options = options;
    modal_.cb = cb;
    dirty_ = true;
}

void App::toast(const std::string& text, Color color, Icon icon)
{
    toasts_.push_back({text, color, icon, plat::ticksMs()});
    if (toasts_.size() > 4) toasts_.erase(toasts_.begin());
    dirty_ = true;
}

// ---------------------------------------------------------------------------
// Updates
// ---------------------------------------------------------------------------
void App::removeOldUpdateFiles()
{
    // Update packages are saved in the PKG folder; once that version (or a
    // newer one) runs, the file is no longer needed.
    std::vector<FsEntry> list;
    std::string err;
    if (!fs::listDir(settings_.pkgDir, false, list, err)) return;
    for (auto& e : list) {
        if (e.isDir) continue;
        std::string v = updater::versionFromFileName(e.name);
        if (!v.empty() && updater::compareVersions(v, APP_VERSION) <= 0)
            ::remove(util::joinPath(settings_.pkgDir, e.name).c_str());
    }
}

void App::checkForUpdates(bool manual)
{
    if (updChecking_ || updDlId_ >= 0) return;
    updChecking_ = true;
    updManual_ = manual;
    updStatus_ = T("Checking...");
    if (manual) toast(T("Checking for updates..."), theme::accent, ICON_DOWNLOAD);
    BigThread::detached([this] {
        UpdateInfo u = updater::check(APP_VERSION);
        std::lock_guard<std::mutex> lk(updMtx_);
        upd_ = u;
        updReady_ = true;
    });
}

void App::pollUpdate()
{
    UpdateInfo u;
    {
        std::lock_guard<std::mutex> lk(updMtx_);
        if (!updReady_) return;
        if (modal_.open) return; // ask once the current dialog is closed
        updReady_ = false;
        u = upd_;
    }
    updChecking_ = false;
    dirty_ = true;
    if (!u.ok) {
        updStatus_ = T("Check failed");
        if (updManual_) toast(T("Could not check for updates") + (u.error.empty() ? "" : ": " + u.error), theme::red, ICON_WARN);
        return;
    }
    if (!u.available) {
        updStatus_ = T("Up to date");
        if (updManual_) toast(TF("OpenWorld {1} is the latest version", APP_VERSION), theme::green, ICON_CHECK);
        return;
    }
    updStatus_ = TF("Version {1} available", u.version);
    if (updManual_ || !updPrompted_) askToUpdate(u);
}

void App::askToUpdate(const UpdateInfo& u)
{
    updPrompted_ = true;
    std::string msg = TF("Version {1} is available (installed: {2}).", u.version, APP_VERSION);
    if (u.size > 0) msg += "  (" + util::formatBytes((double)u.size) + ")";
    msg += std::string("\n") + T("OpenWorld downloads and installs it, then closes. Start it again afterwards.");
    confirm(T("Update available"), msg, {T("Update now"), T("Later")},
            [this, u](int r) { if (r == 0) startUpdate(u); }, false, ICON_DOWNLOAD);
}

void App::startUpdate(const UpdateInfo& u)
{
    util::mkdirs(settings_.pkgDir);
    std::string name = u.fileName.empty() ? "OpenWorld-Browser-v" + u.version + ".pkg" : u.fileName;
    ::remove(util::joinPath(settings_.pkgDir, name).c_str()); // left over from an earlier attempt
    updDlId_ = downloads_.add(u.url, settings_.pkgDir, name);
    updStatus_ = T("Downloading update...");
    toast(TF("Downloading update {1}", u.version), theme::accent, ICON_DOWNLOAD);
}

void App::installUpdate(const std::string& path)
{
    std::string err;
    updStatus_ = T("Installing...");
    if (plat::installPackage(path, APP_CONTENT_ID, APP_NAME, err)) {
        plat::notify(T("OpenWorld update is installing. Start OpenWorld again when it is done."));
        confirm(T("Update is installing"),
                T("The new version is being installed by the system (see the PS4 notifications). OpenWorld closes now; start it again when the installation is finished."),
                {T("Close OpenWorld")}, [this](int) { quit_ = true; }, false, ICON_CHECK);
        return;
    }
    updStatus_ = T("Install it manually");
    confirm(T("Automatic installation not possible"),
            err + "\n" + TF("The update was saved to {1}. Install it with the package installer (GoldHEN: Debug Settings \xE2\x86\x92 Game \xE2\x86\x92 Package Installer).", path),
            {T("OK")}, [](int) {}, false, ICON_WARN);
}

void App::drainWebDownloads()
{
    std::vector<WebDownload> list;
    {
        std::lock_guard<std::mutex> lk(webDlMtx_);
        list.swap(webDls_);
    }
    for (auto& d : list) {
        startDownload(d.url, d.name);
        if (inWebView_) {
            std::string name = util::sanitizeFileName(d.name.empty() ? util::fileNameFromUrl(d.url) : d.name);
            plat::notify(TF("Download started: {1}", name));
        }
    }
}

void App::showWebsite(const std::string& url, bool direct)
{
    // Pages go through the local proxy so that clicks on files become
    // downloads in the app (the system browser itself cannot save files).
    std::string open = url;
    proxy_.setAdBlock(settings_.adBlock);
    if (!direct && proxy_.start([this](const std::string& u, const std::string& name, int64_t) {
            std::string n = name.empty() ? util::fileNameFromUrl(u) : name;
            {
                std::lock_guard<std::mutex> lk(webDlMtx_);
                webDls_.push_back({u, name});
            }
            return targetDirFor(util::sanitizeFileName(n));
        })) {
        proxy_.resetLastPage();
        open = proxy_.viewUrl(url);
    }
    std::string err;
    inWebView_ = true;
    bool ok = plat::showWebPage(open, [this]() {
        drainWebDownloads();
        render();
        plat::videoPresent();
        plat::sleepMs(16);
    }, err);
    inWebView_ = false;
    drainWebDownloads();
    held_ = plat::readButtons(); // swallow the button used to close the dialog
    dirty_ = true;
    if (!ok) {
        toast(T("Could not open the web view") + (err.empty() ? "" : " (" + err + ")"), theme::red, ICON_WARN);
        return;
    }
    // Follow the user: show the page they ended up on in the link view.
    std::string last = direct ? "" : proxy_.lastPage();
    if (!last.empty() && last != page_.url) navigate(last);
}

bool App::askText(const std::string& title, const std::string& initial, std::string& out, bool url)
{
    bool r = plat::textInput(title, initial, out, url, [this]() {
        render();
        if (startup::active()) startup::step("present frame");
        plat::videoPresent();
        plat::sleepMs(16);
    });
    held_ = plat::readButtons(); // swallow the button used to confirm the keyboard
    dirty_ = true;
    return r;
}

// ---------------------------------------------------------------------------
// Browser
// ---------------------------------------------------------------------------
std::string App::targetDirFor(const std::string& name)
{
    return util::endsWithNoCase(name, ".pkg") ? settings_.pkgDir : settings_.otherDir;
}

void App::openHome()
{
    Page p;
    p.url = "about:home";
    p.title = T("Start");
    PageBlock h;
    h.kind = PageBlock::Heading;
    h.level = 2;
    h.text = T("Bookmarks");
    p.blocks.push_back(h);
    for (auto& b : bookmarks_) {
        PageBlock l;
        l.kind = PageBlock::Link;
        l.text = b.title;
        l.href = b.url;
        l.isPkg = util::looksLikePkg(b.url);
        p.blocks.push_back(l);
    }
    if (bookmarks_.empty()) {
        PageBlock t;
        t.text = T("No bookmarks yet. Open a page and press OPTIONS to add one.");
        p.blocks.push_back(t);
    }
    PageBlock h2;
    h2.kind = PageBlock::Heading;
    h2.level = 2;
    h2.text = T("How it works");
    p.blocks.push_back(h2);
    const char* tips[] = {
        T("Press TRIANGLE to type an address or a search term."),
        "Links to .pkg files are downloaded straight into your PKG folder ({1}).",
        T("Any other link opens as a page. Press SQUARE on a link to download it instead."),
        "Tip: share a folder from your PC with \"python -m http.server 8000\" and open http://<PC-IP>:8000 here.",
        "Downloads keep running while you browse or manage files. Progress is shown in the top right.",
    };
    for (int i = 0; i < 5; i++) {
        PageBlock t;
        t.kind = PageBlock::ListItem;
        t.text = TF(tips[i], settings_.pkgDir);
        p.blocks.push_back(t);
    }
    isHome_ = true;
    setPage(p);
}

void App::setPage(const Page& page)
{
    page_ = page;
    isHome_ = page.url == "about:home";
    sel_ = -1;
    for (int i = 0; i < (int)page_.blocks.size(); i++)
        if (page_.blocks[i].kind == PageBlock::Link) { sel_ = i; break; }
    if (sel_ < 0) sel_ = std::max(0, nextSelectable(-1, 1));
    scroll_ = scrollTarget_ = 0;
    layoutPage();
    dirty_ = true;
}

static const int PAGE_X = MARGIN, PAGE_W = 1300;
static const int PAGE_Y = CONTENT_Y + 96, PAGE_H = FOOTER_Y - 20 - (CONTENT_Y + 96);
static const int PAGE_HEADER = 120;
static const int PAGE_PAD = 36;

static int headingSize(int level) { return std::max(26, 40 - level * 4); }

void App::layoutPage()
{
    rows_.clear();
    int y = 0;
    int textW = PAGE_W - PAGE_PAD * 2;
    for (int i = 0; i < (int)page_.blocks.size(); i++) {
        const PageBlock& b = page_.blocks[i];
        int h = 0;
        switch (b.kind) {
        case PageBlock::Heading: {
            int sz = headingSize(b.level);
            auto lines = gfx_.wrap(b.text, sz, FONT_BOLD, textW, 3);
            if (y > 0) y += 18;
            h = (int)lines.size() * (sz + 14) + 10;
            break;
        }
        case PageBlock::Text: {
            auto lines = gfx_.wrap(b.text, 23, FONT_REGULAR, textW - 20, 12);
            h = (int)lines.size() * 34 + 12;
            break;
        }
        case PageBlock::ListItem: {
            auto lines = gfx_.wrap(b.text, 23, FONT_REGULAR, textW - 50, 8);
            h = (int)lines.size() * 34 + 10;
            break;
        }
        case PageBlock::Link: h = 64; break;
        case PageBlock::Rule: h = 24; break;
        }
        rows_.push_back({i, y, h});
        y += h + (b.kind == PageBlock::Link ? 8 : 4);
    }
    contentH_ = y;
}

int App::nextSelectable(int from, int dir)
{
    int n = (int)page_.blocks.size();
    for (int i = from + dir; i >= 0 && i < n; i += dir)
        if (page_.blocks[i].kind != PageBlock::Rule) return i;
    return -1;
}

void App::navigate(const std::string& urlIn, bool pushHistory)
{
    std::string url = urlIn;
    if (util::looksLikePkg(url)) {
        requestDownload(url, "", -1);
        return;
    }
    int token = ++loadToken_;
    loading_ = true;
    crumbIdlePending_ = true;
    startup::crumb("open " + url);
    loadUrl_ = url;
    loadPush_ = pushHistory;
    dirty_ = true;

    BigThread::detached([this, url, token]() {
        std::string body, ctype, err, fileName;
        bool isFile = false;
        int64_t size = -1;
        int status = 0;
        bool ok = plat::httpGet(
            url, 0,
            [&](const HttpInfo& info) {
                status = info.status;
                ctype = util::toLower(info.contentType);
                if (info.status >= 400) {
                    err = TF("The server answered with HTTP {1}", std::to_string(info.status));
                    return false;
                }
                bool text = ctype.empty() || ctype.find("text/") != std::string::npos ||
                            ctype.find("html") != std::string::npos || ctype.find("xml") != std::string::npos ||
                            ctype.find("json") != std::string::npos;
                if (!text) {
                    isFile = true;
                    fileName = info.fileName;
                    size = info.length;
                    return false;
                }
                return true;
            },
            [&](const void* d, size_t n) {
                if (loadToken_ != token) return false;
                body.append((const char*)d, n);
                return body.size() < 6 * 1024 * 1024;
            },
            err);
        if (loadToken_ != token) return;
        startup::crumb("parse page " + url);
        Page page;
        if (!isFile && (ok || !body.empty())) {
            bool html = ctype.find("html") != std::string::npos ||
                        (ctype.empty() && body.find('<') != std::string::npos) ||
                        body.compare(0, 15, "<!DOCTYPE html>") == 0;
            page = html ? parseHtml(body, url) : plainTextPage(body, url);
        }
        std::lock_guard<std::mutex> lk(loadMtx_);
        if (loadToken_ != token) return;
        loadReady_ = true;
        loadIsFile_ = isFile;
        loadFileName_ = fileName.empty() ? util::fileNameFromUrl(url) : fileName;
        loadFileSize_ = size;
        loadError_ = (isFile || ok || !body.empty()) ? "" : (err.empty() ? T("Could not load the page") : err);
        loadPage_ = page;
        startup::crumb("show page " + url);
        (void)status;
    });
}

void App::pollPageLoad()
{
    std::lock_guard<std::mutex> lk(loadMtx_);
    if (!loadReady_) return;
    loadReady_ = false;
    loading_ = false;
    dirty_ = true;
    if (loadIsFile_) {
        requestDownload(loadUrl_, loadFileName_, loadFileSize_);
        return;
    }
    if (!loadError_.empty()) {
        toast(loadError_, theme::red, ICON_WARN);
        return;
    }
    if (loadPush_) history_.push_back({page_, sel_, scrollTarget_});
    if (history_.size() > 50) history_.erase(history_.begin());
    setPage(loadPage_);
    startup::crumb("draw page " + page_.url);
    crumbIdlePending_ = true;
}

void App::requestDownload(const std::string& url, const std::string& nameIn, int64_t size)
{
    std::string name = util::sanitizeFileName(nameIn.empty() ? util::fileNameFromUrl(url) : nameIn);
    if (!settings_.confirmDownloads) {
        startDownload(url, nameIn);
        return;
    }
    std::string msg = name;
    if (size > 0) msg += "  (" + util::formatBytes((double)size) + ")";
    msg += "\n" + TF("Save to: {1}", targetDirFor(name));
    confirm(T("Download this file?"), msg, {T("Download"), T("Cancel")},
            [this, url, nameIn](int r) { if (r == 0) startDownload(url, nameIn); }, false, ICON_DOWNLOAD);
}

void App::startDownload(const std::string& url, const std::string& nameIn)
{
    std::string name = nameIn.empty() ? util::fileNameFromUrl(url) : nameIn;
    std::string dir = targetDirFor(name);
    if (!util::mkdirs(dir)) {
        toast(TF("Cannot create folder {1}", dir), theme::red, ICON_WARN);
        return;
    }
    crumbIdlePending_ = true;
    downloads_.add(url, dir, nameIn);
    toast(TF("Added to downloads: {1}", util::sanitizeFileName(name)), theme::accent, ICON_DOWNLOAD);
}

void App::openSelected()
{
    if (sel_ < 0 || sel_ >= (int)page_.blocks.size()) return;
    const PageBlock& b = page_.blocks[sel_];
    if (b.kind != PageBlock::Link) return;
    if (b.isPkg) requestDownload(b.href, "", -1);
    else navigate(b.href);
}

void App::editAddress()
{
    std::string initial = isHome_ ? "" : page_.url;
    std::string input;
    if (!askText(T("Enter an address or search term"), initial, input, true)) return;
    input = util::trim(input);
    if (input.empty()) return;
    std::string url;
    bool hasScheme = input.find("://") != std::string::npos;
    if (!hasScheme && (input.find(' ') != std::string::npos || input.find('.') == std::string::npos) &&
        input.find(':') == std::string::npos && input != "localhost") {
        std::string q;
        for (char c : input) q += c == ' ' ? '+' : c;
        url = "https://lite.duckduckgo.com/lite/?q=" + util::urlEncodePath(q);
    } else {
        url = util::normalizeUserUrl(input);
    }
    if (url.empty()) {
        toast(T("That address does not look valid"), theme::red, ICON_WARN);
        return;
    }
    navigate(url);
}

void App::browserMenu()
{
    std::vector<std::string> opts;
    std::vector<int> ids;
    if (!isHome_) { opts.push_back(T("Show website in the system browser")); ids.push_back(5); }
    if (!isHome_) { opts.push_back(T("Show website directly (no downloads)")); ids.push_back(6); }
    if (!isHome_) { opts.push_back(T("Reload page")); ids.push_back(0); }
    if (!isHome_) { opts.push_back(T("Add bookmark")); ids.push_back(1); }
    if (page_.pkgCount > 0) { opts.push_back(TF("Download all {1} PKG files on this page", std::to_string(page_.pkgCount))); ids.push_back(2); }
    opts.push_back(T("Go to start page")); ids.push_back(3);
    if (isHome_ && sel_ >= 0 && sel_ < (int)page_.blocks.size() && page_.blocks[sel_].kind == PageBlock::Link) {
        opts.push_back(T("Remove selected bookmark")); ids.push_back(4);
    }
    menu(T("Page options"), opts, [this, ids](int r) {
        if (r < 0) return;
        switch (ids[r]) {
        case 0: navigate(page_.url, false); break;
        case 5: showWebsite(page_.url); break;
        case 6: showWebsite(page_.url, true); break;
        case 1:
            bookmarks_.push_back({page_.title.empty() ? page_.url : page_.title, page_.url});
            saveBookmarks();
            toast(T("Bookmark added"), theme::green, ICON_STAR);
            break;
        case 2: {
            int n = page_.pkgCount;
            confirm(T("Download all PKG files?"), TF("{1} files will be added to the queue.", std::to_string(n)) + "\n" + TF("Save to: {1}", settings_.pkgDir),
                    {T("Download all"), T("Cancel")}, [this](int c) {
                        if (c != 0) return;
                        for (auto& b : page_.blocks)
                            if (b.kind == PageBlock::Link && b.isPkg) downloads_.add(b.href, settings_.pkgDir);
                        toast(TF("Added {1} files to downloads", std::to_string(page_.pkgCount)), theme::accent, ICON_DOWNLOAD);
                    }, false, ICON_DOWNLOAD);
            break;
        }
        case 3: history_.push_back({page_, sel_, scrollTarget_}); openHome(); break;
        case 4: {
            std::string href = page_.blocks[sel_].href;
            for (auto it = bookmarks_.begin(); it != bookmarks_.end(); ++it)
                if (it->url == href) { bookmarks_.erase(it); break; }
            saveBookmarks();
            openHome();
            toast(T("Bookmark removed"), theme::orange, ICON_TRASH);
            break;
        }
        }
    });
}

void App::browserInput(uint32_t p)
{
    // Up/Down jumps straight to the next link when it is close by, otherwise
    // it walks through the text blocks so long pages can still be read.
    if (p & (BTN_UP | BTN_DOWN)) {
        int dir = (p & BTN_DOWN) ? 1 : -1;
        int viewH = PAGE_H - PAGE_HEADER - 20;
        int link = -1;
        for (int i = sel_ + dir; i >= 0 && i < (int)page_.blocks.size(); i += dir)
            if (page_.blocks[i].kind == PageBlock::Link) { link = i; break; }
        int n = nextSelectable(sel_, dir);
        if (link >= 0 && sel_ >= 0 && sel_ < (int)rows_.size() && link < (int)rows_.size() &&
            std::abs(rows_[link].y - rows_[sel_].y) <= viewH / 2)
            sel_ = link;
        else if (n >= 0)
            sel_ = n;
        else if (dir < 0)
            scrollTarget_ = 0;
    }
    if (p & (BTN_L2 | BTN_R2)) {
        int dir = (p & BTN_R2) ? 1 : -1;
        for (int k = 0; k < 8; k++) { int n = nextSelectable(sel_, dir); if (n < 0) break; sel_ = n; }
    }
    if (p & BTN_CROSS) openSelected();
    if (p & BTN_TRIANGLE) editAddress();
    if (p & BTN_SQUARE) {
        if (sel_ >= 0 && sel_ < (int)page_.blocks.size() && page_.blocks[sel_].kind == PageBlock::Link)
            requestDownload(page_.blocks[sel_].href, "", -1);
    }
    if (p & BTN_OPTIONS) browserMenu();
    if ((p & BTN_TOUCH) && !isHome_ && !loading_) showWebsite(page_.url);
    if (p & BTN_CIRCLE) {
        if (loading_) { loadToken_++; loading_ = false; toast(T("Loading cancelled"), theme::orange, ICON_WARN); }
        else if (!history_.empty()) {
            HistoryEntry h = history_.back();
            history_.pop_back();
            page_ = h.page;
            isHome_ = page_.url == "about:home";
            layoutPage();
            sel_ = h.sel;
            scroll_ = scrollTarget_ = h.scroll;
        }
    }
    // keep the selection visible
    int viewH = PAGE_H - PAGE_HEADER - 20;
    for (auto& r : rows_) {
        if (r.block != sel_) continue;
        if (r.y < scrollTarget_ + 20) scrollTarget_ = (float)std::max(0, r.y - 60);
        if (r.y + r.h > scrollTarget_ + viewH - 20) scrollTarget_ = (float)(r.y + r.h - viewH + 60);
        break;
    }
    float maxScroll = (float)std::max(0, contentH_ - viewH + 40);
    scrollTarget_ = std::min(std::max(0.f, scrollTarget_), maxScroll);
}

// ---------------------------------------------------------------------------
// Downloads tab
// ---------------------------------------------------------------------------
void App::downloadsInput(uint32_t p)
{
    auto items = downloads_.snapshot();
    int n = (int)items.size();
    if (n == 0) return;
    if (p & BTN_UP) dlSel_ = std::max(0, dlSel_ - 1);
    if (p & BTN_DOWN) dlSel_ = std::min(n - 1, dlSel_ + 1);
    if (p & BTN_L2) dlSel_ = std::max(0, dlSel_ - 6);
    if (p & BTN_R2) dlSel_ = std::min(n - 1, dlSel_ + 6);
    dlSel_ = std::min(std::max(0, dlSel_), n - 1);
    const DownloadItem it = items[dlSel_];

    if (p & BTN_CROSS) {
        if (it.state == DlState::Active || it.state == DlState::Connecting || it.state == DlState::Queued)
            downloads_.pause(it.id);
        else if (it.state == DlState::Paused || it.state == DlState::Failed)
            downloads_.resume(it.id);
    }
    if (p & BTN_SQUARE) {
        if (it.state == DlState::Done) {
            confirm(T("Delete downloaded file?"), it.path + "\n" + T("The file will be removed from the storage."), {T("Delete"), T("Cancel")},
                    [this, it](int r) {
                        if (r != 0) return;
                        ::remove(it.path.c_str());
                        downloads_.remove(it.id);
                        toast(T("File deleted"), theme::orange, ICON_TRASH);
                    }, true, ICON_TRASH, 1);
        } else if (it.state != DlState::Canceled) {
            confirm(T("Cancel download?"), it.name + "\n" + T("The partially downloaded data will be deleted."), {T("Cancel download"), T("Keep")},
                    [this, it](int r) { if (r == 0) downloads_.cancel(it.id); }, true, ICON_WARN, 1);
        }
    }
    if (p & BTN_TRIANGLE) {
        if (it.state != DlState::Active && it.state != DlState::Connecting) downloads_.remove(it.id);
        else toast(T("Pause the download before removing it"), theme::orange, ICON_WARN);
    }
    if (p & BTN_OPTIONS) {
        menu(T("Downloads"), {T("Clear finished downloads"), T("Open PKG folder in Files")}, [this](int r) {
            if (r == 0) downloads_.clearFinished();
            if (r == 1) { openDir(settings_.pkgDir); tab_ = TAB_FILES; }
        });
    }
}

// ---------------------------------------------------------------------------
// Files tab
// ---------------------------------------------------------------------------
void App::openDir(const std::string& path, const std::string& selectName)
{
    std::vector<FsEntry> list;
    std::string err;
    if (!fs::listDir(path, settings_.showHidden, list, err)) {
        if (cwd_ == path || entries_.empty()) {
            // stay in (or show) this folder with an explanation
            cwd_ = path;
            entries_.clear();
            dirError_ = err;
        } else {
            toast(TF("Cannot open {1}: {2}", path, err), theme::red, ICON_WARN);
        }
        return;
    }
    cwd_ = path;
    entries_ = list;
    dirError_.clear();
    fileSel_ = 0;
    fileScroll_ = 0;
    if (!selectName.empty())
        for (int i = 0; i < (int)entries_.size(); i++)
            if (entries_[i].name == selectName) { fileSel_ = i; break; }
    dirty_ = true;
}

void App::refreshDir()
{
    std::string keep = fileSel_ < (int)entries_.size() ? entries_[fileSel_].name : "";
    int keepIdx = fileSel_;
    openDir(cwd_, keep);
    if (keep.empty() || fileSel_ == 0) fileSel_ = std::min(keepIdx, std::max(0, (int)entries_.size() - 1));
}

void App::deleteSelected()
{
    if (fileSel_ >= (int)entries_.size()) return;
    FsEntry e = entries_[fileSel_];
    std::string path = util::joinPath(cwd_, e.name);
    bool prot = fs::isProtected(path);
    std::string msg = path + "\n" + (e.isDir ? T("This folder and everything inside it will be deleted.") : T("This file will be deleted.")) +
                      " " + T("This cannot be undone.");
    if (prot) msg += std::string("\n") + T("WARNING: this is a system location. Deleting it can break your console.");
    confirm(prot ? T("Delete system item?") : T("Delete permanently?"), msg, {prot ? T("Delete anyway") : T("Delete"), T("Cancel")},
            [this, path, e](int r) {
                if (r != 0) return;
                int count = 0;
                std::string err;
                busyText_ = TF("Deleting {1}\xE2\x80\xA6", e.name);
                bool ok = fs::removeAll(path, err, [this, &count](const std::string&) {
                    if (++count % 40 == 0) {
                        busyText_ = TF("Deleting\xE2\x80\xA6 {1} items removed", std::to_string(count));
                        render();
                        plat::videoPresent();
                    }
                });
                busyText_.clear();
                if (ok) toast(TF("Deleted {1}", e.name), theme::orange, ICON_TRASH);
                else toast(TF("Delete failed: {1}", err), theme::red, ICON_WARN);
                refreshDir();
            }, true, ICON_TRASH, 1);
}

void App::filesMenu()
{
    std::vector<std::string> opts = {T("New folder"), T("Rename"), T("Delete"), T("Go to path\xE2\x80\xA6"), T("Refresh"),
                                     settings_.showHidden ? T("Hide hidden files") : T("Show hidden files"),
                                     T("Jump to /"), T("Jump to /data"), T("Jump to PKG folder"), T("Jump to /user"),
                                     T("Jump to USB (/mnt/usb0)"), T("Jump to /mnt")};
    menu(T("File actions"), opts, [this](int r) {
        std::string s;
        switch (r) {
        case 0:
            if (askText(T("New folder name"), T("New folder"), s, false) && !util::trim(s).empty()) {
                std::string err;
                std::string name = util::sanitizeFileName(s);
                if (fs::makeDir(util::joinPath(cwd_, name), err)) { openDir(cwd_, name); toast(T("Folder created"), theme::green); }
                else toast(TF("Could not create folder: {1}", err), theme::red, ICON_WARN);
            }
            break;
        case 1:
            if (fileSel_ < (int)entries_.size()) {
                std::string old = entries_[fileSel_].name;
                if (askText(T("Rename"), old, s, false) && !util::trim(s).empty() && s != old) {
                    std::string err;
                    std::string name = util::sanitizeFileName(s);
                    if (fs::renamePath(util::joinPath(cwd_, old), util::joinPath(cwd_, name), err)) {
                        openDir(cwd_, name);
                        toast(T("Renamed"), theme::green);
                    } else toast(TF("Rename failed: {1}", err), theme::red, ICON_WARN);
                }
            }
            break;
        case 2: deleteSelected(); break;
        case 3:
            if (askText(T("Go to path"), cwd_, s, false) && !util::trim(s).empty()) openDir(util::trim(s));
            break;
        case 4: refreshDir(); break;
        case 5: settings_.showHidden = !settings_.showHidden; saveSettings(); refreshDir(); break;
        case 6: openDir("/"); break;
        case 7: openDir("/data"); break;
        case 8: util::mkdirs(settings_.pkgDir); openDir(settings_.pkgDir); break;
        case 9: openDir("/user"); break;
        case 10: openDir("/mnt/usb0"); break;
        case 11: openDir("/mnt"); break;
        default: break;
        }
    });
}

void App::filesInput(uint32_t p)
{
    int n = (int)entries_.size();
    if (p & BTN_UP) fileSel_ = std::max(0, fileSel_ - 1);
    if (p & BTN_DOWN) fileSel_ = std::min(std::max(0, n - 1), fileSel_ + 1);
    if (p & BTN_L2) fileSel_ = std::max(0, fileSel_ - 10);
    if (p & BTN_R2) fileSel_ = std::min(std::max(0, n - 1), fileSel_ + 10);
    if (p & BTN_CROSS) {
        if (fileSel_ < n && entries_[fileSel_].isDir) openDir(util::joinPath(cwd_, entries_[fileSel_].name));
        else if (fileSel_ < n) toast(entries_[fileSel_].name + " \xE2\x80\x94 " + util::formatBytes((double)entries_[fileSel_].size), theme::accent, ICON_FILE);
    }
    if (p & BTN_CIRCLE) {
        if (cwd_ != "/") {
            std::string child = cwd_;
            while (child.size() > 1 && child.back() == '/') child.pop_back();
            std::string name = child.substr(child.rfind('/') + 1);
            openDir(util::parentPath(cwd_), name);
        }
    }
    if (p & BTN_SQUARE) deleteSelected();
    if (p & BTN_TRIANGLE) filesMenu();
    if (p & BTN_OPTIONS) refreshDir();
}

// ---------------------------------------------------------------------------
// Settings tab
// ---------------------------------------------------------------------------
static const int SETTINGS_COUNT = 11;

void App::settingsInput(uint32_t p)
{
    if (p & BTN_UP) setSel_ = std::max(0, setSel_ - 1);
    if (p & BTN_DOWN) setSel_ = std::min(SETTINGS_COUNT - 1, setSel_ + 1);
    if (!(p & BTN_CROSS)) return;
    std::string s;
    switch (setSel_) {
    case 0:
        if (askText(T("PKG download folder"), settings_.pkgDir, s, false) && !util::trim(s).empty()) {
            settings_.pkgDir = util::trim(s);
            util::mkdirs(settings_.pkgDir);
            saveSettings();
            toast(TF("PKG folder set to {1}", settings_.pkgDir), theme::green);
        }
        break;
    case 1:
        if (askText(T("Folder for other downloads"), settings_.otherDir, s, false) && !util::trim(s).empty()) {
            settings_.otherDir = util::trim(s);
            saveSettings();
            toast(TF("Download folder set to {1}", settings_.otherDir), theme::green);
        }
        break;
    case 2: settings_.confirmDownloads = !settings_.confirmDownloads; saveSettings(); break;
    case 3: settings_.notifications = !settings_.notifications; saveSettings(); break;
    case 4: settings_.showHidden = !settings_.showHidden; saveSettings(); refreshDir(); break;
    case 5: settings_.adBlock = !settings_.adBlock; saveSettings(); proxy_.setAdBlock(settings_.adBlock); break;
    case 6:
        settings_.language = settings_.language == -1 ? 0 : (settings_.language == 0 ? 1 : -1);
        saveSettings();
        applyLanguage();
        if (isHome_) openHome(); else layoutPage();
        toast(TF("Language set to {1}", settings_.language == -1 ? TF("Automatic ({1})", languageName(language()))
                                                                    : std::string(languageName(language()))),
              theme::green);
        break;
    case 7:
        settings_.confirmButton = settings_.confirmButton == -1 ? 0 : (settings_.confirmButton == 0 ? 1 : -1);
        saveSettings();
        applyConfirmButton();
        break;
    case 8: checkForUpdates(true); break;
    case 9:
        confirm(T("Reset settings?"), T("All settings return to their defaults. Bookmarks are kept."), {T("Reset"), T("Cancel")},
                [this](int r) {
                    if (r != 0) return;
                    settings_ = Settings();
                    ::remove(util::joinPath(plat::configDir(), "settings.ini").c_str());
                    loadSettings();
                    applyLanguage();
                    applyConfirmButton();
                    if (isHome_) openHome();
                    toast(T("Settings reset"), theme::orange);
                }, true, ICON_WARN, 1);
        break;
    case 10:
        confirm(T("Exit OpenWorld?"), T("Running downloads will be paused and can be resumed next time."), {T("Exit"), T("Cancel")},
                [this](int r) { if (r == 0) quit_ = true; }, false, ICON_WARN, 1);
        break;
    }
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
void App::render()
{
    const bool trace = startup::active();
    if (trace) startup::step("render background");
    renderBackground();
    if (trace) startup::step("render header");
    renderHeader();
    if (trace) startup::step("render page");
    switch (tab_) {
    case TAB_BROWSER: renderBrowser(); break;
    case TAB_DOWNLOADS: renderDownloads(); break;
    case TAB_FILES: renderFiles(); break;
    case TAB_SETTINGS: renderSettings(); break;
    default: break;
    }
    if (trace) startup::step("render footer");
    renderFooter();
    renderToasts();
    renderModal();
    if (!busyText_.empty()) {
        gfx_.fillRect(0, 0, W, H, Color(0, 0, 0, 150));
        int bw = 700, bh = 150, bx = (W - bw) / 2, by = (H - bh) / 2;
        gfx_.fillRoundRect(bx, by, bw, bh, 24, theme::panel2);
        gfx_.arc(bx + 80, by + bh / 2, 26, 6, (float)(now_ % 1000) * 0.36f, 270, theme::accent);
        gfx_.drawText(busyText_, bx + 140, by + bh / 2 - 18, 26, FONT_SEMIBOLD, theme::text, bw - 170);
    }
}

void App::renderBackground()
{
    gfx_.verticalGradient(0, 0, W, H, theme::bgTop, theme::bgBottom);
    // soft glow in the top-left corner
    for (int i = 0; i < 6; i++) gfx_.fillCircle(120, -40, 520 - i * 70, Color(91, 124, 250, 5));
}

void App::renderPanel(int x, int y, int w, int h)
{
    gfx_.fillRoundRect(x, y, w, h, 24, theme::panel);
    gfx_.strokeRoundRect(x, y, w, h, 24, 2, Color(255, 255, 255, 12));
}

void App::renderScrollbar(int x, int y, int h, float scroll, float content, float view)
{
    if (content <= view) return;
    gfx_.fillRoundRect(x, y, 6, h, 3, Color(255, 255, 255, 14));
    int th = std::max(40, (int)(h * view / content));
    int ty = y + (int)((h - th) * (scroll / std::max(1.f, content - view)));
    gfx_.fillRoundRect(x, std::min(ty, y + h - th), 6, th, 3, Color(255, 255, 255, 70));
}

void App::renderHeader()
{
    // logo
    int lx = MARGIN, ly = 34;
    gfx_.horizontalGradient(lx, ly, 64, 64, 18, theme::accent, theme::accent2);
    gfx_.icon(ICON_DOWNLOAD, lx + 32, ly + 32, 30, theme::text);
    gfx_.drawText(APP_NAME, lx + 84, ly - 2, 34, FONT_BOLD, theme::text);
    gfx_.drawText(T("PKG Browser & File Manager"), lx + 86, ly + 42, 19, FONT_REGULAR, theme::dim);

    // tabs
    int tabW[TAB_COUNT];
    int total = 0;
    for (int i = 0; i < TAB_COUNT; i++) {
        tabW[i] = gfx_.textWidth(T(TAB_NAMES[i]), 23, FONT_SEMIBOLD) + 84;
        total += tabW[i];
    }
    total += 8 * (TAB_COUNT - 1);
    int areaL = 470, areaR = 1380;
    int tx = areaL + (areaR - areaL - total) / 2;
    int ty = 36, th = 60;
    gfx_.fillRoundRect(tx - 8, ty - 8, total + 16, th + 16, 38, Color(255, 255, 255, 10));
    gfx_.hint(GLYPH_L1, "", tx - 72, ty + th / 2, theme::dim);
    gfx_.hint(GLYPH_R1, "", tx + total + 22, ty + th / 2, theme::dim);

    // sliding highlight
    int pos[TAB_COUNT];
    int cx = tx;
    for (int i = 0; i < TAB_COUNT; i++) { pos[i] = cx; cx += tabW[i] + 8; }
    int i0 = std::max(0, std::min(TAB_COUNT - 1, (int)floorf(tabAnim_)));
    int i1 = std::min(TAB_COUNT - 1, i0 + 1);
    float f = tabAnim_ - i0;
    int hx = (int)(pos[i0] + (pos[i1] - pos[i0]) * f);
    int hw = (int)(tabW[i0] + (tabW[i1] - tabW[i0]) * f);
    gfx_.horizontalGradient(hx, ty, hw, th, 30, theme::accent, theme::accent2);

    for (int i = 0; i < TAB_COUNT; i++) {
        bool active = i == (int)tab_;
        Color c = active ? theme::text : theme::dim;
        gfx_.icon(TAB_ICONS[i], pos[i] + 36, ty + th / 2, 24, c);
        gfx_.drawText(T(TAB_NAMES[i]), pos[i] + 60, ty + th / 2 - gfx_.lineHeight(23, FONT_SEMIBOLD) / 2, 23,
                      FONT_SEMIBOLD, c);
        if (i == TAB_DOWNLOADS) {
            DownloadStats st = downloads_.stats();
            int cnt = st.active + st.queued;
            if (cnt > 0) {
                std::string s = std::to_string(cnt);
                int bw = std::max(28, gfx_.textWidth(s, 16, FONT_BOLD) + 14);
                gfx_.fillRoundRect(pos[i] + tabW[i] - bw + 4, ty - 6, bw, 28, 14, theme::green);
                gfx_.drawText(s, pos[i] + tabW[i] - bw / 2 + 4, ty - 6 + 14 - gfx_.lineHeight(16, FONT_BOLD) / 2, 16,
                              FONT_BOLD, rgb(0x062a1f), 0, ALIGN_CENTER);
            }
        }
    }

    renderDownloadWidget(W - MARGIN - 440, 24, 440, 84);
}

void App::renderDownloadWidget(int x, int y, int w, int h)
{
    DownloadStats st = downloads_.stats();
    gfx_.fillRoundRect(x, y, w, h, 20, theme::panel2);
    gfx_.strokeRoundRect(x, y, w, h, 20, 2, st.active ? Color(91, 124, 250, 90) : Color(255, 255, 255, 14));
    int cx = x + 44, cy = y + h / 2;

    if (!st.hasCurrent) {
        gfx_.fillCircle(cx, cy, 28, theme::raised);
        gfx_.icon(ICON_DOWNLOAD, cx, cy, 26, st.done ? theme::green : theme::dim);
        gfx_.drawText(st.queued ? T("Waiting to start") : T("No active downloads"), x + 88, y + 12, 22, FONT_SEMIBOLD,
                      theme::text, w - 100);
        std::string sub;
        if (st.queued) sub = TF("{1} queued", std::to_string(st.queued));
        else if (st.done || st.failed)
            sub = TF("{1} completed", std::to_string(st.done)) + (st.failed ? " \xC2\xB7 " + TF("{1} failed", std::to_string(st.failed)) : "");
        else sub = TF("PKG files go to {1}", settings_.pkgDir);
        gfx_.drawText(sub, x + 88, y + 44, 18, FONT_REGULAR, theme::dim, w - 100);
        return;
    }

    const DownloadItem& d = st.current;
    float frac = d.total > 0 ? (float)d.done / (float)d.total : -1.f;
    gfx_.strokeCircle(cx, cy, 30, 6, Color(255, 255, 255, 25));
    if (frac >= 0) {
        if (frac > 0.002f) gfx_.arc(cx, cy, 27, 6, -90.f, 360.f * frac, theme::green);
        char pct[8];
        snprintf(pct, sizeof(pct), "%d%%", (int)(frac * 100));
        gfx_.drawText(pct, cx, cy - gfx_.lineHeight(17, FONT_BOLD) / 2, 17, FONT_BOLD, theme::text, 0, ALIGN_CENTER);
    } else {
        gfx_.arc(cx, cy, 27, 6, (float)(now_ % 1200) * 0.3f, 90.f, theme::green);
    }

    int tx = x + 88, tw = w - 104;
    std::string badge;
    int extra = st.active - 1 + st.queued;
    if (extra > 0) badge = "+" + std::to_string(extra);
    int bw = badge.empty() ? 0 : gfx_.textWidth(badge, 16, FONT_BOLD) + 18;
    gfx_.drawText(d.name, tx, y + 8, 20, FONT_SEMIBOLD, theme::text, tw - bw - 8);
    if (bw) {
        gfx_.fillRoundRect(x + w - 16 - bw, y + 12, bw, 26, 13, theme::accent);
        gfx_.drawText(badge, x + w - 16 - bw / 2, y + 12 + 13 - gfx_.lineHeight(16, FONT_BOLD) / 2, 16, FONT_BOLD,
                      theme::text, 0, ALIGN_CENTER);
    }
    // progress bar
    int by = y + 42;
    gfx_.fillRoundRect(tx, by, tw, 6, 3, Color(255, 255, 255, 22));
    if (frac > 0) gfx_.horizontalGradient(tx, by, std::max(6, (int)(tw * frac)), 6, 3, theme::accent, theme::green);
    std::string info;
    if (d.state == DlState::Connecting) info = T("Connecting\xE2\x80\xA6");
    else {
        info = util::formatSpeed(st.speed);
        if (d.total > 0) {
            info += "  \xC2\xB7  " + util::formatBytes((double)d.done) + " / " + util::formatBytes((double)d.total);
            if (st.speed > 1) info += "  \xC2\xB7  " + TF("{1} left", util::formatDuration((double)(d.total - d.done) / d.speed));
        } else {
            info += "  \xC2\xB7  " + util::formatBytes((double)d.done);
        }
    }
    gfx_.drawText(info, tx, y + 52, 16, FONT_REGULAR, theme::dim, tw);
}

void App::renderFooter()
{
    gfx_.fillRect(0, FOOTER_Y, W, H - FOOTER_Y, Color(6, 9, 20, 200));
    gfx_.fillRect(0, FOOTER_Y, W, 1, Color(255, 255, 255, 14));
    int x = MARGIN, cy = FOOTER_Y + (H - FOOTER_Y) / 2;
    auto hint = [&](PadGlyph g, const std::string& label) { x += gfx_.hint(g, label, x, cy, theme::dim) + 34; };

    if (modal_.open) {
        hint(GLYPH_CROSS, T("Select"));
        hint(GLYPH_CIRCLE, T("Cancel"));
    } else {
        switch (tab_) {
        case TAB_BROWSER: {
            bool link = sel_ >= 0 && sel_ < (int)page_.blocks.size() && page_.blocks[sel_].kind == PageBlock::Link;
            bool pkg = link && page_.blocks[sel_].isPkg;
            if (link) hint(GLYPH_CROSS, pkg ? T("Download PKG") : T("Open link"));
            if (link && !pkg) hint(GLYPH_SQUARE, T("Download link"));
            if (!isHome_ && !loading_) hint(GLYPH_TOUCH, T("Show website"));
            hint(GLYPH_TRIANGLE, T("Address / Search"));
            hint(GLYPH_CIRCLE, loading_ ? T("Stop loading") : T("Back"));
            hint(GLYPH_OPTIONS, T("Page options"));
            break;
        }
        case TAB_DOWNLOADS:
            hint(GLYPH_CROSS, T("Pause / Resume"));
            hint(GLYPH_SQUARE, T("Cancel / Delete file"));
            hint(GLYPH_TRIANGLE, T("Remove from list"));
            hint(GLYPH_OPTIONS, T("More"));
            break;
        case TAB_FILES:
            hint(GLYPH_CROSS, T("Open"));
            hint(GLYPH_CIRCLE, T("Up one level"));
            hint(GLYPH_SQUARE, T("Delete"));
            hint(GLYPH_TRIANGLE, T("Actions"));
            hint(GLYPH_L2, "");
            x -= 34;
            hint(GLYPH_R2, T("Page"));
            break;
        case TAB_SETTINGS:
            hint(GLYPH_CROSS, T("Change"));
            break;
        default: break;
        }
    }

    // access status on the right
    std::string s = fullAccess_ ? T("Full file system access") : T("Sandboxed (no GoldHEN)");
    Color c = fullAccess_ ? theme::green : theme::orange;
    int tw = gfx_.textWidth(s, 20, FONT_SEMIBOLD);
    int rx = W - MARGIN - tw;
    if (x > rx - 50) {
        // Not enough room next to the button hints: show only the icon.
        gfx_.icon(fullAccess_ ? ICON_UNLOCK : ICON_LOCK, W - MARGIN - 12, cy, 22, c);
        return;
    }
    gfx_.drawText(s, rx, cy - gfx_.lineHeight(20, FONT_SEMIBOLD) / 2, 20, FONT_SEMIBOLD, c);
    gfx_.icon(fullAccess_ ? ICON_UNLOCK : ICON_LOCK, rx - 26, cy, 22, c);
}

void App::renderToasts()
{
    int y = FOOTER_Y - 24;
    for (int i = (int)toasts_.size() - 1; i >= 0; i--) {
        Toast& t = toasts_[i];
        uint64_t age = now_ - t.at;
        if (age > 3800) continue;
        float a = age < 150 ? age / 150.f : (age > 3300 ? (3800 - age) / 500.f : 1.f);
        int tw = std::min(760, gfx_.textWidth(t.text, 21, FONT_SEMIBOLD));
        int w = tw + 100, h = 64;
        int x = W - MARGIN - w;
        y -= h;
        gfx_.fillRoundRect(x, y, w, h, 18, Color(30, 40, 72, (uint8_t)(245 * a)));
        gfx_.fillRoundRect(x, y, 8, h, 4, t.color.alpha((uint8_t)(255 * a)));
        gfx_.icon(t.icon, x + 46, y + h / 2, 24, t.color.alpha((uint8_t)(255 * a)));
        gfx_.drawText(t.text, x + 76, y + h / 2 - gfx_.lineHeight(21, FONT_SEMIBOLD) / 2, 21, FONT_SEMIBOLD,
                      theme::text.alpha((uint8_t)(255 * a)), 760);
        y -= 12;
    }
    toasts_.erase(std::remove_if(toasts_.begin(), toasts_.end(), [this](const Toast& t) { return now_ - t.at > 3800; }),
                  toasts_.end());
}

void App::renderModal()
{
    if (!modal_.open) return;
    gfx_.fillRect(0, 0, W, H, Color(3, 6, 16, 170));
    int w = 860;
    std::vector<std::string> lines;
    std::istringstream ss(modal_.message);
    std::string para;
    while (std::getline(ss, para)) {
        auto wl = gfx_.wrap(para, 23, FONT_REGULAR, w - 120, 4);
        lines.insert(lines.end(), wl.begin(), wl.end());
    }
    int n = (int)modal_.options.size();
    int h = 130 + (int)lines.size() * 34 + (modal_.menu ? n * 64 + 10 : 110);
    int x = (W - w) / 2, y = (H - h) / 2;
    gfx_.shadow(x, y, w, h, 28, 20, 200);
    gfx_.fillRoundRect(x, y, w, h, 28, theme::panel2);
    gfx_.strokeRoundRect(x, y, w, h, 28, 2, Color(255, 255, 255, 18));

    int ty = y + 40;
    if (!modal_.menu) {
        Color ic = modal_.danger ? theme::red : theme::accent;
        gfx_.fillCircle(x + 80, ty + 24, 30, ic.alpha(40));
        gfx_.icon(modal_.icon, x + 80, ty + 24, 30, ic);
        gfx_.drawText(modal_.title, x + 130, ty + 2, 30, FONT_BOLD, theme::text, w - 170);
    } else {
        gfx_.drawText(modal_.title, x + 60, ty + 2, 30, FONT_BOLD, theme::text, w - 120);
    }
    ty += 80;
    for (auto& l : lines) {
        gfx_.drawText(l, x + 60, ty, 23, FONT_REGULAR, theme::dim);
        ty += 34;
    }

    if (modal_.menu) {
        ty += 4;
        for (int i = 0; i < n; i++) {
            bool s = i == modal_.sel;
            if (s) gfx_.horizontalGradient(x + 40, ty, w - 80, 56, 16, theme::accent, theme::accent2);
            gfx_.drawText(modal_.options[i], x + 70, ty + 28 - gfx_.lineHeight(23, FONT_SEMIBOLD) / 2, 23, FONT_SEMIBOLD,
                          s ? theme::text : theme::dim, w - 140);
            ty += 64;
        }
    } else {
        int bh = 62, gap = 20;
        int bwTotal = 0;
        std::vector<int> bws;
        for (auto& o : modal_.options) {
            int bw = std::max(200, gfx_.textWidth(o, 23, FONT_SEMIBOLD) + 70);
            bws.push_back(bw);
            bwTotal += bw;
        }
        bwTotal += gap * (n - 1);
        int bx = x + w - 60 - bwTotal;
        int by = y + h - 40 - bh;
        for (int i = 0; i < n; i++) {
            bool s = i == modal_.sel;
            if (s) {
                if (modal_.danger && i == 0) gfx_.fillRoundRect(bx, by, bws[i], bh, 31, theme::red);
                else gfx_.horizontalGradient(bx, by, bws[i], bh, 31, theme::accent, theme::accent2);
            } else {
                gfx_.fillRoundRect(bx, by, bws[i], bh, 31, theme::raised);
            }
            gfx_.drawText(modal_.options[i], bx + bws[i] / 2, by + bh / 2 - gfx_.lineHeight(23, FONT_SEMIBOLD) / 2, 23,
                          FONT_SEMIBOLD, s ? theme::text : theme::dim, 0, ALIGN_CENTER);
            bx += bws[i] + gap;
        }
    }
}

// ---- browser ---------------------------------------------------------------
void App::renderBrowser()
{
    // address bar
    int ax = MARGIN, ay = CONTENT_Y, aw = W - 2 * MARGIN, ah = 72;
    gfx_.fillRoundRect(ax, ay, aw, ah, 36, theme::panel2);
    gfx_.strokeRoundRect(ax, ay, aw, ah, 36, 2, Color(255, 255, 255, 16));
    bool https = util::startsWith(page_.url, "https://");
    gfx_.fillCircle(ax + 40, ay + ah / 2, 22, isHome_ ? theme::raised : (https ? Color(47, 211, 160, 40) : theme::raised));
    gfx_.icon(isHome_ ? ICON_HOME : (https ? ICON_LOCK : ICON_GLOBE), ax + 40, ay + ah / 2, 22,
              https ? theme::green : theme::dim);
    std::string shown = loading_ ? loadUrl_ : (isHome_ ? "" : page_.url);
    int hintW = gfx_.textWidth(T("Edit address"), 20, FONT_REGULAR) + 60;
    if (shown.empty())
        gfx_.drawText(T("Enter an address or search the web"), ax + 80, ay + ah / 2 - gfx_.lineHeight(24, FONT_REGULAR) / 2, 24,
                      FONT_REGULAR, theme::faint);
    else
        gfx_.drawText(shown, ax + 80, ay + ah / 2 - gfx_.lineHeight(24, FONT_REGULAR) / 2, 24, FONT_REGULAR, theme::text,
                      aw - 140 - hintW);
    gfx_.hint(GLYPH_TRIANGLE, T("Edit address"), ax + aw - hintW - 40, ay + ah / 2, theme::faint);
    if (loading_) {
        int bw = 260;
        int pos = (int)((now_ % 1400) / 1400.f * (aw - 60 + bw)) - bw;
        gfx_.setClip(ax + 30, ay + ah - 6, aw - 60, 4);
        gfx_.horizontalGradient(ax + 30 + pos, ay + ah - 6, bw, 4, 2, theme::accent, theme::green);
        gfx_.clearClip();
    }

    // page panel
    renderPanel(PAGE_X, PAGE_Y, PAGE_W, PAGE_H);
    int hx = PAGE_X + PAGE_PAD, hy = PAGE_Y + 28;
    if (isHome_) {
        gfx_.drawText(T("Find and download PKG files"), hx, hy - 4, 36, FONT_BOLD, theme::text, PAGE_W - 2 * PAGE_PAD - 300);
        {
            std::string by = TF("App by {1}", APP_AUTHOR);
            int bw = gfx_.textWidth(by, 19, FONT_SEMIBOLD) + 56;
            int bx = PAGE_X + PAGE_W - PAGE_PAD - bw;
            gfx_.fillRoundRect(bx, hy + 2, bw, 40, 20, Color(155, 108, 246, 40));
            gfx_.icon(ICON_STAR, bx + 22, hy + 22, 18, theme::folder);
            gfx_.drawText(by, bx + 40, hy + 22 - gfx_.lineHeight(19, FONT_SEMIBOLD) / 2, 19, FONT_SEMIBOLD, theme::text);
        }
        gfx_.drawText(T("Browse any website or local server \xE2\x80\x94 .pkg links are saved straight into your PKG folder."),
                      hx, hy + 48, 21, FONT_REGULAR, theme::dim, PAGE_W - 2 * PAGE_PAD);
    } else {
        gfx_.drawText(page_.title, hx, hy - 4, 32, FONT_BOLD, theme::text, PAGE_W - 2 * PAGE_PAD - 220);
        int links = 0;
        for (auto& b : page_.blocks) if (b.kind == PageBlock::Link) links++;
        std::string sub = util::urlHost(page_.url) + "   \xC2\xB7   " + TF("{1} links", std::to_string(links));
        gfx_.drawText(sub, hx, hy + 46, 21, FONT_REGULAR, theme::dim, PAGE_W - 2 * PAGE_PAD - 220);
        if (page_.pkgCount > 0) {
            std::string s = std::to_string(page_.pkgCount) + " PKG";
            int bw = gfx_.textWidth(s, 20, FONT_BOLD) + 60;
            int bx = PAGE_X + PAGE_W - PAGE_PAD - bw;
            gfx_.fillRoundRect(bx, hy + 4, bw, 44, 22, Color(47, 211, 160, 36));
            gfx_.icon(ICON_PKG, bx + 24, hy + 26, 20, theme::green);
            gfx_.drawText(s, bx + 42, hy + 26 - gfx_.lineHeight(20, FONT_BOLD) / 2, 20, FONT_BOLD, theme::green);
        }
    }
    gfx_.fillRect(PAGE_X + 2, PAGE_Y + PAGE_HEADER - 6, PAGE_W - 4, 1, Color(255, 255, 255, 14));

    int vy = PAGE_Y + PAGE_HEADER, vh = PAGE_H - PAGE_HEADER - 20;
    gfx_.setClip(PAGE_X, vy, PAGE_W, vh);
    int textW = PAGE_W - PAGE_PAD * 2;
    for (auto& r : rows_) {
        int y = vy + 14 + r.y - (int)scroll_;
        if (y + r.h < vy - 10 || y > vy + vh + 10) continue;
        const PageBlock& b = page_.blocks[r.block];
        bool s = r.block == sel_;
        int x = PAGE_X + PAGE_PAD;
        switch (b.kind) {
        case PageBlock::Heading: {
            int sz = headingSize(b.level);
            auto lines = gfx_.wrap(b.text, sz, FONT_BOLD, textW, 3);
            int ly = y + 6;
            if (s) gfx_.fillRoundRect(x - 18, y, 6, r.h - 6, 3, theme::accent);
            for (auto& l : lines) { gfx_.drawText(l, x, ly, sz, FONT_BOLD, theme::text); ly += sz + 14; }
            break;
        }
        case PageBlock::Text:
        case PageBlock::ListItem: {
            bool li = b.kind == PageBlock::ListItem;
            int off = li ? 30 : 0;
            auto lines = gfx_.wrap(b.text, 23, FONT_REGULAR, textW - 20 - (li ? 30 : 0), li ? 8 : 12);
            if (s) gfx_.fillRoundRect(x - 18, y + 2, 6, r.h - 8, 3, theme::accent);
            if (li) gfx_.fillCircle(x + 8, y + 22, 5, theme::accent);
            int ly = y + 4;
            for (auto& l : lines) {
                gfx_.drawText(l, x + off, ly, 23, FONT_REGULAR, s ? theme::text : rgb(0xb9c3e2));
                ly += 34;
            }
            break;
        }
        case PageBlock::Link: {
            int lw = textW;
            if (s) {
                gfx_.fillRoundRect(x - 14, y, lw + 28, r.h, 18, theme::raised);
                gfx_.strokeRoundRect(x - 14, y, lw + 28, r.h, 18, 2, b.isPkg ? theme::green : theme::accent);
            } else {
                gfx_.fillRoundRect(x - 14, y, lw + 28, r.h, 18, Color(255, 255, 255, 6));
            }
            Color ic = b.isPkg ? theme::green : theme::link;
            gfx_.fillCircle(x + 22, y + r.h / 2, 20, ic.alpha(36));
            gfx_.icon(b.isPkg ? ICON_PKG : ICON_LINK, x + 22, y + r.h / 2, 20, ic);
            int right = 0;
            if (b.isPkg) {
                int bw = gfx_.textWidth("PKG", 17, FONT_BOLD) + 26;
                gfx_.fillRoundRect(x + lw - bw, y + r.h / 2 - 15, bw, 30, 15, theme::green);
                gfx_.drawText("PKG", x + lw - bw / 2, y + r.h / 2 - gfx_.lineHeight(17, FONT_BOLD) / 2, 17, FONT_BOLD,
                              rgb(0x062a1f), 0, ALIGN_CENTER);
                right = bw + 16;
            }
            gfx_.drawText(b.text, x + 60, y + r.h / 2 - gfx_.lineHeight(23, FONT_SEMIBOLD) / 2, 23, FONT_SEMIBOLD,
                          s ? theme::text : ic, lw - 70 - right);
            break;
        }
        case PageBlock::Rule:
            gfx_.fillRect(x, y + r.h / 2, textW, 1, Color(255, 255, 255, 24));
            break;
        }
    }
    gfx_.clearClip();
    if (page_.blocks.empty())
        gfx_.drawText(T("This page has no readable content."), PAGE_X + PAGE_W / 2, vy + 120, 24, FONT_REGULAR, theme::faint,
                      0, ALIGN_CENTER);
    renderScrollbar(PAGE_X + PAGE_W - 16, vy + 10, vh - 20, scroll_, (float)contentH_ + 40, (float)vh);

    // side panel: details of the selected item
    int sx = PAGE_X + PAGE_W + 20, sw = W - MARGIN - sx;
    renderPanel(sx, PAGE_Y, sw, PAGE_H);
    int px = sx + 32, py = PAGE_Y + 32, pw = sw - 64;
    gfx_.drawText(T("SELECTED"), px, py, 17, FONT_BOLD, theme::faint);
    py += 36;
    const PageBlock* b = (sel_ >= 0 && sel_ < (int)page_.blocks.size()) ? &page_.blocks[sel_] : nullptr;
    if (b && b->kind == PageBlock::Link) {
        Color ic = b->isPkg ? theme::green : theme::link;
        gfx_.fillRoundRect(px, py, 72, 72, 20, ic.alpha(36));
        gfx_.icon(b->isPkg ? ICON_PKG : ICON_LINK, px + 36, py + 36, 34, ic);
        gfx_.drawText(b->isPkg ? T("PKG package") : T("Web link"), px + 92, py + 6, 24, FONT_BOLD, theme::text, pw - 92);
        gfx_.drawText(b->isPkg ? T("Downloads to your PKG folder") : T("Opens as a page"), px + 92, py + 40, 18,
                      FONT_REGULAR, theme::dim, pw - 92);
        py += 104;
        auto nameLines = gfx_.wrap(util::fileNameFromUrl(b->href).empty() ? b->text : util::fileNameFromUrl(b->href), 22,
                                   FONT_SEMIBOLD, pw, 3);
        for (auto& l : nameLines) { gfx_.drawText(l, px, py, 22, FONT_SEMIBOLD, theme::text); py += 32; }
        py += 10;
        auto urlLines = gfx_.wrap(util::urlDecode(b->href), 18, FONT_REGULAR, pw, 5);
        for (auto& l : urlLines) { gfx_.drawText(l, px, py, 18, FONT_REGULAR, theme::dim); py += 27; }
        py += 22;
        gfx_.fillRect(px, py, pw, 1, Color(255, 255, 255, 14));
        py += 22;
        gfx_.drawText(T("SAVE LOCATION"), px, py, 17, FONT_BOLD, theme::faint);
        py += 30;
        gfx_.icon(ICON_FOLDER, px + 14, py + 16, 24, theme::folder);
        std::string dir = targetDirFor(util::fileNameFromUrl(b->href));
        gfx_.drawText(dir, px + 40, py, 21, FONT_SEMIBOLD, theme::text, pw - 40);
        py += 60;
        int bh = 62;
        gfx_.horizontalGradient(px, py, pw, bh, 31, b->isPkg ? rgb(0x1fae85) : theme::accent,
                                b->isPkg ? theme::green : theme::accent2);
        gfx_.hint(b->isPkg ? GLYPH_CROSS : GLYPH_SQUARE, b->isPkg ? T("Download now") : T("Download as file"), px + 24,
                  py + bh / 2, theme::text);
    } else {
        gfx_.icon(ICON_LINK, px + 36, py + 36, 34, theme::faint);
        auto lines = gfx_.wrap(T("Move the cursor onto a link to see where it leads and where downloads are saved."), 21,
                               FONT_REGULAR, pw, 5);
        py += 90;
        for (auto& l : lines) { gfx_.drawText(l, px, py, 21, FONT_REGULAR, theme::dim); py += 32; }
    }

    // history info at the bottom of the side panel
    int fy = PAGE_Y + PAGE_H - 120;
    gfx_.fillRect(px, fy, pw, 1, Color(255, 255, 255, 14));
    gfx_.drawText(T("PKG FOLDER"), px, fy + 22, 17, FONT_BOLD, theme::faint);
    gfx_.drawText(settings_.pkgDir, px, fy + 52, 21, FONT_SEMIBOLD, theme::green, pw);
}

// ---- downloads -------------------------------------------------------------
static Color stateColor(DlState s)
{
    switch (s) {
    case DlState::Active: return theme::accent;
    case DlState::Connecting: return theme::accent;
    case DlState::Queued: return theme::dim;
    case DlState::Paused: return theme::orange;
    case DlState::Done: return theme::green;
    case DlState::Failed: return theme::red;
    case DlState::Canceled: return theme::faint;
    }
    return theme::dim;
}

static const char* stateName(DlState s)
{
    switch (s) {
    case DlState::Active: return T("Downloading");
    case DlState::Connecting: return T("Connecting");
    case DlState::Queued: return T("Queued");
    case DlState::Paused: return T("Paused");
    case DlState::Done: return T("Completed");
    case DlState::Failed: return T("Failed");
    case DlState::Canceled: return T("Canceled");
    }
    return "";
}

void App::renderDownloads()
{
    DownloadStats st = downloads_.stats();
    auto items = downloads_.snapshot();

    // stat tiles
    struct Tile { const char* label; std::string value; Color color; Icon icon; };
    Tile tiles[4] = {
        {T("Active"), std::to_string(st.active), theme::accent, ICON_DOWNLOAD},
        {T("Queued"), std::to_string(st.queued), theme::dim, ICON_PAUSE},
        {T("Completed"), std::to_string(st.done), theme::green, ICON_CHECK},
        {T("Total speed"), util::formatSpeed(st.speed), theme::accent2, ICON_GLOBE},
    };
    int tw = (W - 2 * MARGIN - 3 * 20) / 4, th = 120;
    for (int i = 0; i < 4; i++) {
        int x = MARGIN + i * (tw + 20), y = CONTENT_Y;
        renderPanel(x, y, tw, th);
        gfx_.fillCircle(x + 64, y + th / 2, 34, tiles[i].color.alpha(36));
        gfx_.icon(tiles[i].icon, x + 64, y + th / 2, 30, tiles[i].color);
        gfx_.drawText(tiles[i].value, x + 118, y + 20, 34, FONT_BOLD, theme::text, tw - 140);
        gfx_.drawText(tiles[i].label, x + 120, y + 70, 19, FONT_REGULAR, theme::dim);
    }

    int ly = CONTENT_Y + th + 24, lh = FOOTER_Y - 20 - ly;
    renderPanel(MARGIN, ly, W - 2 * MARGIN, lh);
    if (items.empty()) {
        int cx = W / 2, cy = ly + lh / 2 - 60;
        gfx_.fillCircle(cx, cy, 64, theme::raised);
        gfx_.icon(ICON_DOWNLOAD, cx, cy, 54, theme::dim);
        gfx_.drawText(T("No downloads yet"), cx, cy + 90, 30, FONT_BOLD, theme::text, 0, ALIGN_CENTER);
        gfx_.drawText(T("Open a .pkg link in the Browser tab and it will show up here."), cx, cy + 136, 22, FONT_REGULAR,
                      theme::dim, 0, ALIGN_CENTER);
        return;
    }
    dlSel_ = std::min(std::max(0, dlSel_), (int)items.size() - 1);
    const int ih = 118, gap = 12;
    int view = lh - 40;
    float target = dlScroll_;
    int selY = dlSel_ * (ih + gap);
    if (selY < target) target = (float)selY;
    if (selY + ih > target + view) target = (float)(selY + ih - view);
    dlScroll_ = target;

    gfx_.setClip(MARGIN, ly + 10, W - 2 * MARGIN, lh - 20);
    for (int i = 0; i < (int)items.size(); i++) {
        const DownloadItem& d = items[i];
        int x = MARGIN + 24, y = ly + 20 + i * (ih + gap) - (int)dlScroll_, w = W - 2 * MARGIN - 60;
        if (y + ih < ly || y > ly + lh) continue;
        bool s = i == dlSel_;
        gfx_.fillRoundRect(x, y, w, ih, 20, s ? theme::raised : Color(255, 255, 255, 6));
        if (s) gfx_.strokeRoundRect(x, y, w, ih, 20, 2, theme::accent);
        bool pkg = util::endsWithNoCase(d.name, ".pkg");
        Color ic = pkg ? theme::green : theme::link;
        gfx_.fillRoundRect(x + 24, y + 24, 70, 70, 18, ic.alpha(36));
        gfx_.icon(pkg ? ICON_PKG : ICON_FILE, x + 59, y + 59, 34, ic);

        Color sc = stateColor(d.state);
        std::string chip = stateName(d.state);
        int cw = gfx_.textWidth(chip, 18, FONT_BOLD) + 34;
        gfx_.fillRoundRect(x + w - 24 - cw, y + 22, cw, 34, 17, sc.alpha(40));
        gfx_.drawText(chip, x + w - 24 - cw / 2, y + 22 + 17 - gfx_.lineHeight(18, FONT_BOLD) / 2, 18, FONT_BOLD, sc, 0,
                      ALIGN_CENTER);

        int tx = x + 118, tw2 = w - 118 - cw - 60;
        gfx_.drawText(d.name, tx, y + 18, 25, FONT_SEMIBOLD, theme::text, tw2);
        std::string info;
        float frac = d.total > 0 ? (float)d.done / (float)d.total : -1.f;
        switch (d.state) {
        case DlState::Active: {
            char pct[16] = "";
            if (frac >= 0) snprintf(pct, sizeof(pct), "%d%%  \xC2\xB7  ", (int)(frac * 100));
            info = pct + (d.total > 0 ? TF("{1} of {2}", util::formatBytes((double)d.done), util::formatBytes((double)d.total))
                                      : util::formatBytes((double)d.done)) + "  \xC2\xB7  " +
                   util::formatSpeed(d.speed);
            if (d.total > 0 && d.speed > 1) info += "  \xC2\xB7  " + TF("{1} left", util::formatDuration((d.total - d.done) / d.speed));
            break;
        }
        case DlState::Done: info = util::formatBytes((double)d.done) + "  \xC2\xB7  " + d.path; break;
        case DlState::Failed: info = d.error; break;
        case DlState::Paused:
            info = TF("Paused at {1}", d.total > 0 ? TF("{1} of {2}", util::formatBytes((double)d.done), util::formatBytes((double)d.total)) : util::formatBytes((double)d.done));
            break;
        case DlState::Connecting: info = TF("Connecting to {1}\xE2\x80\xA6", util::urlHost(d.url)); break;
        case DlState::Queued: info = TF("Waiting \xC2\xB7 {1}", util::urlHost(d.url)); break;
        case DlState::Canceled: info = T("Canceled"); break;
        }
        gfx_.drawText(info, tx, y + 56, 19, FONT_REGULAR, d.state == DlState::Failed ? theme::red : theme::dim, w - 160);
        int barW = w - 118 - 24;
        gfx_.fillRoundRect(tx, y + ih - 22, barW, 6, 3, Color(255, 255, 255, 18));
        if (d.state == DlState::Done) gfx_.fillRoundRect(tx, y + ih - 22, barW, 6, 3, theme::green);
        else if (frac > 0)
            gfx_.horizontalGradient(tx, y + ih - 22, std::max(6, (int)(barW * frac)), 6, 3,
                                    d.state == DlState::Active ? theme::accent : sc, d.state == DlState::Active ? theme::green : sc);
    }
    gfx_.clearClip();
    int contentH = (int)items.size() * (ih + gap);
    renderScrollbar(W - MARGIN - 18, ly + 20, lh - 40, dlScroll_, (float)contentH, (float)view);
}

// ---- files -----------------------------------------------------------------
void App::renderFiles()
{
    // path bar
    int ax = MARGIN, ay = CONTENT_Y, aw = W - 2 * MARGIN, ah = 72;
    gfx_.fillRoundRect(ax, ay, aw, ah, 36, theme::panel2);
    gfx_.strokeRoundRect(ax, ay, aw, ah, 36, 2, Color(255, 255, 255, 16));
    gfx_.fillCircle(ax + 40, ay + ah / 2, 22, theme::raised);
    gfx_.icon(ICON_DRIVE, ax + 40, ay + ah / 2, 24, theme::dim);
    std::string count = TF("{1} items", std::to_string(entries_.size()));
    int cw = gfx_.textWidth(count, 20, FONT_REGULAR);
    // breadcrumb
    std::string path = gfx_.ellipsize(cwd_, 24, FONT_SEMIBOLD, aw - 180 - cw, true);
    gfx_.drawText(path, ax + 80, ay + ah / 2 - gfx_.lineHeight(24, FONT_SEMIBOLD) / 2, 24, FONT_SEMIBOLD, theme::text);
    gfx_.drawText(count, ax + aw - 36 - cw, ay + ah / 2 - gfx_.lineHeight(20, FONT_REGULAR) / 2, 20, FONT_REGULAR,
                  theme::faint);

    // list
    int lx = MARGIN, ly = CONTENT_Y + 96, lw = 1300, lh = FOOTER_Y - 20 - ly;
    renderPanel(lx, ly, lw, lh);
    gfx_.drawText(T("NAME"), lx + 110, ly + 22, 16, FONT_BOLD, theme::faint);
    gfx_.drawText(T("SIZE"), lx + lw - 400, ly + 22, 16, FONT_BOLD, theme::faint, 0, ALIGN_RIGHT);
    gfx_.drawText(T("MODIFIED"), lx + lw - 260, ly + 22, 16, FONT_BOLD, theme::faint);
    gfx_.fillRect(lx + 2, ly + 58, lw - 4, 1, Color(255, 255, 255, 14));

    int vy = ly + 66, vh = lh - 80;
    const int rh = 62;
    int n = (int)entries_.size();
    if (n == 0) {
        bool err = !dirError_.empty();
        gfx_.icon(err ? ICON_LOCK : ICON_FOLDER, lx + lw / 2, vy + vh / 2 - 60, 60, err ? theme::orange : theme::faint);
        gfx_.drawText(err ? T("This folder cannot be opened") : T("This folder is empty"), lx + lw / 2, vy + vh / 2, 28, FONT_BOLD,
                      theme::text, 0, ALIGN_CENTER);
        gfx_.drawText(err ? dirError_ : T("Press TRIANGLE for actions such as creating a new folder."), lx + lw / 2,
                      vy + vh / 2 + 44, 21, FONT_REGULAR, theme::dim, lw - 100, ALIGN_CENTER);
    }
    fileSel_ = std::min(std::max(0, fileSel_), std::max(0, n - 1));
    int selY = fileSel_ * rh;
    if (selY < fileScroll_) fileScroll_ = (float)selY;
    if (selY + rh > fileScroll_ + vh) fileScroll_ = (float)(selY + rh - vh);

    gfx_.setClip(lx, vy, lw, vh);
    int first = std::max(0, (int)(fileScroll_ / rh) - 1);
    for (int i = first; i < n; i++) {
        int y = vy + i * rh - (int)fileScroll_;
        if (y > vy + vh) break;
        const FsEntry& e = entries_[i];
        bool s = i == fileSel_;
        if (s) {
            gfx_.fillRoundRect(lx + 16, y + 2, lw - 32, rh - 4, 16, theme::raised);
            gfx_.strokeRoundRect(lx + 16, y + 2, lw - 32, rh - 4, 16, 2, theme::accent);
        }
        bool pkg = !e.isDir && util::endsWithNoCase(e.name, ".pkg");
        Color ic = e.isDir ? theme::folder : (pkg ? theme::green : theme::dim);
        gfx_.icon(e.isDir ? ICON_FOLDER : (pkg ? ICON_PKG : ICON_FILE), lx + 66, y + rh / 2, 30, ic);
        gfx_.drawText(e.name + (e.isLink ? "  (link)" : ""), lx + 110, y + rh / 2 - gfx_.lineHeight(23, FONT_SEMIBOLD) / 2,
                      23, s ? FONT_SEMIBOLD : FONT_REGULAR, s ? theme::text : rgb(0xcdd5ee), lw - 560);
        if (!e.isDir)
            gfx_.drawText(util::formatBytes((double)e.size), lx + lw - 400, y + rh / 2 - gfx_.lineHeight(20, FONT_REGULAR) / 2,
                          20, FONT_REGULAR, theme::dim, 0, ALIGN_RIGHT);
        gfx_.drawText(fs::formatDate(e.mtime), lx + lw - 260, y + rh / 2 - gfx_.lineHeight(20, FONT_REGULAR) / 2, 20,
                      FONT_REGULAR, theme::faint);
    }
    gfx_.clearClip();
    renderScrollbar(lx + lw - 12, vy + 6, vh - 12, fileScroll_, (float)n * rh, (float)vh);

    // details panel
    int sx = lx + lw + 20, sw = W - MARGIN - sx;
    renderPanel(sx, ly, sw, lh);
    int px = sx + 32, py = ly + 32, pw = sw - 64;
    gfx_.drawText(T("DETAILS"), px, py, 17, FONT_BOLD, theme::faint);
    py += 40;
    if (fileSel_ < n) {
        const FsEntry& e = entries_[fileSel_];
        bool pkg = !e.isDir && util::endsWithNoCase(e.name, ".pkg");
        Color ic = e.isDir ? theme::folder : (pkg ? theme::green : theme::link);
        gfx_.fillRoundRect(px, py, 88, 88, 24, ic.alpha(36));
        gfx_.icon(e.isDir ? ICON_FOLDER : (pkg ? ICON_PKG : ICON_FILE), px + 44, py + 44, 44, ic);
        py += 112;
        auto nl = gfx_.wrap(e.name, 25, FONT_BOLD, pw, 3);
        for (auto& l : nl) { gfx_.drawText(l, px, py, 25, FONT_BOLD, theme::text); py += 36; }
        py += 14;
        auto row = [&](const std::string& k, const std::string& v) {
            gfx_.drawText(k, px, py, 19, FONT_REGULAR, theme::faint);
            gfx_.drawText(v, px + 120, py, 19, FONT_SEMIBOLD, theme::text, pw - 120);
            py += 34;
        };
        row(T("Type"), e.isDir ? T("Folder") : (pkg ? T("PS4 package") : T("File")));
        if (!e.isDir) row(T("Size"), util::formatBytes((double)e.size));
        row(T("Modified"), fs::formatDate(e.mtime));
        std::string full = util::joinPath(cwd_, e.name);
        py += 8;
        auto pl = gfx_.wrap(full, 18, FONT_REGULAR, pw, 4);
        for (auto& l : pl) { gfx_.drawText(l, px, py, 18, FONT_REGULAR, theme::dim); py += 26; }
        if (fs::isProtected(full)) {
            py += 12;
            gfx_.fillRoundRect(px, py, pw, 50, 14, Color(255, 93, 108, 30));
            gfx_.icon(ICON_WARN, px + 28, py + 25, 22, theme::red);
            gfx_.drawText(T("System location"), px + 54, py + 25 - gfx_.lineHeight(19, FONT_SEMIBOLD) / 2, 19, FONT_SEMIBOLD,
                          theme::red);
        }
    }

    int fy = ly + lh - 132;
    gfx_.fillRect(px, fy, pw, 1, Color(255, 255, 255, 14));
    gfx_.drawText(T("ACCESS"), px, fy + 22, 17, FONT_BOLD, theme::faint);
    Color c = fullAccess_ ? theme::green : theme::orange;
    gfx_.icon(fullAccess_ ? ICON_UNLOCK : ICON_LOCK, px + 14, fy + 68, 24, c);
    gfx_.drawText(accessText(), px + 40, fy + 54, 19, FONT_SEMIBOLD, c, pw - 40);
}

// ---- settings --------------------------------------------------------------
void App::renderSettings()
{
    int lx = MARGIN, ly = CONTENT_Y, lw = 1300, lh = FOOTER_Y - 20 - ly;
    renderPanel(lx, ly, lw, lh);
    gfx_.drawText(T("Settings"), lx + 40, ly + 30, 34, FONT_BOLD, theme::text);
    gfx_.drawText(TF("Changes are saved automatically to {1}", plat::configDir()), lx + 40, ly + 80, 20, FONT_REGULAR, theme::dim,
                  lw - 80);

    struct Item { const char* title; const char* desc; std::string value; int toggle; Icon icon; };
    Item items[SETTINGS_COUNT] = {
        {T("PKG download folder"), "Where .pkg files are saved (default /data/pkg)", settings_.pkgDir, -1, ICON_PKG},
        {"Other downloads folder", "Where all non-PKG files are saved", settings_.otherDir, -1, ICON_FOLDER},
        {"Ask before downloading", "Show a confirmation before a download starts", "", settings_.confirmDownloads, ICON_DOWNLOAD},
        {"System notifications", "Notify when a download finishes or fails", "", settings_.notifications, ICON_STAR},
        {T("Show hidden files"), "Show files starting with a dot in the file manager", "", settings_.showHidden, ICON_FILE},
        {"Ad blocker", "Blocks ads and pop-ups in the website view (TOUCHPAD)", "", settings_.adBlock, ICON_LOCK},
        {"Language", "Automatic uses the console's system language",
         settings_.language == -1 ? TF("Automatic ({1})", languageName(language())) : std::string(languageName(language())), -1, ICON_GLOBE},
        {"Confirm button", "Button that selects and confirms (the other one goes back)",
         settings_.confirmButton == -1 ? TF("Automatic ({1})", plat::systemCircleIsEnter() ? T("Circle") : T("Cross"))
                                       : std::string(settings_.confirmButton == 1 ? T("Circle") : T("Cross")), -1, ICON_SETTINGS},
        {"Updates", "Check for a new version of OpenWorld and install it", updStatus_.empty() ? TF("Version {1}", APP_VERSION) : updStatus_, -1, ICON_DOWNLOAD},
        {"Reset settings", "Restore the default folders and options", "", -1, ICON_WARN},
        {"Exit application", "Close OpenWorld and return to the home screen", "", -1, ICON_BACK},
    };
    int y = ly + 118;
    const int rh = 65;
    for (int i = 0; i < SETTINGS_COUNT; i++) {
        bool s = i == setSel_;
        int x = lx + 24, w = lw - 48;
        gfx_.fillRoundRect(x, y, w, rh - 10, 20, s ? theme::raised : Color(255, 255, 255, 5));
        if (s) gfx_.strokeRoundRect(x, y, w, rh - 10, 20, 2, theme::accent);
        Color ic = i >= 9 ? (i == 9 ? theme::orange : theme::red) : theme::accent;
        gfx_.fillCircle(x + 50, y + (rh - 10) / 2, 24, ic.alpha(36));
        gfx_.icon(items[i].icon, x + 50, y + (rh - 10) / 2, 24, ic);
        gfx_.drawText(T(items[i].title), x + 100, y + 0, 23, FONT_SEMIBOLD, theme::text, 640);
        gfx_.drawText(T(items[i].desc), x + 100, y + 29, 18, FONT_REGULAR, theme::dim, 660);
        if (items[i].toggle >= 0) {
            bool on = items[i].toggle == 1;
            int tw = 86, th = 44, tx = x + w - 30 - tw, ty = y + (rh - 10 - th) / 2;
            gfx_.fillRoundRect(tx, ty, tw, th, th / 2, on ? theme::green : rgb(0x2b3558));
            gfx_.fillCircle(on ? tx + tw - th / 2 : tx + th / 2, ty + th / 2, th / 2 - 5, theme::text);
        } else if (!items[i].value.empty()) {
            gfx_.drawText(items[i].value, x + w - 30, y + (rh - 10) / 2 - gfx_.lineHeight(22, FONT_SEMIBOLD) / 2, 22,
                          FONT_SEMIBOLD, theme::green, 400, ALIGN_RIGHT);
        }
        y += rh;
    }

    // about panel
    int sx = lx + lw + 20, sw = W - MARGIN - sx;
    renderPanel(sx, ly, sw, lh);
    int px = sx + 36, py = ly + 40, pw = sw - 72;
    gfx_.horizontalGradient(px, py, 96, 96, 26, theme::accent, theme::accent2);
    gfx_.icon(ICON_DOWNLOAD, px + 48, py + 48, 44, theme::text);
    gfx_.drawText(APP_NAME, px + 120, py + 12, 34, FONT_BOLD, theme::text);
    gfx_.drawText(TF("Version {1}", APP_VERSION), px + 122, py + 58, 20, FONT_REGULAR, theme::dim);
    py += 130;
    // credits
    gfx_.fillRoundRect(px, py, pw, 92, 20, Color(91, 124, 250, 30));
    gfx_.strokeRoundRect(px, py, pw, 92, 20, 2, Color(91, 124, 250, 90));
    gfx_.icon(ICON_STAR, px + 46, py + 46, 34, theme::folder);
    gfx_.drawText(T("Created by"), px + 86, py + 14, 18, FONT_REGULAR, theme::dim, pw - 100);
    gfx_.drawText(APP_AUTHOR, px + 86, py + 38, 32, FONT_BOLD, theme::text, pw - 100);
    py += 120;
    const char* about[] = {
        "A web browser for jailbroken PS4 consoles that downloads .pkg files straight into your PKG folder.",
        "Includes a full file manager with access to the whole PS4 file system (requires GoldHEN).",
    };
    for (auto a : about) {
        auto lines = gfx_.wrap(T(a), 20, FONT_REGULAR, pw, 6);
        for (auto& l : lines) { gfx_.drawText(l, px, py, 20, FONT_REGULAR, theme::dim); py += 30; }
        py += 8;
    }
    py += 4;
    gfx_.fillRect(px, py, pw, 1, Color(255, 255, 255, 14));
    py += 24;
    gfx_.drawText(T("STATUS"), px, py, 17, FONT_BOLD, theme::faint);
    py += 34;
    Color c = fullAccess_ ? theme::green : theme::orange;
    gfx_.icon(fullAccess_ ? ICON_UNLOCK : ICON_LOCK, px + 14, py + 14, 24, c);
    auto sl = gfx_.wrap(accessText(), 19, FONT_SEMIBOLD, pw - 40, 2);
    for (auto& l : sl) { gfx_.drawText(l, px + 40, py, 19, FONT_SEMIBOLD, c); py += 28; }
    py += 20;
    gfx_.drawText(T("Built with the OpenOrbis PS4 toolchain."), px, py, 18, FONT_REGULAR, theme::faint, pw);
    gfx_.drawText(T("Font: Poppins (SIL Open Font License)."), px, py + 28, 18, FONT_REGULAR, theme::faint, pw);
}
