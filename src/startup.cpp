#include "startup.h"

#include "platform.h"
#include "util.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

namespace startup {

static std::atomic<const char*> g_step{"start"};
static std::atomic<bool> g_done{false};
static std::mutex g_logMutex;
static std::string g_logPath;
static uint64_t g_t0 = 0;

static void writeLog(const std::string& line)
{
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logPath.empty()) return;
    FILE* f = fopen(g_logPath.c_str(), "a");
    if (!f) return;
    fprintf(f, "[%6llu ms] %s\n", (unsigned long long)(plat::ticksMs() - g_t0), line.c_str());
    fflush(f);
    fclose(f);
}

void begin()
{
    g_t0 = plat::ticksMs();
    util::mkdirs(plat::configDir());
    g_logPath = util::joinPath(plat::configDir(), "startup.log");
    if (FILE* f = fopen(g_logPath.c_str(), "w")) {
        fprintf(f, "OpenWorld startup log\n");
        fclose(f);
    }
    std::thread([] {
        const char* reported = nullptr;
        const char* last = nullptr;
        int sameFor = 0;
        while (!g_done.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            const char* cur = g_step.load();
            if (cur != last) { last = cur; sameFor = 0; continue; }
            sameFor += 250;
            if (sameFor >= 8000 && cur != reported && !g_done.load()) {
                // Still busy with the same step after 8 seconds.
                reported = cur;
                std::string msg = std::string("OpenWorld: startup stuck at '") + cur + "'";
                writeLog("WATCHDOG " + msg);
                plat::notify(msg);
            }
        }
    }).detach();
}

void step(const char* name)
{
    g_step.store(name);
    writeLog(name);
}

void fail(const std::string& message)
{
    std::string msg = "OpenWorld error: " + message;
    writeLog(msg);
    plat::notify(msg);
    // Give the system time to show the notification before the app exits.
    std::this_thread::sleep_for(std::chrono::seconds(5));
}

void done()
{
    writeLog("startup complete");
    g_done.store(true);
}

} // namespace startup
