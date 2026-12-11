// Background download manager. Files are written to "<name>.part" and
// renamed when complete. Interrupted downloads can be resumed when the
// server supports HTTP range requests.
#pragma once

#include "thread.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

enum class DlState { Queued, Connecting, Active, Paused, Done, Failed, Canceled };

struct DownloadItem {
    int         id = 0;
    std::string url;
    std::string name;      // final file name
    std::string path;      // final file path
    DlState     state = DlState::Queued;
    int64_t     total = -1;
    int64_t     done = 0;
    double      speed = 0; // bytes per second (smoothed)
    std::string error;
    uint64_t    startedMs = 0;
    uint64_t    finishedMs = 0;
};

struct DownloadStats {
    int     active = 0, queued = 0, done = 0, failed = 0;
    double  speed = 0;
    int64_t remaining = 0;  // bytes left for active downloads with known size
    bool    hasCurrent = false;
    DownloadItem current;   // first running download
};

class DownloadManager {
public:
    DownloadManager();
    ~DownloadManager();

    void start();
    void stop();

    // Adds a download. `dir` is the target directory; `name` may be empty
    // (taken from the server / URL). Returns the download id.
    int add(const std::string& url, const std::string& dir, const std::string& name = "");

    void pause(int id);
    void resume(int id);
    void cancel(int id);   // stops and deletes the partial file
    void remove(int id);   // removes the entry from the list (file is kept)
    void clearFinished();

    std::vector<DownloadItem> snapshot();
    DownloadStats stats();

    // Number of downloads that finished since the last call (for toasts).
    std::vector<DownloadItem> takeFinishedEvents();

private:
    struct Entry {
        DownloadItem      item;
        std::string       dir;
        bool              nameFromUser = false;
        std::atomic<bool> abort{false};
        bool              pauseRequested = false;
    };

    void worker();
    void run(Entry& e);
    Entry* find(int id);

    std::mutex                          mtx_;
    std::condition_variable             cv_;
    std::vector<std::unique_ptr<Entry>> entries_;
    std::vector<DownloadItem>           finishedEvents_;
    BigThread                           thread_;
    bool                                running_ = false;
    int                                 nextId_ = 1;
};
