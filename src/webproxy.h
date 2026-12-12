// Local web proxy for the system browser view.
//
// The console's web browser dialog cannot save files ("Cannot use this
// feature"), and the app cannot see what the user clicks inside it. So the
// dialog is pointed at this small HTTP server on 127.0.0.1 instead of the
// real site: every page is fetched by the app, a <base> tag keeps images,
// styles and scripts loading from the real site, and a small script sends
// every link click back through the proxy. When a click leads to a file
// (a .pkg or anything that is not a web page), the proxy hands it to the
// app's download manager and shows a confirmation page instead.
#pragma once

#include "thread.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>

class WebProxy {
public:
    // Called from a proxy thread when a click leads to a file.
    // Returns the folder the file will be saved to (shown on the page).
    using DownloadFn = std::function<std::string(const std::string& url, const std::string& name, int64_t size)>;

    ~WebProxy();

    bool start(DownloadFn onDownload);   // idempotent
    bool running() const { return port_ > 0; }

    // Address to open in the browser dialog for `url`.
    std::string viewUrl(const std::string& url) const;

    // Last web page shown through the proxy (empty if none).
    std::string lastPage();
    void resetLastPage();

    // Ad blocker for pages shown through the proxy (on by default).
    void setAdBlock(bool on) { adblock_ = on; }

private:
    void serve(int fd);
    void handle(int fd);
    void handleGo(int fd, const std::string& url);

    int fd_ = -1;
    int port_ = 0;
    DownloadFn onDownload_;
    std::mutex mtx_;
    std::string lastPage_;
    std::atomic<bool> adblock_{true};
};

namespace webproxy {
// Helpers, exposed for tests.
std::string encodeComponent(const std::string& s);
std::string htmlEscape(const std::string& s);
std::string injectIntoHtml(const std::string& html, const std::string& pageUrl, int port, bool adblock = false);
bool isAdHost(const std::string& host);
std::string stripAds(const std::string& html, const std::string& pageUrl);
} // namespace webproxy
