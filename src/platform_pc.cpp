// Desktop implementation used for developing and previewing the UI.
// Keyboard: arrows = D-pad, Enter = Cross, Backspace/Esc = Circle,
// S = Square, T = Triangle, Q/E = L1/R1, PgUp/PgDn = L2/R2, Tab = Options.
//
// For automated screenshots set OWB_SCRIPT, e.g.
//   OWB_SCRIPT="wait:10 r1 wait:5 shot:files.bmp quit"
#ifndef __PS4__

#include "platform.h"
#include "util.h"

#include <SDL2/SDL.h>
#include <curl/curl.h>

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <thread>
#include <atomic>
#include <sstream>
#include <unistd.h>

static SDL_Window*  g_window = nullptr;
static SDL_Surface* g_frame = nullptr;
static bool         g_quit = false;
static uint32_t     g_keys = 0;

static std::deque<std::string> g_script;
static int                     g_wait = 0;
static std::deque<std::string> g_typed;
static bool                    g_scripted = false;

namespace plat {

uint64_t ticksMs() { return SDL_GetTicks64(); }

bool init()
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    if (const char* s = getenv("OWB_SCRIPT")) {
        std::istringstream ss(s);
        std::string tok;
        while (ss >> tok) {
            if (util::startsWith(tok, "type:")) g_typed.push_back(util::urlDecode(tok.substr(5)));
            else g_script.push_back(tok);
        }
        g_scripted = true;
    }
    return SDL_Init(SDL_INIT_VIDEO) == 0;
}

void shutdown()
{
    SDL_Quit();
    curl_global_cleanup();
}

SDL_Surface* videoInit(int w, int h)
{
    g_window = SDL_CreateWindow("OpenWorld Browser (desktop preview)", SDL_WINDOWPOS_CENTERED,
                                SDL_WINDOWPOS_CENTERED, w * 2 / 3, h * 2 / 3, SDL_WINDOW_RESIZABLE);
    if (!g_window) return nullptr;
    g_frame = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    return g_frame;
}

void videoPresent()
{
    SDL_Surface* ws = SDL_GetWindowSurface(g_window);
    if (ws) {
        SDL_BlitScaled(g_frame, nullptr, ws, nullptr);
        SDL_UpdateWindowSurface(g_window);
    }
}

void sleepMs(uint32_t ms) { SDL_Delay(ms); }

static uint32_t keyToButton(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP: return BTN_UP;
    case SDLK_DOWN: return BTN_DOWN;
    case SDLK_LEFT: return BTN_LEFT;
    case SDLK_RIGHT: return BTN_RIGHT;
    case SDLK_RETURN: return BTN_CROSS;
    case SDLK_BACKSPACE:
    case SDLK_ESCAPE: return BTN_CIRCLE;
    case SDLK_s: return BTN_SQUARE;
    case SDLK_t: return BTN_TRIANGLE;
    case SDLK_q: return BTN_L1;
    case SDLK_e: return BTN_R1;
    case SDLK_PAGEUP: return BTN_L2;
    case SDLK_PAGEDOWN: return BTN_R2;
    case SDLK_TAB: return BTN_OPTIONS;
    case SDLK_w: return BTN_TOUCH;
    default: return 0;
    }
}

static uint32_t tokenToButton(const std::string& t)
{
    static const struct { const char* n; uint32_t b; } map[] = {
        {"up", BTN_UP}, {"down", BTN_DOWN}, {"left", BTN_LEFT}, {"right", BTN_RIGHT},
        {"cross", BTN_CROSS}, {"circle", BTN_CIRCLE}, {"square", BTN_SQUARE}, {"triangle", BTN_TRIANGLE},
        {"l1", BTN_L1}, {"r1", BTN_R1}, {"l2", BTN_L2}, {"r2", BTN_R2}, {"options", BTN_OPTIONS}, {"touch", BTN_TOUCH},
    };
    for (auto& m : map) if (t == m.n) return m.b;
    return 0;
}

uint32_t readButtons()
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) g_quit = true;
        else if (ev.type == SDL_KEYDOWN) g_keys |= keyToButton(ev.key.keysym.sym);
        else if (ev.type == SDL_KEYUP) g_keys &= ~keyToButton(ev.key.keysym.sym);
    }
    if (!g_scripted) return g_keys;

    if (g_wait > 0) { g_wait--; return 0; }
    if (g_script.empty()) return 0;
    std::string tok = g_script.front();
    g_script.pop_front();
    if (util::startsWith(tok, "wait:")) { g_wait = atoi(tok.c_str() + 5); return 0; }
    if (util::startsWith(tok, "shot:")) { SDL_SaveBMP(g_frame, tok.substr(5).c_str()); return 0; }
    if (util::startsWith(tok, "sleep:")) { usleep(atoi(tok.c_str() + 6) * 1000); return 0; }
    if (tok == "quit") { g_quit = true; return 0; }
    g_wait = 2; // release the button for a couple of frames
    return tokenToButton(tok);
}

bool quitRequested() { return g_quit; }

bool systemCircleIsEnter() { return getenv("OWB_CIRCLE_ENTER") != nullptr; }
void setCircleConfirm(bool) {} // keyboard keys keep their meaning in the preview

bool installPackage(const std::string& path, const std::string& contentId, const std::string& title, std::string& error)
{
    std::cout << "[install] " << path << " (" << contentId << ", " << title << ")" << std::endl;
    if (getenv("OWB_FAKE_INSTALL")) return true;
    error = "Installing packages is only possible on the PS4";
    return false;
}

bool showWebPage(const std::string& url, const std::function<void()>& frame, std::string& error)
{
    frame();
    std::cout << "[web view] " << url << std::endl;
    // For testing: OWB_WEBVIEW_CMD is run with %s replaced by the address
    // (e.g. a curl command) while the app keeps drawing frames.
    const char* cmd = getenv("OWB_WEBVIEW_CMD");
    if (!cmd) {
        error = "The web view is only available on the PS4";
        return false;
    }
    std::string c = cmd;
    size_t p = c.find("%s");
    if (p != std::string::npos) c.replace(p, 2, "'" + url + "'");
    std::atomic<bool> done{false};
    std::thread t([&] { int rc = system(c.c_str()); (void)rc; done = true; });
    while (!done) frame();
    t.join();
    return true;
}

bool textInput(const std::string& title, const std::string& initial, std::string& out, bool,
               const std::function<void()>& frame)
{
    frame();
    if (g_scripted) {
        if (g_typed.empty()) return false;
        out = g_typed.front();
        g_typed.pop_front();
        return true;
    }
    std::cout << title << " [" << initial << "]: " << std::flush;
    std::string line;
    if (!std::getline(std::cin, line)) return false;
    out = line.empty() ? initial : line;
    return true;
}

bool systemLanguageIsGerman()
{
    const char* vars[] = {"OWB_LANG", "LC_ALL", "LC_MESSAGES", "LANG"};
    for (auto v : vars) {
        const char* val = getenv(v);
        if (val && *val) return util::startsWith(util::toLower(val), "de");
    }
    return false;
}

void notify(const std::string& msg) { std::cout << "[notification] " << msg << std::endl; }

bool jailbreak(std::string& status)
{
    status = "Desktop preview - normal user permissions";
    return true;
}

std::string assetDir()
{
    if (const char* d = getenv("OWB_ASSETS")) return d;
    return "assets";
}

std::string configDir()
{
    if (const char* d = getenv("OWB_CONFIG_DIR")) return d;
    const char* home = getenv("HOME");
    return std::string(home ? home : ".") + "/.openworld-browser";
}

std::string defaultPkgDir()
{
    if (const char* d = getenv("OWB_PKG_DIR")) return d;
    const char* home = getenv("HOME");
    return std::string(home ? home : ".") + "/.openworld-browser/pkg";
}

namespace {
struct CurlCtx {
    const std::function<bool(const HttpInfo&)>*       onHeader;
    const std::function<bool(const void*, size_t)>*  onData;
    CURL*       curl;
    std::string headers;
    bool        headerDone = false;
    bool        abortedByCallback = false;
};

size_t headerCb(char* buf, size_t size, size_t n, void* user)
{
    CurlCtx* c = (CurlCtx*)user;
    size_t len = size * n;
    std::string line(buf, len);
    if (util::startsWith(line, "HTTP/")) c->headers.clear();
    c->headers += line;
    if (line == "\r\n" || line == "\n") {
        long code = 0;
        curl_easy_getinfo(c->curl, CURLINFO_RESPONSE_CODE, &code);
        if (code >= 300 && code < 400 && !util::headerValue(c->headers, "Location").empty()) return len;
        if (code < 200) return len; // proxy CONNECT reply or 1xx interim response
        HttpInfo info;
        info.status = (int)code;
        std::string cl = util::headerValue(c->headers, "Content-Length");
        info.length = cl.empty() ? -1 : strtoll(cl.c_str(), nullptr, 10);
        info.contentType = util::headerValue(c->headers, "Content-Type");
        info.fileName = util::fileNameFromContentDisposition(util::headerValue(c->headers, "Content-Disposition"));
        info.totalSize = util::totalFromContentRange(util::headerValue(c->headers, "Content-Range"));
        c->headerDone = true;
        if (!(*c->onHeader)(info)) { c->abortedByCallback = true; return 0; }
    }
    return len;
}

size_t writeCb(char* buf, size_t size, size_t n, void* user)
{
    CurlCtx* c = (CurlCtx*)user;
    if (!(*c->onData)(buf, size * n)) { c->abortedByCallback = true; return 0; }
    return size * n;
}
} // namespace

bool httpGet(const std::string& url, int64_t offset, const std::function<bool(const HttpInfo&)>& onHeader,
             const std::function<bool(const void*, size_t)>& onData, std::string& error)
{
    CURL* curl = curl_easy_init();
    if (!curl) { error = "curl init failed"; return false; }
    CurlCtx ctx;
    ctx.onHeader = &onHeader;
    ctx.onData = &onData;
    ctx.curl = curl;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Mozilla/5.0 (PlayStation 4) OpenWorldBrowser/1.0");
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, headerCb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_SUPPRESS_CONNECT_HEADERS, 1L);
    if (offset > 0) curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)offset);
    CURLcode rc = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) {
        if (!ctx.abortedByCallback) error = curl_easy_strerror(rc);
        return false;
    }
    if (!ctx.headerDone) {
        HttpInfo info;
        info.status = 200;
        if (!onHeader(info)) return false;
    }
    return true;
}

} // namespace plat

#endif // !__PS4__
