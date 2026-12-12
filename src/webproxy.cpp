#include "webproxy.h"

#include "i18n.h"
#include "platform.h"
#include "startup.h"
#include "util.h"

#include <arpa/inet.h>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#ifdef __PS4__
// The console kernel is FreeBSD based: use its socket option values (the
// toolchain headers mix in Linux numbers for some of them).
static const int OPT_REUSEADDR = 0x0004;
static const int OPT_NOSIGPIPE = 0x0800;
static const int OPT_RCVTIMEO = 0x1006;
static const int OPT_SNDTIMEO = 0x1005;
static const int SEND_FLAGS = 0;
#else
static const int OPT_REUSEADDR = SO_REUSEADDR;
static const int OPT_NOSIGPIPE = 0;
static const int OPT_RCVTIMEO = SO_RCVTIMEO;
static const int OPT_SNDTIMEO = SO_SNDTIMEO;
static const int SEND_FLAGS = MSG_NOSIGNAL;
#endif

static const int FIRST_PORT = 38080;
static const size_t MAX_PAGE = 8 * 1024 * 1024;

namespace webproxy {

std::string encodeComponent(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

std::string htmlEscape(const std::string& s)
{
    std::string out;
    for (char c : s) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

// Position just after the '>' of the first <name ...> tag (case-insensitive), or npos.
static size_t afterTag(const std::string& lower, const std::string& name)
{
    std::string open = "<" + name;
    size_t p = 0;
    while ((p = lower.find(open, p)) != std::string::npos) {
        char next = p + open.size() < lower.size() ? lower[p + open.size()] : '>';
        if (next == '>' || isspace((unsigned char)next)) {
            size_t gt = lower.find('>', p);
            return gt == std::string::npos ? std::string::npos : gt + 1;
        }
        p += open.size();
    }
    return std::string::npos;
}

// Ad and pop-up networks. A host matches when it equals an entry or ends
// with "." + entry.
static const char* AD_HOSTS[] = {
    "doubleclick.net", "googlesyndication.com", "googleadservices.com", "googletagservices.com",
    "adservice.google.com", "pagead2.googlesyndication.com", "amazon-adsystem.com", "adnxs.com",
    "taboola.com", "outbrain.com", "popads.net", "popcash.net", "propellerads.com", "propellerclick.com",
    "adsterra.com", "adsterratools.com", "highperformanceformat.com", "profitablegatecpm.com",
    "effectiveratecpm.com", "exoclick.com", "exosrv.com", "juicyads.com", "trafficjunky.net",
    "onclickads.net", "onclickalgo.com", "adcash.com", "mgid.com", "revcontent.com", "hilltopads.net",
    "a-ads.com", "coinzilla.io", "bidvertiser.com", "clickadu.com", "adskeeper.com", "monetag.com",
    "pubmatic.com", "rubiconproject.com", "criteo.com", "criteo.net", "scorecardresearch.com",
    "quantserve.com", "zedo.com", "media.net", "adsrvr.org", "moatads.com", "smartadserver.com",
    "openx.net", "casalemedia.com", "33across.com", "sharethrough.com", "teads.tv", "yieldmo.com",
    "adform.net", "outbrainimg.com", "zemanta.com", "popunder.net", "admaven.com", "ad-maven.com",
    "galaksion.com", "richads.com", "pushame.com", "evadav.com", "rollerads.com", "clickaine.com",
    "adspyglass.com", "ero-advertising.com", "plugrush.com", "tsyndicate.com", "acint.net",
};

bool isAdHost(const std::string& hostIn)
{
    std::string host = util::toLower(hostIn);
    size_t colon = host.find(':');
    if (colon != std::string::npos) host = host.substr(0, colon);
    for (const char* d : AD_HOSTS) {
        size_t n = strlen(d);
        if (host == d) return true;
        if (host.size() > n && host.compare(host.size() - n, n, d) == 0 && host[host.size() - n - 1] == '.') return true;
    }
    return false;
}

static bool mentionsAdHost(const std::string& lowerText)
{
    for (const char* d : AD_HOSTS)
        if (lowerText.find(d) != std::string::npos) return true;
    return false;
}

static std::string attrOf(const std::string& tag, const std::string& lowerTag, const char* name)
{
    size_t p = 0;
    std::string key = name;
    while ((p = lowerTag.find(key, p)) != std::string::npos) {
        bool startOk = p > 0 && (isspace((unsigned char)lowerTag[p - 1]));
        size_t q = p + key.size();
        while (q < lowerTag.size() && isspace((unsigned char)lowerTag[q])) q++;
        if (startOk && q < lowerTag.size() && lowerTag[q] == '=') {
            q++;
            while (q < tag.size() && isspace((unsigned char)tag[q])) q++;
            if (q < tag.size() && (tag[q] == '"' || tag[q] == '\'')) {
                size_t e = tag.find(tag[q], q + 1);
                return tag.substr(q + 1, e == std::string::npos ? std::string::npos : e - q - 1);
            }
            size_t e = q;
            while (e < tag.size() && !isspace((unsigned char)tag[e]) && tag[e] != '>') e++;
            return tag.substr(q, e - q);
        }
        p += key.size();
    }
    return "";
}

std::string stripAds(const std::string& html, const std::string& pageUrl)
{
    std::string lower = util::toLower(html);
    std::string out;
    out.reserve(html.size());
    size_t pos = 0;
    for (;;) {
        size_t s = lower.find("<script", pos);
        size_t f = lower.find("<iframe", pos);
        size_t t = std::min(s, f);
        if (t == std::string::npos) break;
        bool isScript = t == s;
        const char* closeTag = isScript ? "</script" : "</iframe";
        size_t gt = lower.find('>', t);
        if (gt == std::string::npos) break;
        size_t close = lower.find(closeTag, gt);
        size_t end = close == std::string::npos ? gt + 1 : lower.find('>', close);
        end = end == std::string::npos ? lower.size() : end + 1;
        std::string tag = html.substr(t, gt - t + 1), lowerTag = lower.substr(t, gt - t + 1);
        std::string src = attrOf(tag, lowerTag, "src");
        bool drop = false;
        if (!src.empty()) {
            drop = isAdHost(util::urlHost(util::resolveUrl(pageUrl, src)));
        } else if (isScript && close != std::string::npos) {
            drop = mentionsAdHost(lower.substr(gt + 1, close - gt - 1));
        }
        out.append(html, pos, t - pos);
        if (!drop) out.append(html, t, end - t);
        pos = end;
    }
    out.append(html, pos, std::string::npos);
    return out;
}

static const char* AD_CSS =
    "<style>ins.adsbygoogle,.adsbygoogle,[id^=\"google_ads\"],[id^=\"div-gpt-ad\"],"
    "iframe[src*=\"doubleclick\"],iframe[src*=\"googlesyndication\"],iframe[src*=\"amazon-adsystem\"],"
    ".advertisement,.advert,.ad-banner,.ad-container,.ad-slot,.ad-wrapper,[id^=\"ad-slot\"],"
    "[class*=\"taboola\"],[id*=\"taboola\"],[class*=\"outbrain\"]"
    "{display:none!important}</style>";

static std::string clickScript(int port, bool adblock)
{
    std::string p = "http://127.0.0.1:" + std::to_string(port) + "/go?u=";
    return "<script>(function(){"
           "var P='" + p + "';"
           "function abs(u){var a=document.createElement('a');a.href=u;return a.href;}"
           "function go(u){location.href=P+encodeURIComponent(u);}"
           "document.addEventListener('click',function(e){"
           "if(e.defaultPrevented||e.button)return;"
           "var a=e.target;while(a&&!(a.tagName&&a.tagName.toUpperCase()=='A'))a=a.parentNode;"
           "if(!a)return;var r=a.getAttribute('href');if(!r||r.charAt(0)=='#')return;"
           "var h=a.href;if(!/^https?:/i.test(h))return;"
           "e.preventDefault();go(h);},false);"
           + std::string(adblock
               // ad blocker: pop-ups to other sites are dropped, same-site ones open in place
               ? "window.open=function(u){if(!u)return null;var h=abs(u),a=document.createElement('a');a.href=h;"
                 "var b=document.createElement('a');b.href=document.baseURI;"
                 "if(a.hostname.replace(/^www\\./,'')==b.hostname.replace(/^www\\./,''))go(h);return null;};"
               : "window.open=function(u){if(u)go(abs(u));return null;};") +
           "document.addEventListener('submit',function(e){"
           "if(e.defaultPrevented)return;var f=e.target;"
           "if((f.getAttribute('method')||'get').toLowerCase()!='get')return;"
           "var q=[];for(var i=0;i<f.elements.length;i++){var el=f.elements[i];"
           "if(!el.name||el.disabled)continue;var t=(el.type||'').toLowerCase();"
           "if((t=='checkbox'||t=='radio')&&!el.checked)continue;"
           "if(t=='submit'||t=='button'||t=='file'||t=='reset')continue;"
           "q.push(encodeURIComponent(el.name)+'='+encodeURIComponent(el.value));}"
           "var act=abs(f.getAttribute('action')||'').split('#')[0].split('?')[0];"
           "e.preventDefault();go(act+'?'+q.join('&'));},false);"
           "})();</script>";
}

std::string injectIntoHtml(const std::string& htmlIn, const std::string& pageUrl, int port, bool adblock)
{
    const std::string html = adblock ? stripAds(htmlIn, pageUrl) : htmlIn;
    std::string lower = util::toLower(html.substr(0, std::min<size_t>(html.size(), 512 * 1024)));
    std::string base = pageUrl;
    // Respect a <base href> the page already has.
    size_t bp = lower.find("<base");
    if (bp != std::string::npos) {
        size_t gt = lower.find('>', bp);
        size_t hp = lower.find("href", bp);
        if (gt != std::string::npos && hp != std::string::npos && hp < gt) {
            size_t q = html.find_first_of("\"'", hp);
            if (q != std::string::npos && q < gt) {
                size_t e = html.find(html[q], q + 1);
                if (e != std::string::npos && e < gt) {
                    std::string r = util::resolveUrl(pageUrl, html.substr(q + 1, e - q - 1));
                    if (!r.empty()) base = r;
                }
            }
        }
    }
    std::string inject = "<base href=\"" + htmlEscape(base) + "\">" + clickScript(port, adblock);
    if (adblock) inject += AD_CSS;
    size_t at = afterTag(lower, "head");
    if (at == std::string::npos) at = afterTag(lower, "html");
    if (at == std::string::npos) return inject + html;
    return html.substr(0, at) + inject + html.substr(at);
}

} // namespace webproxy

using webproxy::htmlEscape;

// ---------------------------------------------------------------------------

static bool sendAll(int fd, const char* data, size_t n)
{
    while (n > 0) {
        ssize_t w = send(fd, data, n, SEND_FLAGS);
        if (w <= 0) return false;
        data += w;
        n -= (size_t)w;
    }
    return true;
}

static void respond(int fd, int code, const std::string& type, const std::string& body,
                    const std::string& extraHeaders = "")
{
    const char* text = code == 200 ? "OK" : code == 302 ? "Found" : code == 204 ? "No Content" : code == 404 ? "Not Found" : "Error";
    std::string head = "HTTP/1.1 " + std::to_string(code) + " " + text + "\r\n" +
                       "Content-Type: " + type + "\r\n" +
                       "Content-Length: " + std::to_string(body.size()) + "\r\n" +
                       "Cache-Control: no-store\r\nConnection: close\r\n" + extraHeaders + "\r\n";
    if (sendAll(fd, head.data(), head.size())) sendAll(fd, body.data(), body.size());
}

static std::string infoPage(const std::string& icon, const std::string& title, const std::string& lines)
{
    return "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>" +
           title + "</title><style>"
           "body{margin:0;background:#0b1024;color:#e8ecff;font-family:sans-serif;display:flex;"
           "align-items:center;justify-content:center;min-height:100vh}"
           ".c{background:#161d3a;border-radius:24px;padding:48px 64px;max-width:1100px;text-align:center}"
           ".i{font-size:72px}h1{font-size:44px;margin:12px 0 20px}p{font-size:28px;color:#aab3d9;margin:10px 0;word-break:break-all}"
           "b{color:#2fd3a0}a{display:inline-block;margin-top:28px;padding:18px 44px;border-radius:40px;"
           "background:#5b7cfa;color:#fff;font-size:28px;text-decoration:none}"
           "</style></head><body><div class=\"c\"><div class=\"i\">" + icon + "</div><h1>" + title + "</h1>" + lines +
           "<a href=\"javascript:history.back()\">" +
           T("Back to the page") + "</a></div></body></html>";
}

WebProxy::~WebProxy()
{
    if (fd_ >= 0) close(fd_);
}

bool WebProxy::start(DownloadFn onDownload)
{
    if (port_ > 0) return true;
    onDownload_ = std::move(onDownload);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, OPT_REUSEADDR, &one, sizeof(one));
    for (int port = FIRST_PORT; port < FIRST_PORT + 20; port++) {
        sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
#ifdef __PS4__
        addr.sin_len = sizeof(addr);
#endif
        addr.sin_family = AF_INET;
        addr.sin_port = htons((uint16_t)port);
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(fd, (sockaddr*)&addr, sizeof(addr)) == 0 && listen(fd, 16) == 0) {
            fd_ = fd;
            port_ = port;
            break;
        }
    }
    if (port_ == 0) {
        close(fd);
        return false;
    }
    int lfd = fd_;
    BigThread::detached([this, lfd] { serve(lfd); });
    return true;
}

std::string WebProxy::viewUrl(const std::string& url) const
{
    return "http://127.0.0.1:" + std::to_string(port_) + "/go?u=" + webproxy::encodeComponent(url);
}

std::string WebProxy::lastPage()
{
    std::lock_guard<std::mutex> lk(mtx_);
    return lastPage_;
}

void WebProxy::resetLastPage()
{
    std::lock_guard<std::mutex> lk(mtx_);
    lastPage_.clear();
}

void WebProxy::serve(int lfd)
{
    for (;;) {
        sockaddr_in ca;
        socklen_t len = sizeof(ca);
        int c = accept(lfd, (sockaddr*)&ca, &len);
        if (c < 0) {
            plat::sleepMs(50);
            continue;
        }
        BigThread::detached([this, c] {
            handle(c);
            close(c);
        });
    }
}

void WebProxy::handle(int fd)
{
    timeval tv;
    tv.tv_sec = 15;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, OPT_RCVTIMEO, &tv, sizeof(tv));
    tv.tv_sec = 60;
    setsockopt(fd, SOL_SOCKET, OPT_SNDTIMEO, &tv, sizeof(tv));
    if (OPT_NOSIGPIPE) {
        int one = 1;
        setsockopt(fd, SOL_SOCKET, OPT_NOSIGPIPE, &one, sizeof(one));
    }

    std::string req;
    char buf[4096];
    while (req.find("\r\n\r\n") == std::string::npos && req.size() < 32 * 1024) {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) return;
        req.append(buf, (size_t)n);
    }
    // "GET /path HTTP/1.1"
    size_t s1 = req.find(' ');
    size_t s2 = s1 == std::string::npos ? std::string::npos : req.find(' ', s1 + 1);
    if (s2 == std::string::npos) return;
    std::string target = req.substr(s1 + 1, s2 - s1 - 1);

    if (util::startsWith(target, "/go?")) {
        std::string q = target.substr(4);
        std::string url;
        size_t p = 0;
        while (p <= q.size()) {
            size_t amp = q.find('&', p);
            std::string kv = q.substr(p, amp == std::string::npos ? std::string::npos : amp - p);
            if (util::startsWith(kv, "u=")) url = util::urlDecode(kv.substr(2));
            if (amp == std::string::npos) break;
            p = amp + 1;
        }
        // the query value may contain unencoded '&' from scripts: take everything after u=
        size_t up = q.find("u=");
        if (up != std::string::npos) url = util::urlDecode(q.substr(up + 2));
        if (!util::startsWith(url, "http://") && !util::startsWith(url, "https://")) {
            respond(fd, 404, "text/plain", "bad address");
            return;
        }
        handleGo(fd, url);
        return;
    }
    if (target == "/favicon.ico") {
        respond(fd, 404, "text/plain", "");
        return;
    }
    // Anything else is a site-relative address that escaped the <base>
    // tag: send it on to the site of the last page.
    std::string last = lastPage();
    if (!last.empty()) {
        std::string url = util::resolveUrl(last, target);
        respond(fd, 302, "text/plain", "", "Location: " + viewUrl(url) + "\r\n");
        return;
    }
    respond(fd, 404, "text/plain", "not found");
}

void WebProxy::handleGo(int fd, const std::string& url)
{
    std::string body, ctype, err, fileName;
    if (adblock_.load() && webproxy::isAdHost(util::urlHost(url))) {
        // Ad link: "204 No Content" keeps the browser on the current page.
        respond(fd, 204, "text/plain", "");
        return;
    }
    bool isFile = util::looksLikePkg(url);
    int status = 0;
    int64_t size = -1;
    bool ok = false;
    if (!isFile) {
        startup::crumb("web proxy " + util::urlHost(url));
        ok = plat::httpGet(
            url, 0,
            [&](const HttpInfo& info) {
                status = info.status;
                ctype = info.contentType;
                std::string lc = util::toLower(ctype);
                bool page = lc.empty() || lc.find("html") != std::string::npos || lc.find("xml") != std::string::npos ||
                            util::startsWith(lc, "text/") || lc.find("json") != std::string::npos ||
                            lc.find("javascript") != std::string::npos;
                bool attachment = !info.fileName.empty();
                if (info.status < 400 && (!page || attachment)) {
                    isFile = true;
                    fileName = info.fileName;
                    size = info.length;
                    return false;
                }
                return true;
            },
            [&](const void* d, size_t n) {
                body.append((const char*)d, n);
                return body.size() < MAX_PAGE;
            },
            err);
    }

    if (isFile) {
        std::string name = fileName.empty() ? util::fileNameFromUrl(url) : fileName;
        std::string dir = onDownload_ ? onDownload_(url, fileName, size) : "";
        std::string lines = "<p><b>" + htmlEscape(util::sanitizeFileName(name)) + "</b></p>";
        if (size > 0) lines += "<p>" + htmlEscape(util::formatBytes((double)size)) + "</p>";
        if (!dir.empty()) lines += "<p>" + htmlEscape(TF("Save to: {1}", dir)) + "</p>";
        lines += "<p>" + htmlEscape(T("The download runs in OpenWorld. You can keep browsing; close this view to see the progress.")) + "</p>";
        respond(fd, 200, "text/html; charset=utf-8", infoPage("&#11015;", htmlEscape(T("Download started")), lines));
        return;
    }

    if (!ok && body.empty()) {
        std::string lines = "<p>" + htmlEscape(url) + "</p><p>" + htmlEscape(err.empty() ? T("Could not load the page") : err) + "</p>";
        respond(fd, 502, "text/html; charset=utf-8", infoPage("&#9888;", htmlEscape(T("Could not load the page")), lines));
        return;
    }

    std::string lc = util::toLower(ctype);
    bool html = lc.empty() || lc.find("html") != std::string::npos;
    if (html) {
        {
            std::lock_guard<std::mutex> lk(mtx_);
            lastPage_ = url;
        }
        body = webproxy::injectIntoHtml(body, url, port_, adblock_.load());
    }
    if (ctype.empty()) ctype = "text/html";
    respond(fd, status >= 400 ? status : 200, ctype, body);
}
