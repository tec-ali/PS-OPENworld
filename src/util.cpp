#include "util.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace util {

std::string toLower(std::string s)
{
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

bool startsWith(const std::string& s, const std::string& prefix)
{
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool endsWithNoCase(const std::string& s, const std::string& suffix)
{
    if (s.size() < suffix.size()) return false;
    return toLower(s.substr(s.size() - suffix.size())) == toLower(suffix);
}

std::string formatBytes(double b)
{
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (b >= 1024.0 && u < 4) { b /= 1024.0; u++; }
    char buf[32];
    if (u == 0) snprintf(buf, sizeof(buf), "%.0f %s", b, units[u]);
    else        snprintf(buf, sizeof(buf), b < 10 ? "%.2f %s" : (b < 100 ? "%.1f %s" : "%.0f %s"), b, units[u]);
    return buf;
}

std::string formatSpeed(double bps)
{
    return formatBytes(bps) + "/s";
}

std::string formatDuration(double s)
{
    if (s < 0 || s > 360000) return "--:--";
    int t = (int)(s + 0.5);
    char buf[32];
    if (t >= 3600) snprintf(buf, sizeof(buf), "%dh %02dm", t / 3600, (t / 60) % 60);
    else           snprintf(buf, sizeof(buf), "%02d:%02d", t / 60, t % 60);
    return buf;
}

static int hexVal(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string urlDecode(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size() && hexVal(s[i + 1]) >= 0 && hexVal(s[i + 2]) >= 0) {
            out += (char)(hexVal(s[i + 1]) * 16 + hexVal(s[i + 2]));
            i += 2;
        } else if (s[i] == '+') {
            out += ' ';
        } else {
            out += s[i];
        }
    }
    return out;
}

std::string urlEncodePath(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (c <= 0x20 || c >= 0x7f || c == '"' || c == '<' || c == '>' || c == '`' ||
            c == '{' || c == '}' || c == '|' || c == '\\' || c == '^') {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        } else {
            out += (char)c;
        }
    }
    return out;
}

static size_t schemeEnd(const std::string& url)
{
    size_t p = url.find("://");
    return p == std::string::npos ? std::string::npos : p + 3;
}

std::string urlHost(const std::string& url)
{
    size_t s = schemeEnd(url);
    if (s == std::string::npos) return "";
    size_t e = url.find_first_of("/?#", s);
    return url.substr(s, e == std::string::npos ? std::string::npos : e - s);
}

std::string urlPath(const std::string& url)
{
    size_t s = schemeEnd(url);
    if (s == std::string::npos) return url;
    size_t p = url.find('/', s);
    if (p == std::string::npos) return "/";
    size_t q = url.find_first_of("?#", p);
    return url.substr(p, q == std::string::npos ? std::string::npos : q - p);
}

static std::string removeDotSegments(const std::string& path)
{
    std::vector<std::string> segs, out;
    size_t i = 0;
    while (true) {
        size_t j = path.find('/', i);
        segs.push_back(path.substr(i, j == std::string::npos ? std::string::npos : j - i));
        if (j == std::string::npos) break;
        i = j + 1;
    }
    bool trailing = false;
    for (size_t k = 1; k < segs.size(); k++) {
        const std::string& seg = segs[k];
        bool last = k + 1 == segs.size();
        if (seg == ".") { trailing = last; continue; }
        if (seg == "..") { if (!out.empty()) out.pop_back(); trailing = last; continue; }
        out.push_back(seg);
        trailing = false;
    }
    std::string res;
    for (auto& s : out) res += "/" + s;
    if (res.empty()) res = "/";
    if (trailing && res.back() != '/') res += "/";
    return res;
}

std::string resolveUrl(const std::string& base, const std::string& hrefIn)
{
    std::string href = trim(hrefIn);
    if (href.empty()) return base;
    size_t hash = href.find('#');
    if (hash == 0) return base;
    if (hash != std::string::npos) href = href.substr(0, hash);

    std::string lower = toLower(href);
    if (startsWith(lower, "http://") || startsWith(lower, "https://")) return urlEncodePath(href);
    if (href.find("://") != std::string::npos || startsWith(lower, "javascript:") ||
        startsWith(lower, "mailto:") || startsWith(lower, "data:"))
        return "";

    size_t se = schemeEnd(base);
    if (se == std::string::npos) return urlEncodePath(href);
    std::string scheme = base.substr(0, se);
    std::string host = urlHost(base);

    if (startsWith(href, "//")) return urlEncodePath(base.substr(0, se - 3) + ":" + href);

    std::string query;
    size_t q = href.find('?');
    std::string path = href;
    if (q != std::string::npos) { query = href.substr(q); path = href.substr(0, q); }

    std::string result;
    if (startsWith(path, "/")) {
        result = removeDotSegments(path);
    } else if (path.empty()) {
        result = urlPath(base);
    } else {
        std::string bp = urlPath(base);
        size_t slash = bp.rfind('/');
        std::string dir = slash == std::string::npos ? "/" : bp.substr(0, slash + 1);
        result = removeDotSegments(dir + path);
    }
    return urlEncodePath(scheme + host + result + query);
}

std::string normalizeUserUrl(const std::string& input)
{
    std::string s = trim(input);
    if (s.empty()) return s;
    std::string l = toLower(s);
    if (!startsWith(l, "http://") && !startsWith(l, "https://")) s = "http://" + s;
    if (urlHost(s).empty()) return "";
    if (s.find('/', schemeEnd(s)) == std::string::npos) s += "/";
    return urlEncodePath(s);
}

std::string fileNameFromUrl(const std::string& url)
{
    std::string p = urlPath(url);
    size_t s = p.rfind('/');
    std::string name = s == std::string::npos ? p : p.substr(s + 1);
    return urlDecode(name);
}

bool looksLikePkg(const std::string& url)
{
    return endsWithNoCase(urlPath(url), ".pkg");
}

std::string sanitizeFileName(const std::string& name)
{
    std::string out;
    for (unsigned char c : name) {
        if (c < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|')
            out += '_';
        else
            out += (char)c;
    }
    out = trim(out);
    while (!out.empty() && out[0] == '.') out.erase(0, 1);
    if (out.empty()) out = "download";
    if (out.size() > 200) out = out.substr(out.size() - 200);
    return out;
}

std::string headerValue(const std::string& headers, const std::string& name)
{
    std::string lname = toLower(name) + ":";
    size_t pos = 0;
    while (pos < headers.size()) {
        size_t end = headers.find('\n', pos);
        if (end == std::string::npos) end = headers.size();
        std::string line = headers.substr(pos, end - pos);
        if (toLower(line.substr(0, lname.size())) == lname)
            return trim(line.substr(lname.size()));
        pos = end + 1;
    }
    return "";
}

std::string fileNameFromContentDisposition(const std::string& v)
{
    std::string l = toLower(v);
    size_t p = l.find("filename*=");
    if (p != std::string::npos) {
        std::string rest = v.substr(p + 10);
        size_t q = rest.find("''");
        if (q != std::string::npos) rest = rest.substr(q + 2);
        size_t e = rest.find(';');
        return urlDecode(trim(rest.substr(0, e)));
    }
    p = l.find("filename=");
    if (p == std::string::npos) return "";
    std::string rest = trim(v.substr(p + 9));
    if (!rest.empty() && rest[0] == '"') {
        size_t e = rest.find('"', 1);
        return rest.substr(1, e == std::string::npos ? std::string::npos : e - 1);
    }
    size_t e = rest.find(';');
    return trim(rest.substr(0, e));
}

int64_t totalFromContentRange(const std::string& v)
{
    size_t s = v.find('/');
    if (s == std::string::npos) return -1;
    std::string t = trim(v.substr(s + 1));
    if (t.empty() || t == "*") return -1;
    return (int64_t)strtoll(t.c_str(), nullptr, 10);
}

std::string joinPath(const std::string& dir, const std::string& name)
{
    if (dir.empty()) return name;
    if (dir.back() == '/') return dir + name;
    return dir + "/" + name;
}

std::string parentPath(const std::string& path)
{
    if (path.empty() || path == "/") return "/";
    std::string p = path;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    size_t s = p.rfind('/');
    if (s == std::string::npos || s == 0) return "/";
    return p.substr(0, s);
}

bool mkdirs(const std::string& path)
{
    if (path.empty()) return false;
    std::string cur;
    size_t i = 0;
    while (i <= path.size()) {
        size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        cur = path.substr(0, j);
        if (!cur.empty()) {
            struct stat st;
            if (stat(cur.c_str(), &st) != 0) {
                if (mkdir(cur.c_str(), 0777) != 0 && errno != EEXIST) return false;
            }
        }
        i = j + 1;
    }
    return true;
}

bool fileExists(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

int64_t fileSize(const std::string& path)
{
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return -1;
    return (int64_t)st.st_size;
}

std::string uniquePath(const std::string& path)
{
    if (!fileExists(path) && !fileExists(path + ".part")) return path;
    std::string dir = parentPath(path);
    size_t s = path.rfind('/');
    std::string name = s == std::string::npos ? path : path.substr(s + 1);
    std::string stem = name, ext;
    size_t dot = name.rfind('.');
    if (dot != std::string::npos && dot > 0) { stem = name.substr(0, dot); ext = name.substr(dot); }
    for (int i = 1; i < 1000; i++) {
        std::string cand = joinPath(dir, stem + " (" + std::to_string(i) + ")" + ext);
        if (!fileExists(cand) && !fileExists(cand + ".part")) return cand;
    }
    return path;
}

} // namespace util
