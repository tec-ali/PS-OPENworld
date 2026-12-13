// PS4 implementation (OpenOrbis SDK). Requires a jailbroken console with GoldHEN.
#ifdef __PS4__

#include "platform.h"
#include "util.h"
#include "i18n.h"
#include "startup.h"

#include <SDL2/SDL.h>
#include <cstdint>
#include <sys/types.h>

// The PS4 system library prototypes are declared here instead of using the
// OpenOrbis <orbis/...> headers, because several SDK releases ship those
// headers with incomplete (argument-less) declarations.
extern "C" {
int32_t  sceSysmoduleLoadModule(uint16_t id);
int32_t  sceSysmoduleLoadModuleInternal(uint32_t id);
int32_t  sceUserServiceInitialize(void* params);
int32_t  sceUserServiceGetInitialUser(int32_t* userId);
int32_t  scePadInit(void);
int32_t  scePadOpen(int32_t userId, int32_t type, int32_t index, void* param);
int32_t  scePadReadState(int32_t handle, void* data);
int32_t  scePadClose(int32_t handle);
int32_t  sceCommonDialogInitialize(void);
int32_t  sceWebBrowserDialogInitialize(void);
int32_t  sceWebBrowserDialogTerminate(void);
int32_t  sceWebBrowserDialogOpen(const void* param);
int32_t  sceWebBrowserDialogUpdateStatus(void);
int32_t  sceWebBrowserDialogGetResult(void* result);
int32_t  sceSystemServiceParamGetInt(int32_t paramId, int32_t* value);
int32_t  sceSystemServiceHideSplashScreen(void);
int32_t  sceImeDialogInit(const void* param, void* extended);
int32_t  sceImeDialogGetStatus(void);
int32_t  sceImeDialogGetResult(void* result);
int32_t  sceImeDialogTerm(void);
uint64_t sceKernelGetProcessTime(void);
int32_t  sceKernelUsleep(uint32_t usec);
int32_t  sceKernelLoadStartModule(const char* path, size_t argc, const void* argv, uint32_t flags, void* opt, int* res);
int32_t  sceKernelDlsym(int32_t handle, const char* symbol, void** addr);
size_t   sceKernelGetDirectMemorySize(void);
int32_t  sceKernelAllocateDirectMemory(off_t searchStart, off_t searchEnd, size_t len, size_t alignment, int32_t memoryType,
                                       off_t* physAddrOut);
int32_t  sceKernelMapDirectMemory(void** addr, size_t len, int32_t prot, int32_t flags, off_t directMemoryStart,
                                  size_t alignment);
int32_t  sceVideoOutOpen(int32_t userId, int32_t busType, int32_t index, const void* param);
void     sceVideoOutSetBufferAttribute(void* attr, uint32_t pixelFormat, uint32_t tilingMode, uint32_t aspectRatio,
                                       uint32_t width, uint32_t height, uint32_t pitchInPixel);
int32_t  sceVideoOutRegisterBuffers(int32_t handle, int32_t startIndex, void* const* addresses, int32_t bufferNum,
                                    const void* attribute);
int32_t  sceVideoOutSetFlipRate(int32_t handle, int32_t rate);
int32_t  sceVideoOutSubmitFlip(int32_t handle, int32_t bufferIndex, uint32_t flipMode, int64_t flipArg);
int32_t  sceVideoOutIsFlipPending(int32_t handle);
int32_t  sceKernelSendNotificationRequest(int32_t device, void* req, size_t size, int32_t blocking);
int32_t  sceNetInit(void);
int32_t  sceNetPoolCreate(const char* name, int32_t size, int32_t flags);
int32_t  sceSslInit(size_t poolSize);
int32_t  sceHttpInit(int32_t netId, int32_t sslId, size_t poolSize);
int32_t  sceHttpCreateTemplate(int32_t ctx, const char* userAgent, int32_t httpVer, int32_t autoProxy);
int32_t  sceHttpDeleteTemplate(int32_t tpl);
int32_t  sceHttpsSetSslCallback(int32_t id, int32_t (*cb)(int32_t, uint32_t, void* const*, int32_t, void*), void* arg);
int32_t  sceHttpsDisableOption(int32_t id, uint32_t flags);
int32_t  sceHttpSetConnectTimeOut(int32_t id, uint32_t usec);
int32_t  sceHttpCreateConnectionWithURL(int32_t tpl, const char* url, bool keepAlive);
int32_t  sceHttpDeleteConnection(int32_t conn);
int32_t  sceHttpCreateRequestWithURL(int32_t conn, int32_t method, const char* url, uint64_t contentLength);
int32_t  sceHttpDeleteRequest(int32_t req);
int32_t  sceHttpAddRequestHeader(int32_t id, const char* name, const char* value, int32_t mode);
int32_t  sceHttpSendRequest(int32_t req, const void* data, size_t size);
int32_t  sceHttpGetStatusCode(int32_t req, int32_t* status);
int32_t  sceHttpGetAllResponseHeaders(int32_t req, char** header, size_t* size);
int32_t  sceHttpGetResponseContentLength(int32_t req, int32_t* type, uint64_t* length);
int32_t  sceHttpReadData(int32_t req, void* data, uint32_t size);
}

enum : uint32_t {
    SYSMODULE_INTERNAL_NET           = 0x8000001C,
    SYSMODULE_INTERNAL_HTTP          = 0x8000000A,
    SYSMODULE_INTERNAL_SSL           = 0x8000000B,
    SYSMODULE_INTERNAL_COMMON_DIALOG = 0x80000018,
    SYSMODULE_IME_DIALOG             = 0x0096,
};

enum : uint32_t {
    PAD_L3 = 0x0002, PAD_R3 = 0x0004, PAD_OPTIONS = 0x0008, PAD_UP = 0x0010, PAD_RIGHT = 0x0020,
    PAD_DOWN = 0x0040, PAD_LEFT = 0x0080, PAD_L2 = 0x0100, PAD_R2 = 0x0200, PAD_L1 = 0x0400,
    PAD_R1 = 0x0800, PAD_TRIANGLE = 0x1000, PAD_CIRCLE = 0x2000, PAD_CROSS = 0x4000,
    PAD_SQUARE = 0x8000, PAD_TOUCH_PAD = 0x100000,
};

struct PadData {
    uint32_t buttons;
    uint8_t  lx, ly, rx, ry;
    uint8_t  l2, r2;
    uint16_t padding;
    float    orientation[4];
    float    acceleration[3];
    float    angularVelocity[3];
    uint8_t  touch[24];
    uint8_t  connected;
    uint64_t timestamp;
    uint8_t  ext[16];
    uint8_t  count;
    uint8_t  unknown[15];
    uint8_t  reserve[64]; // safety margin
};

struct ImeDialogSetting {
    int32_t        userId;
    int32_t        type;
    uint64_t       supportedLanguages;
    int32_t        enterLabel;
    int32_t        inputMethod;
    void*          filter;
    uint32_t       option;
    uint32_t       maxTextLength;
    uint16_t*      inputTextBuffer;
    float          posx;
    float          posy;
    int32_t        horizontalAlignment;
    int32_t        verticalAlignment;
    const uint16_t* placeholder;
    const uint16_t* title;
    int8_t         reserved[16];
};

struct DialogResult {
    int32_t endstatus;
    int8_t  reserved[12];
};

struct NotificationRequest {
    int32_t       type;
    int32_t       reqId;
    int32_t       priority;
    int32_t       msgId;
    int32_t       targetId;
    int32_t       userId;
    int32_t       unk1;
    int32_t       unk2;
    int32_t       appId;
    int32_t       errorNum;
    int32_t       unk3;
    unsigned char useIconImageUri;
    char          message[1024];
    char          iconUri[1024];
    char          unk[1024];
};

enum { IME_TYPE_DEFAULT = 0, IME_TYPE_URL = 2 };
enum { IME_ENTER_DEFAULT = 0, IME_ENTER_GO = 3 };
enum { DIALOG_STATUS_RUNNING = 1 };
enum { DIALOG_RESULT_OK = 0 };
enum { HTTP_METHOD_GET = 0, HTTP_VERSION_1_1 = 2, HTTP_CONTENTLEN_EXIST = 0 };

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// GoldHEN SDK syscall (syscall 500). Based on the MIT licensed GoldHEN
// Plugins SDK (https://github.com/GoldHEN/GoldHEN_Plugins_SDK).
// ---------------------------------------------------------------------------
extern "C" {
int* __error(void);
long ps4_syscall(long num, ...);
}

__asm__(
    ".intel_syntax noprefix\n"
    ".global ps4_syscall\n"
    "ps4_syscall:\n"
    "  mov rax, 0\n"
    "  mov r10, rcx\n"
    "  syscall\n"
    "  jb ps4_syscall_err\n"
    "  ret\n"
    "ps4_syscall_err:\n"
    "  push rax\n"
    "  call __error\n"
    "  pop rcx\n"
    "  mov [rax], ecx\n"
    "  mov rax, -1\n"
    "  mov rdx, -1\n"
    "  ret\n"
    ".att_syntax prefix\n");

struct jailbreak_backup {
    uint32_t cr_uid;
    uint32_t cr_ruid;
    uint32_t cr_rgid;
    uint32_t cr_groups;
    uint64_t cr_paid;
    uint64_t cr_caps[2];
    void*    cr_prison;
    void*    fd_cdir;
    void*    fd_jdir;
    void*    fd_rdir;
};

#define GOLDHEN_SDK_CMD_VERSION   0
#define GOLDHEN_SDK_CMD_JAILBREAK 2

static long goldhenCmd(uint64_t cmd, void* data) { return ps4_syscall(500, cmd, data); }

// ---------------------------------------------------------------------------

static const int SCREEN_W = 1920, SCREEN_H = 1080;

static int32_t     g_userId = -1;
static int32_t     g_pad = -1;
// Video output goes straight through sceVideoOut (like the OpenOrbis
// samples): the app draws into an off-screen surface which is copied into
// one of two display buffers and flipped.
struct VideoOutAttr {
    int32_t format, tmode, aspect;
    uint32_t width, height, pixelPitch;
    uint64_t reserved[2];
};
static int32_t      g_video = -1;
static void*        g_fb[2] = {nullptr, nullptr};
static int          g_fbIndex = 0;
static int64_t      g_flipArg = 0;
static SDL_Surface* g_surface = nullptr;
static int         g_httpCtx = -1;
static jailbreak_backup g_jb;

// ---------------------------------------------------------------------------
// Thread-safe malloc.
//
// The toolchain links musl's malloc statically, but threads are created by
// Sony's libkernel pthread_create. musl only takes its heap lock when its
// own pthread_create has counted a second thread (libc.threads_minus_1), so
// without this every malloc/free from two threads at once corrupts the heap -
// which crashed the app (CE-34878-0) as soon as a page was loading in the
// background. We set the counter before any thread exists, and supply the
// wait function musl uses when the lock is busy (the toolchain's one is an
// empty stub, which would make it spin at full speed).
extern "C" {
extern char __libc[];   // musl: struct __libc { int can_do_threads, threaded, secure; volatile int threads_minus_1; ... }
void __wait(volatile int* addr, volatile int* waiters, int val, int priv);
}

extern "C" void __wait(volatile int* addr, volatile int* /*waiters*/, int val, int /*priv*/)
{
    for (int i = 0; i < 100 && *addr == val; i++) __builtin_ia32_pause();
    while (*addr == val) sceKernelUsleep(20);
}

static void enableHeapLocking() { reinterpret_cast<volatile int*>(__libc)[3] = 1; }
__attribute__((constructor)) static void enableHeapLockingEarly() { enableHeapLocking(); }

static bool heapLockingEnabled() { return reinterpret_cast<volatile int*>(__libc)[3] != 0; }

static int32_t sslCallback(int32_t, uint32_t, void* const*, int32_t, void*) { return 0; }

namespace plat {

uint64_t ticksMs() { return sceKernelGetProcessTime() / 1000; }

bool init()
{
    enableHeapLocking();
    startup::step(heapLockingEnabled() ? "heap locking on" : "heap locking OFF");
    startup::step("load system modules");
    sceSysmoduleLoadModuleInternal(SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(SYSMODULE_INTERNAL_HTTP);
    sceSysmoduleLoadModuleInternal(SYSMODULE_INTERNAL_SSL);
    sceSysmoduleLoadModuleInternal(SYSMODULE_INTERNAL_COMMON_DIALOG);
    sceSysmoduleLoadModule(SYSMODULE_IME_DIALOG);

    startup::step("user service / controller");
    sceUserServiceInitialize(nullptr);
    sceUserServiceGetInitialUser(&g_userId);
    scePadInit();
    g_pad = scePadOpen(g_userId, 0, 0, nullptr);
    startup::step("common dialog");
    sceCommonDialogInitialize();

    startup::step("network / http");
    sceNetInit();
    int netId = sceNetPoolCreate("owbNet", 1024 * 1024, 0);
    int sslId = sceSslInit(2 * 1024 * 1024);
    if (netId >= 0 && sslId >= 0) g_httpCtx = sceHttpInit(netId, sslId, 2 * 1024 * 1024);
    return true;
}

void shutdown()
{
    if (g_pad >= 0) scePadClose(g_pad);
    if (g_surface) SDL_FreeSurface(g_surface);
    g_surface = nullptr;
}

SDL_Surface* videoInit(int w, int h)
{
    g_video = sceVideoOutOpen(0xFF /* main user */, 0 /* main bus */, 0, nullptr);
    if (g_video < 0) {
        SDL_SetError("sceVideoOutOpen failed (0x%08X)", (unsigned)g_video);
        return nullptr;
    }
    const size_t fbSize = (size_t)w * h * 4;
    const size_t align = 0x200000;
    size_t total = (fbSize * 2 + align - 1) / align * align;
    off_t phys = 0;
    int rc = sceKernelAllocateDirectMemory(0, (off_t)sceKernelGetDirectMemorySize(), total, align, 3, &phys);
    if (rc < 0) {
        SDL_SetError("sceKernelAllocateDirectMemory failed (0x%08X)", (unsigned)rc);
        return nullptr;
    }
    void* mem = nullptr;
    rc = sceKernelMapDirectMemory(&mem, total, 0x33, 0, phys, align);
    if (rc < 0) {
        SDL_SetError("sceKernelMapDirectMemory failed (0x%08X)", (unsigned)rc);
        return nullptr;
    }
    g_fb[0] = mem;
    g_fb[1] = (uint8_t*)mem + fbSize;
    memset(mem, 0, fbSize * 2);

    VideoOutAttr attr;
    memset(&attr, 0, sizeof(attr));
    // A8R8G8B8 sRGB, linear tiling, 16:9
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, (uint32_t)w, (uint32_t)h, (uint32_t)w);
    rc = sceVideoOutRegisterBuffers(g_video, 0, g_fb, 2, &attr);
    if (rc != 0) {
        SDL_SetError("sceVideoOutRegisterBuffers failed (0x%08X)", (unsigned)rc);
        return nullptr;
    }
    sceVideoOutSetFlipRate(g_video, 0);

    // Off-screen surface the UI draws into (same pixel layout as the display buffers).
    g_surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    return g_surface;
}

void videoPresent()
{
    if (g_video < 0 || !g_surface) return;
    // Wait until the buffer we are about to overwrite is no longer queued.
    for (int i = 0; i < 100 && sceVideoOutIsFlipPending(g_video) > 0; i++) sceKernelUsleep(1000);
    int idx = g_fbIndex;
    const uint8_t* src = (const uint8_t*)g_surface->pixels;
    uint8_t* dst = (uint8_t*)g_fb[idx];
    const size_t rowBytes = (size_t)g_surface->w * 4;
    if ((size_t)g_surface->pitch == rowBytes) {
        memcpy(dst, src, rowBytes * g_surface->h);
    } else {
        for (int y = 0; y < g_surface->h; y++) memcpy(dst + rowBytes * y, src + (size_t)g_surface->pitch * y, rowBytes);
    }
    int rc = sceVideoOutSubmitFlip(g_video, idx, 1 /* vsync */, ++g_flipArg);
    static bool reported = false;
    if (rc < 0 && !reported) {
        reported = true;
        char msg[96];
        snprintf(msg, sizeof(msg), "OpenWorld: screen flip failed (0x%08X)", (unsigned)rc);
        notify(msg);
    }
    g_fbIndex = 1 - idx;
    // The system keeps showing the splash image (pic1) on top of the app
    // until it is hidden explicitly.
    static bool splashHidden = false;
    if (!splashHidden) {
        splashHidden = true;
        sceSystemServiceHideSplashScreen();
    }
}

void sleepMs(uint32_t ms) { sceKernelUsleep(ms * 1000); }


static bool g_circleConfirm = false; // Circle confirms (console setting)

uint32_t readButtons()
{
    if (g_pad < 0) return 0;
    PadData d;
    memset(&d, 0, sizeof(d));
    if (scePadReadState(g_pad, &d) < 0) return 0;
    uint32_t b = d.buttons, out = 0;
    if (b & PAD_UP) out |= BTN_UP;
    if (b & PAD_DOWN) out |= BTN_DOWN;
    if (b & PAD_LEFT) out |= BTN_LEFT;
    if (b & PAD_RIGHT) out |= BTN_RIGHT;
    if (b & PAD_CROSS) out |= g_circleConfirm ? BTN_CIRCLE : BTN_CROSS;
    if (b & PAD_CIRCLE) out |= g_circleConfirm ? BTN_CROSS : BTN_CIRCLE;
    if (b & PAD_SQUARE) out |= BTN_SQUARE;
    if (b & PAD_TRIANGLE) out |= BTN_TRIANGLE;
    if (b & PAD_L1) out |= BTN_L1;
    if (b & PAD_R1) out |= BTN_R1;
    if (b & PAD_L2) out |= BTN_L2;
    if (b & PAD_R2) out |= BTN_R2;
    if (b & PAD_OPTIONS) out |= BTN_OPTIONS;
    if (b & PAD_TOUCH_PAD) out |= BTN_TOUCH;
    // Left stick acts as a d-pad.
    if (d.ly < 40) out |= BTN_UP;
    if (d.ly > 215) out |= BTN_DOWN;
    if (d.lx < 40) out |= BTN_LEFT;
    if (d.lx > 215) out |= BTN_RIGHT;
    return out;
}

bool quitRequested() { return false; }

static std::vector<uint16_t> toUtf16(const std::string& s)
{
    std::vector<uint16_t> out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = (unsigned char)s[i];
        uint32_t cp = c;
        int extra = 0;
        if (c >= 0xF0) { cp = c & 0x07; extra = 3; }
        else if (c >= 0xE0) { cp = c & 0x0F; extra = 2; }
        else if (c >= 0xC0) { cp = c & 0x1F; extra = 1; }
        for (int k = 1; k <= extra && i + k < s.size(); k++) cp = (cp << 6) | (s[i + k] & 0x3F);
        i += extra + 1;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            out.push_back((uint16_t)(0xD800 + (cp >> 10)));
            out.push_back((uint16_t)(0xDC00 + (cp & 0x3FF)));
        } else {
            out.push_back((uint16_t)cp);
        }
    }
    out.push_back(0);
    return out;
}

static std::string fromUtf16(const uint16_t* s)
{
    std::string out;
    for (size_t i = 0; s[i]; i++) {
        uint32_t cp = s[i];
        if (cp >= 0xD800 && cp < 0xDC00 && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (s[i + 1] - 0xDC00);
            i++;
        }
        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) {
            out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F));
        } else {
            out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F));
            out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F));
        }
    }
    return out;
}

bool textInput(const std::string& title, const std::string& initial, std::string& out, bool urlKeyboard,
               const std::function<void()>& frame)
{
    static uint16_t buffer[1024];
    std::vector<uint16_t> init = toUtf16(initial);
    memset(buffer, 0, sizeof(buffer));
    for (size_t i = 0; i < init.size() && i < 1023; i++) buffer[i] = init[i];
    std::vector<uint16_t> wtitle = toUtf16(title);

    ImeDialogSetting p;
    memset(&p, 0, sizeof(p));
    p.userId = g_userId;
    p.type = urlKeyboard ? IME_TYPE_URL : IME_TYPE_DEFAULT;
    p.enterLabel = urlKeyboard ? IME_ENTER_GO : IME_ENTER_DEFAULT;
    p.maxTextLength = 1000;
    p.inputTextBuffer = buffer;
    p.posx = SCREEN_W / 2.0f;
    p.posy = SCREEN_H / 2.0f;
    p.horizontalAlignment = 1; // center
    p.verticalAlignment = 1;   // center
    p.title = wtitle.data();

    if (sceImeDialogInit(&p, nullptr) < 0) return false;
    while (sceImeDialogGetStatus() == DIALOG_STATUS_RUNNING) frame();

    DialogResult res;
    memset(&res, 0, sizeof(res));
    sceImeDialogGetResult(&res);
    sceImeDialogTerm();
    if (res.endstatus != DIALOG_RESULT_OK) return false;
    out = fromUtf16(buffer);
    return true;
}

// --- System web browser dialog --------------------------------------------
// Parameter layout of SceWebBrowserDialogParam (328 bytes). `mode` must be
// set (1 = default full-screen browser), otherwise the dialog rejects the
// parameter block with SCE_COMMON_DIALOG_ERROR_PARAM_INVALID.
struct CommonDialogBaseParam {
    size_t   size;
    uint8_t  reserved[36];
    uint32_t magic;
} __attribute__((aligned(8)));

struct WebBrowserDialogParam {
    CommonDialogBaseParam base;   // 0
    size_t      size;             // 48
    int32_t     mode;             // 56
    int32_t     userId;           // 60
    const char* url;              // 64
    void*       callbackInitParam;// 72
    uint16_t    width, height, positionX, positionY; // 80
    uint32_t    parts;            // 88
    uint16_t    headerWidth, headerPositionX, headerPositionY, pad0; // 92
    uint32_t    control;          // 100
    void*       imeParam;         // 104
    void*       webViewParam;     // 112
    uint32_t    animation;        // 120
    uint8_t     reserved[202];    // 124
    uint16_t    tail;             // 326
};
static_assert(sizeof(CommonDialogBaseParam) == 48, "base param size");
static_assert(sizeof(WebBrowserDialogParam) == 328, "web browser dialog param size");

struct WebBrowserDialogResult {
    int32_t result;
    char    reserved[32];
};

enum { CD_STATUS_NONE = 0, CD_STATUS_INITIALIZED = 1, CD_STATUS_RUNNING = 2, CD_STATUS_FINISHED = 3 };
static const uint32_t COMMON_DIALOG_MAGIC = 0xC0D1A109;
static const uint16_t SYSMODULE_WEB_BROWSER_DIALOG = 0x00AB;

bool showWebPage(const std::string& url, const std::function<void()>& frame, std::string& error)
{
    char msg[96];
    static bool moduleLoaded = false;
    if (!moduleLoaded) {
        int rc = sceSysmoduleLoadModule(SYSMODULE_WEB_BROWSER_DIALOG);
        if (rc < 0) {
            snprintf(msg, sizeof(msg), "Web view module error 0x%08X", (unsigned)rc);
            error = msg;
            return false;
        }
        moduleLoaded = true;
    }
    startup::crumb("web view init");
    sceWebBrowserDialogInitialize(); // may report "already initialised"

    WebBrowserDialogParam p;
    memset(&p, 0, sizeof(p));
    p.base.size = sizeof(p.base);
    p.base.magic = (uint32_t)(COMMON_DIALOG_MAGIC + (uint64_t)(uintptr_t)&p);
    p.size = sizeof(p);
    p.mode = 1;
    p.userId = g_userId;
    p.url = url.c_str();

    startup::crumb("web view open " + util::urlHost(url));
    int rc = sceWebBrowserDialogOpen(&p);
    if (rc < 0) {
        snprintf(msg, sizeof(msg), "Web view error 0x%08X", (unsigned)rc);
        error = msg;
        sceWebBrowserDialogTerminate();
        return false;
    }

    startup::crumb("web view running");
    uint64_t opened = ticksMs();
    bool sawRunning = false;
    for (;;) {
        int st = sceWebBrowserDialogUpdateStatus();
        if (st == CD_STATUS_RUNNING) sawRunning = true;
        if (st == CD_STATUS_FINISHED || st == CD_STATUS_NONE || st < 0) break;
        // Never got going: don't keep the app blocked.
        if (!sawRunning && ticksMs() - opened > 15000) break;
        frame();
    }
    WebBrowserDialogResult res;
    memset(&res, 0, sizeof(res));
    sceWebBrowserDialogGetResult(&res);
    sceWebBrowserDialogTerminate();
    startup::crumb("web view closed");
    return true;
}

// --- Package installation (background file transfer service) ---------------
// Layout from flatz's bgft.h (used by the remote package installer).
struct BgftInitParams {
    void*  heap;
    size_t heapSize;
};
struct BgftDownloadParam {
    int32_t     userId;
    int32_t     entitlementType;
    const char* id;
    const char* contentUrl;
    const char* contentExUrl;
    const char* contentName;
    const char* iconPath;
    const char* skuId;
    int32_t     option;
    const char* playgoScenarioId;
    const char* releaseDate;
    const char* packageType;
    const char* packageSubType;
    uint64_t    packageSize;
};
struct BgftDownloadParamEx {
    BgftDownloadParam params;
    uint32_t          slot;
};

// The installer libraries are loaded at run time (not linked), so the app
// still starts on consoles or setups where they are not available.
static int loadSystemModule(const char* name)
{
    std::string path = std::string("/system/common/lib/") + name;
    int res = 0;
    return (int)sceKernelLoadStartModule(path.c_str(), 0, nullptr, 0, nullptr, &res);
}

template <typename F>
static bool findSymbol(int handle, const char* name, F& fn)
{
    void* addr = nullptr;
    if (handle < 0 || sceKernelDlsym(handle, name, &addr) != 0 || !addr) return false;
    fn = reinterpret_cast<F>(addr);
    return true;
}

bool installPackage(const std::string& path, const std::string& contentId, const std::string& title, std::string& error)
{
    char msg[128];
    using InitFn = int32_t (*)(BgftInitParams*);
    using RegisterFn = int32_t (*)(BgftDownloadParamEx*, int32_t*);
    using StartFn = int32_t (*)(int32_t);
    using AppInstInitFn = int32_t (*)(void);
    static InitFn bgftInit = nullptr;
    static RegisterFn bgftRegister = nullptr;
    static StartFn bgftStart = nullptr;
    static bool ready = false;

    if (!ready) {
        startup::crumb("installer: load modules");
        sceSysmoduleLoadModuleInternal(0x80000014); // libSceAppInstUtil
        sceSysmoduleLoadModuleInternal(0x8000002A); // libSceBgft
        int appInst = loadSystemModule("libSceAppInstUtil.sprx");
        int bgft = loadSystemModule("libSceBgft.sprx");
        AppInstInitFn appInstInit = nullptr;
        if (!findSymbol(bgft, "sceBgftServiceIntInit", bgftInit) ||
            !findSymbol(bgft, "sceBgftServiceIntDownloadRegisterTaskByStorageEx", bgftRegister) ||
            !findSymbol(bgft, "sceBgftServiceDownloadStartTask", bgftStart)) {
            snprintf(msg, sizeof(msg), "Package installer not available (0x%08X)", (unsigned)bgft);
            error = msg;
            return false;
        }
        if (findSymbol(appInst, "sceAppInstUtilInitialize", appInstInit)) appInstInit();
        static BgftInitParams init;
        init.heapSize = 1024 * 1024;
        init.heap = malloc(init.heapSize);
        memset(init.heap, 0, init.heapSize);
        startup::crumb("installer: init");
        int rc = bgftInit(&init);
        if (rc < 0 && rc != (int)0x80990001 /* already initialised */) {
            snprintf(msg, sizeof(msg), "Package installer error 0x%08X", (unsigned)rc);
            error = msg;
            return false;
        }
        ready = true;
    }

    BgftDownloadParamEx p;
    memset(&p, 0, sizeof(p));
    p.params.userId = g_userId;
    p.params.entitlementType = 5;
    p.params.id = contentId.c_str();
    p.params.contentUrl = path.c_str();
    p.params.contentName = title.c_str();
    p.params.iconPath = "";
    p.params.playgoScenarioId = "0";
    p.params.option = 0x10000; // disable CDN query parameters
    p.params.packageType = "PS4GD";
    p.params.packageSubType = "";
    p.params.packageSize = (uint64_t)util::fileSize(path);
    p.slot = 0;

    startup::crumb("installer: register task");
    int32_t task = -1;
    int rc = bgftRegister(&p, &task);
    if (rc == (int)0x80990088) {
        error = T("This version is already installed");
        return false;
    }
    if (rc < 0) {
        snprintf(msg, sizeof(msg), "Package installer error 0x%08X", (unsigned)rc);
        error = msg;
        return false;
    }
    startup::crumb("installer: start task");
    rc = bgftStart(task);
    if (rc < 0) {
        snprintf(msg, sizeof(msg), "Package installer error 0x%08X", (unsigned)rc);
        error = msg;
        return false;
    }
    return true;
}

bool systemCircleIsEnter()
{
    int32_t v = -1;
    // SCE_SYSTEM_SERVICE_PARAM_ID_ENTER_BUTTON_ASSIGN = 1000; 0 = Circle, 1 = Cross
    return sceSystemServiceParamGetInt(1000, &v) == 0 && v == 0;
}

void setCircleConfirm(bool on) { g_circleConfirm = on; }

bool systemLanguageIsGerman()
{
    int32_t lang = -1;
    // SCE_SYSTEM_SERVICE_PARAM_ID_LANG = 1, SCE_SYSTEM_PARAM_LANG_GERMAN = 4
    return sceSystemServiceParamGetInt(1, &lang) == 0 && lang == 4;
}

void notify(const std::string& msg)
{
    NotificationRequest req;
    memset(&req, 0, sizeof(req));
    req.type = 0; // NotificationRequest
    req.targetId = -1;
    req.useIconImageUri = 1;
    strncpy(req.message, msg.c_str(), sizeof(req.message) - 1);
    strncpy(req.iconUri, "cxml://psnotification/tex_icon_system", sizeof(req.iconUri) - 1);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

bool jailbreak(std::string& status)
{
    long ver = goldhenCmd(GOLDHEN_SDK_CMD_VERSION, nullptr);
    if (ver == -1) {
        status = "GoldHEN not detected - running sandboxed";
        return false;
    }
    memset(&g_jb, 0, sizeof(g_jb));
    if (goldhenCmd(GOLDHEN_SDK_CMD_JAILBREAK, &g_jb) != 0) {
        status = "GoldHEN jailbreak call failed";
        return false;
    }
    DIR* d = opendir("/system");
    if (!d) {
        status = "Jailbreak applied, but /system is not readable";
        return false;
    }
    closedir(d);
    char buf[64];
    snprintf(buf, sizeof(buf), "Full access via GoldHEN SDK %lx.%02lx", (ver >> 8) & 0xFF, ver & 0xFF);
    status = buf;
    return true;
}

std::string assetDir() { return "/app0/assets"; }
std::string configDir() { return "/data/OpenWorldBrowser"; }
std::string defaultPkgDir() { return "/data/pkg"; }

bool httpGet(const std::string& url, int64_t offset, const std::function<bool(const HttpInfo&)>& onHeader,
             const std::function<bool(const void*, size_t)>& onData, std::string& error)
{
    if (g_httpCtx < 0) { error = T("Network library not initialised"); return false; }
    char msg[96];
    bool ok = false;
    int tpl = -1, conn = -1, req = -1;
    std::vector<uint8_t> buf;

    std::string host = util::urlHost(url);
    startup::crumb("http template " + host);
    tpl = sceHttpCreateTemplate(g_httpCtx, "Mozilla/5.0 (PlayStation 4) OpenWorldBrowser/1.0",
                                HTTP_VERSION_1_1, 1);
    if (tpl < 0) { snprintf(msg, sizeof(msg), "HTTP template error 0x%08X", tpl); error = msg; return false; }
    sceHttpsSetSslCallback(tpl, sslCallback, nullptr);
    sceHttpsDisableOption(tpl, 0x01 /* server certificate verification */);
    sceHttpSetConnectTimeOut(tpl, 20 * 1000 * 1000);

    do {
        startup::crumb("http connection " + host);
        conn = sceHttpCreateConnectionWithURL(tpl, url.c_str(), true);
        if (conn < 0) { snprintf(msg, sizeof(msg), "%s (0x%08X)", T("Invalid address"), conn); error = msg; break; }
        req = sceHttpCreateRequestWithURL(conn, HTTP_METHOD_GET, url.c_str(), 0);
        if (req < 0) { snprintf(msg, sizeof(msg), "Request error 0x%08X", req); error = msg; break; }
        if (offset > 0) {
            char range[64];
            snprintf(range, sizeof(range), "bytes=%lld-", (long long)offset);
            sceHttpAddRequestHeader(req, "Range", range, 0);
        }
        startup::crumb("http send request " + host);
        int rc = sceHttpSendRequest(req, nullptr, 0);
        if (rc < 0) { snprintf(msg, sizeof(msg), "%s (0x%08X)", T("Could not connect"), rc); error = msg; break; }

        startup::crumb("http read headers " + host);
        HttpInfo info;
        int32_t status = 0;
        sceHttpGetStatusCode(req, &status);
        info.status = status;

        char* hdr = nullptr;
        size_t hdrSize = 0;
        std::string headers;
        if (sceHttpGetAllResponseHeaders(req, &hdr, &hdrSize) >= 0 && hdr) headers.assign(hdr, hdrSize);
        info.contentType = util::headerValue(headers, "Content-Type");
        info.fileName = util::fileNameFromContentDisposition(util::headerValue(headers, "Content-Disposition"));
        info.totalSize = util::totalFromContentRange(util::headerValue(headers, "Content-Range"));

        int32_t lenType = 0;
        uint64_t len = 0;
        if (sceHttpGetResponseContentLength(req, &lenType, &len) >= 0 && lenType == HTTP_CONTENTLEN_EXIST)
            info.length = (int64_t)len;

        if (!onHeader(info)) break;

        startup::crumb("http read data " + host);
        buf.resize(256 * 1024);
        bool aborted = false;
        for (;;) {
            int n = sceHttpReadData(req, buf.data(), (uint32_t)buf.size());
            if (n < 0) { snprintf(msg, sizeof(msg), "%s (0x%08X)", T("Connection lost"), n); error = msg; aborted = true; break; }
            if (n == 0) break;
            if (!onData(buf.data(), (size_t)n)) { aborted = true; break; }
        }
        ok = !aborted;
    } while (false);

    startup::crumb("http close " + host);
    if (req >= 0) sceHttpDeleteRequest(req);
    if (conn >= 0) sceHttpDeleteConnection(conn);
    if (tpl >= 0) sceHttpDeleteTemplate(tpl);
    return ok;
}

} // namespace plat

#endif // __PS4__
