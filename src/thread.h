#pragma once

#include <functional>
#include <pthread.h>

// Thread with an explicit, large stack. On the PS4 the default thread stack
// is too small for the network/SSL libraries, which crashes the app.
class BigThread {
public:
    static const size_t STACK_SIZE = 2 * 1024 * 1024;

    BigThread() = default;
    BigThread(const BigThread&) = delete;
    BigThread& operator=(const BigThread&) = delete;

    bool start(std::function<void()> fn) { return launchSelf(new std::function<void()>(std::move(fn))); }
    bool joinable() const { return running_; }
    void join()
    {
        if (running_) pthread_join(tid_, nullptr);
        running_ = false;
    }

    // Fire-and-forget thread.
    static bool detached(std::function<void()> fn)
    {
        pthread_t t;
        return launch(new std::function<void()>(std::move(fn)), &t, true);
    }

private:
    static void* entry(void* p)
    {
        auto* fn = static_cast<std::function<void()>*>(p);
        (*fn)();
        delete fn;
        return nullptr;
    }
    static bool launch(std::function<void()>* fn, pthread_t* t, bool detach)
    {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, STACK_SIZE);
        if (detach) pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
        int rc = pthread_create(t, &attr, entry, fn);
        pthread_attr_destroy(&attr);
        if (rc != 0) { delete fn; return false; }
        return true;
    }
    bool launchSelf(std::function<void()>* fn)
    {
        running_ = launch(fn, &tid_, false);
        return running_;
    }

    pthread_t tid_{};
    bool running_ = false;
};
