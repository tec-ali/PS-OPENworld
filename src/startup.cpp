#include "startup.h"

#include "platform.h"
#include "util.h"
#include "thread.h"

#include <atomic>
#include <cstdint>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

namespace startup {

static std::mutex g_stepMutex;
static std::string g_step = "start";
static std::atomic<uint64_t> g_seq{0};
static std::atomic<bool> g_done{false};
static std::atomic<bool> g_reported{false};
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
    BigThread::detached([] {
        uint64_t reported = UINT64_MAX, last = UINT64_MAX;
        int sameFor = 0;
        while (!g_done.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            uint64_t cur = g_seq.load();
            if (cur != last) { last = cur; sameFor = 0; continue; }
            sameFor += 250;
            if (sameFor >= 8000 && cur != reported && !g_done.load()) {
                // Still busy with the same step after 8 seconds.
                reported = cur;
                std::string name;
                {
                    std::lock_guard<std::mutex> lock(g_stepMutex);
                    name = g_step;
                }
                std::string msg = "OpenWorld: startup stuck at '" + name + "'";
                writeLog("WATCHDOG " + msg);
                g_reported.store(true);
                plat::notify(msg);
            }
        }
    });
}

void step(const std::string& name)
{
    {
        std::lock_guard<std::mutex> lock(g_stepMutex);
        g_step = name;
    }
    g_seq++;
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

bool active() { return !g_done.load(); }

void done()
{
    uint64_t ms = plat::ticksMs() - g_t0;
    writeLog("startup complete");
    if (g_reported.load())
        plat::notify("OpenWorld: startup finished after " + std::to_string(ms / 1000) + " s");
    g_done.store(true);
}

} // namespace startup
