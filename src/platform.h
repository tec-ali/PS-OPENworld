// Platform abstraction layer.
// The PS4 implementation lives in platform_ps4.cpp (OpenOrbis SDK),
// a desktop implementation for UI development lives in platform_pc.cpp.
#pragma once

#include <cstdint>
#include <functional>
#include <string>

struct SDL_Surface;

enum Button : uint32_t {
    BTN_UP       = 1u << 0,
    BTN_DOWN     = 1u << 1,
    BTN_LEFT     = 1u << 2,
    BTN_RIGHT    = 1u << 3,
    BTN_CROSS    = 1u << 4,
    BTN_CIRCLE   = 1u << 5,
    BTN_SQUARE   = 1u << 6,
    BTN_TRIANGLE = 1u << 7,
    BTN_L1       = 1u << 8,
    BTN_R1       = 1u << 9,
    BTN_L2       = 1u << 10,
    BTN_R2       = 1u << 11,
    BTN_OPTIONS  = 1u << 12,
    BTN_TOUCH    = 1u << 13,
};

struct HttpInfo {
    int         status = 0;
    int64_t     length = -1;      // Content-Length of this response (-1 = unknown)
    int64_t     totalSize = -1;   // full resource size (from Content-Range when resuming)
    std::string contentType;
    std::string fileName;         // from Content-Disposition (may be empty)
};

namespace plat {

bool init();
void shutdown();

// Creates the 1920x1080 frame surface the UI renders into.
SDL_Surface* videoInit(int width, int height);
void videoPresent();
void sleepMs(uint32_t ms);

// Currently held buttons (bitmask of Button).
uint32_t readButtons();

// True when the application should exit (desktop window closed).
bool quitRequested();

// Shows the on-screen keyboard. `frame` must be called regularly while
// the keyboard is visible so the screen keeps updating.
bool textInput(const std::string& title, const std::string& initial, std::string& out,
               bool urlKeyboard, const std::function<void()>& frame);

// Shows a web page in the system web browser dialog (the console's own
// browser engine). Blocks until the user closes it; `frame` keeps the app
// screen updating meanwhile. Returns false (with `error`) if it could not
// be opened.
bool showWebPage(const std::string& url, const std::function<void()>& frame, std::string& error);

// Installs a .pkg file with the console's package installer (the same
// background installer the system uses; progress appears in the PS4
// notifications). Returns false with `error` if it could not be started.
bool installPackage(const std::string& path, const std::string& contentId, const std::string& title, std::string& error);

// True when the console uses Circle as the confirm ("enter") button.
bool systemCircleIsEnter();
// When on, readButtons() reports the Circle button as BTN_CROSS (confirm)
// and the Cross button as BTN_CIRCLE (back).
void setCircleConfirm(bool on);

// True when the console / desktop system language is German.
bool systemLanguageIsGerman();

// System notification (toast in the top-left corner on PS4).
void notify(const std::string& msg);

// Escape the application sandbox (GoldHEN). Returns true when the full
// file system is accessible afterwards.
bool jailbreak(std::string& status);

std::string assetDir();        // read-only bundled files
std::string configDir();       // writable config directory
std::string defaultPkgDir();   // default download target for .pkg files

// Blocking HTTP(S) GET. `offset` > 0 requests a byte range (resume).
// `onHeader` may return false to abort before the body is read,
// `onData` may return false to abort the transfer.
bool httpGet(const std::string& url, int64_t offset,
             const std::function<bool(const HttpInfo&)>& onHeader,
             const std::function<bool(const void*, size_t)>& onData,
             std::string& error);

uint64_t ticksMs();

} // namespace plat
