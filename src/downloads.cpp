#include "downloads.h"
#include "platform.h"
#include "util.h"
#include "i18n.h"

#include <cstdio>
#include <cstdlib>

DownloadManager::DownloadManager() {}

DownloadManager::~DownloadManager() { stop(); }

void DownloadManager::start()
{
    std::lock_guard<std::mutex> lk(mtx_);
    if (running_) return;
    running_ = true;
    thread_ = std::thread(&DownloadManager::worker, this);
}

void DownloadManager::stop()
{
    {
        std::lock_guard<std::mutex> lk(mtx_);
        if (!running_) return;
        running_ = false;
        for (auto& e : entries_) {
            if (e->item.state == DlState::Active || e->item.state == DlState::Connecting) {
                e->pauseRequested = true;
                e->abort = true;
            }
        }
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
}

DownloadManager::Entry* DownloadManager::find(int id)
{
    for (auto& e : entries_)
        if (e->item.id == id) return e.get();
    return nullptr;
}

int DownloadManager::add(const std::string& url, const std::string& dir, const std::string& name)
{
    std::unique_ptr<Entry> e(new Entry());
    std::string fname = name.empty() ? util::fileNameFromUrl(url) : name;
    fname = util::sanitizeFileName(fname);
    util::mkdirs(dir);
    {
        std::lock_guard<std::mutex> lk(mtx_);
        e->item.id = nextId_++;
        e->item.url = url;
        e->item.name = fname;
        e->item.path = util::uniquePath(util::joinPath(dir, fname));
        size_t s = e->item.path.rfind('/');
        e->item.name = s == std::string::npos ? e->item.path : e->item.path.substr(s + 1);
        e->dir = dir;
        e->nameFromUser = !name.empty();
        entries_.push_back(std::move(e));
    }
    cv_.notify_all();
    return nextId_ - 1;
}

void DownloadManager::pause(int id)
{
    std::lock_guard<std::mutex> lk(mtx_);
    Entry* e = find(id);
    if (!e) return;
    if (e->item.state == DlState::Queued) e->item.state = DlState::Paused;
    else if (e->item.state == DlState::Active || e->item.state == DlState::Connecting) {
        e->pauseRequested = true;
        e->abort = true;
    }
}

void DownloadManager::resume(int id)
{
    {
        std::lock_guard<std::mutex> lk(mtx_);
        Entry* e = find(id);
        if (!e) return;
        if (e->item.state == DlState::Paused || e->item.state == DlState::Failed) {
            e->item.state = DlState::Queued;
            e->item.error.clear();
            e->item.speed = 0;
        }
    }
    cv_.notify_all();
}

void DownloadManager::cancel(int id)
{
    std::lock_guard<std::mutex> lk(mtx_);
    Entry* e = find(id);
    if (!e) return;
    if (e->item.state == DlState::Active || e->item.state == DlState::Connecting) {
        e->pauseRequested = false;
        e->abort = true;
    } else if (e->item.state != DlState::Done) {
        ::remove((e->item.path + ".part").c_str());
        e->item.state = DlState::Canceled;
        e->item.speed = 0;
    }
}

void DownloadManager::remove(int id)
{
    std::lock_guard<std::mutex> lk(mtx_);
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        DlState s = (*it)->item.state;
        if ((*it)->item.id == id && s != DlState::Active && s != DlState::Connecting) {
            entries_.erase(it);
            return;
        }
    }
}

void DownloadManager::clearFinished()
{
    std::lock_guard<std::mutex> lk(mtx_);
    for (auto it = entries_.begin(); it != entries_.end();) {
        DlState s = (*it)->item.state;
        if (s == DlState::Done || s == DlState::Canceled) it = entries_.erase(it);
        else ++it;
    }
}

std::vector<DownloadItem> DownloadManager::snapshot()
{
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<DownloadItem> v;
    v.reserve(entries_.size());
    for (auto& e : entries_) v.push_back(e->item);
    return v;
}

DownloadStats DownloadManager::stats()
{
    std::lock_guard<std::mutex> lk(mtx_);
    DownloadStats s;
    for (auto& e : entries_) {
        const DownloadItem& it = e->item;
        switch (it.state) {
        case DlState::Active:
        case DlState::Connecting:
            s.active++;
            s.speed += it.speed;
            if (it.total > 0) s.remaining += it.total - it.done;
            if (!s.hasCurrent) { s.hasCurrent = true; s.current = it; }
            break;
        case DlState::Queued: s.queued++; break;
        case DlState::Done: s.done++; break;
        case DlState::Failed: s.failed++; break;
        default: break;
        }
    }
    return s;
}

std::vector<DownloadItem> DownloadManager::takeFinishedEvents()
{
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<DownloadItem> v;
    v.swap(finishedEvents_);
    return v;
}

void DownloadManager::worker()
{
    std::unique_lock<std::mutex> lk(mtx_);
    while (running_) {
        Entry* next = nullptr;
        for (auto& e : entries_) {
            if (e->item.state == DlState::Queued) { next = e.get(); break; }
        }
        if (!next) {
            cv_.wait(lk);
            continue;
        }
        next->item.state = DlState::Connecting;
        next->item.startedMs = plat::ticksMs();
        next->abort = false;
        next->pauseRequested = false;
        lk.unlock();
        run(*next);
        lk.lock();
        // `entries_` may only shrink for non-active entries, so `next` stays valid here.
    }
}

void DownloadManager::run(Entry& e)
{
    std::string url, path;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        url = e.item.url;
        path = e.item.path;
    }
    std::string part = path + ".part";
    int64_t offset = util::fileSize(part);
    if (offset < 0) offset = 0;

    FILE* fp = nullptr;
    char* fbuf = (char*)malloc(1 << 20);
    int64_t done = offset;
    int64_t total = -1;
    uint64_t lastMs = plat::ticksMs();
    int64_t lastBytes = done;
    double speed = 0;
    std::string writeError;

    auto onHeader = [&](const HttpInfo& info) -> bool {
        if (info.status >= 400 || info.status < 200) {
            writeError = TF("Server responded with HTTP {1}", std::to_string(info.status));
            return false;
        }
        bool partial = info.status == 206 && offset > 0;
        if (!partial) { offset = 0; done = 0; lastBytes = 0; }

        if (info.totalSize > 0) total = info.totalSize;
        else if (info.length >= 0) total = offset + info.length;

        std::lock_guard<std::mutex> lk(mtx_);
        // Use the server-provided file name when the user did not choose one
        // and nothing has been written yet.
        if (!partial && !e.nameFromUser && !info.fileName.empty()) {
            std::string n = util::sanitizeFileName(info.fileName);
            if (n != e.item.name) {
                std::string p = util::uniquePath(util::joinPath(e.dir, n));
                ::remove(part.c_str());
                e.item.path = p;
                size_t s = p.rfind('/');
                e.item.name = p.substr(s + 1);
                path = p;
                part = p + ".part";
            }
        }
        fp = fopen(part.c_str(), partial ? "ab" : "wb");
        if (!fp) {
            writeError = TF("Cannot write to {1}", part);
            return false;
        }
        if (fbuf) setvbuf(fp, fbuf, _IOFBF, 1 << 20);
        e.item.total = total;
        e.item.done = done;
        e.item.state = DlState::Active;
        return true;
    };

    auto onData = [&](const void* data, size_t len) -> bool {
        if (e.abort) return false;
        if (fwrite(data, 1, len, fp) != len) {
            writeError = T("Write failed (storage full?)");
            return false;
        }
        done += (int64_t)len;
        uint64_t now = plat::ticksMs();
        if (now - lastMs >= 400) {
            double inst = (double)(done - lastBytes) * 1000.0 / (double)(now - lastMs);
            speed = speed <= 0 ? inst : speed * 0.6 + inst * 0.4;
            lastMs = now;
            lastBytes = done;
            std::lock_guard<std::mutex> lk(mtx_);
            e.item.done = done;
            e.item.speed = speed;
        }
        return true;
    };

    std::string err;
    bool ok = plat::httpGet(url, offset, onHeader, onData, err);
    if (fp) fclose(fp);
    free(fbuf);

    std::lock_guard<std::mutex> lk(mtx_);
    e.item.done = done;
    e.item.speed = 0;
    e.item.finishedMs = plat::ticksMs();
    if (e.abort) {
        if (e.pauseRequested) {
            e.item.state = DlState::Paused;
        } else {
            ::remove(part.c_str());
            e.item.state = DlState::Canceled;
        }
        return;
    }
    if (!writeError.empty()) {
        e.item.state = DlState::Failed;
        e.item.error = writeError;
    } else if (!ok) {
        e.item.state = DlState::Failed;
        e.item.error = err.empty() ? std::string(T("Connection error")) : err;
    } else if (total > 0 && done < total) {
        e.item.state = DlState::Failed;
        e.item.error = TF("Connection closed early ({1} of {2})", util::formatBytes((double)done),
                          util::formatBytes((double)total));
    } else {
        if (util::fileExists(path)) ::remove(path.c_str());
        if (rename(part.c_str(), path.c_str()) != 0) {
            e.item.state = DlState::Failed;
            e.item.error = T("Could not rename the finished file");
        } else {
            e.item.state = DlState::Done;
            e.item.total = done;
        }
    }
    finishedEvents_.push_back(e.item);
}
