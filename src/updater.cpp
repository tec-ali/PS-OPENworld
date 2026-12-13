#include "updater.h"

#include "i18n.h"
#include "platform.h"
#include "util.h"

#include <cstdlib>
#include <vector>

namespace updater {

static std::vector<int> versionParts(const std::string& vIn)
{
    std::string v = vIn;
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v = v.substr(1);
    std::vector<int> parts;
    size_t i = 0;
    while (i < v.size()) {
        if (!isdigit((unsigned char)v[i])) break;
        int n = 0;
        while (i < v.size() && isdigit((unsigned char)v[i])) n = n * 10 + (v[i++] - '0');
        parts.push_back(n);
        if (i < v.size() && v[i] == '.') i++;
        else break;
    }
    return parts;
}

int compareVersions(const std::string& a, const std::string& b)
{
    std::vector<int> pa = versionParts(a), pb = versionParts(b);
    size_t n = std::max(pa.size(), pb.size());
    for (size_t i = 0; i < n; i++) {
        int x = i < pa.size() ? pa[i] : 0, y = i < pb.size() ? pb[i] : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

std::string versionFromFileName(const std::string& name)
{
    const std::string prefix = "OpenWorld-Browser-v";
    if (!util::startsWith(name, prefix) || !util::endsWithNoCase(name, ".pkg")) return "";
    std::string v = name.substr(prefix.size(), name.size() - prefix.size() - 4);
    return versionParts(v).empty() ? "" : v;
}

// Value of the JSON string field `"key": "..."` at or after `from`.
static std::string jsonString(const std::string& json, const std::string& key, size_t from, size_t* at = nullptr)
{
    std::string k = "\"" + key + "\"";
    size_t p = json.find(k, from);
    if (p == std::string::npos) return "";
    size_t colon = json.find(':', p + k.size());
    if (colon == std::string::npos) return "";
    size_t q = json.find('"', colon);
    if (q == std::string::npos) return "";
    std::string out;
    size_t i = q + 1;
    for (; i < json.size() && json[i] != '"'; i++) {
        if (json[i] == '\\' && i + 1 < json.size()) { i++; out += json[i] == '/' ? '/' : json[i]; }
        else out += json[i];
    }
    if (at) *at = p;
    return out;
}

UpdateInfo parseRelease(const std::string& json, const std::string& currentVersion)
{
    UpdateInfo info;
    std::string tag = jsonString(json, "tag_name", 0);
    if (tag.empty()) {
        info.error = T("Could not read the release information");
        return info;
    }
    info.ok = true;
    info.version = (tag[0] == 'v' || tag[0] == 'V') ? tag.substr(1) : tag;

    // first asset whose download address is a .pkg
    size_t pos = 0, at = 0;
    for (;;) {
        std::string u = jsonString(json, "browser_download_url", pos, &at);
        if (u.empty()) break;
        pos = at + 1;
        if (!util::endsWithNoCase(u, ".pkg")) continue;
        info.url = u;
        info.fileName = util::fileNameFromUrl(u);
        // "size": N of the same asset comes before its download address
        size_t objStart = json.rfind("\"url\"", at);
        size_t sp = json.find("\"size\"", objStart == std::string::npos ? 0 : objStart);
        if (sp != std::string::npos && sp < at) {
            size_t colon = json.find(':', sp);
            if (colon != std::string::npos) info.size = atoll(json.c_str() + colon + 1);
        }
        break;
    }
    info.available = !info.url.empty() && compareVersions(info.version, currentVersion) > 0;
    return info;
}

UpdateInfo check(const std::string& currentVersion)
{
    std::string body, err;
    int status = 0;
    bool ok = plat::httpGet(
        APP_RELEASES_API, 0,
        [&](const HttpInfo& h) {
            status = h.status;
            return h.status < 400;
        },
        [&](const void* d, size_t n) {
            body.append((const char*)d, n);
            return body.size() < 2 * 1024 * 1024;
        },
        err);
    if (!ok && body.empty()) {
        UpdateInfo info;
        info.error = status >= 400 ? TF("The server answered with HTTP {1}", std::to_string(status))
                                   : (err.empty() ? T("Could not check for updates") : err);
        return info;
    }
    return parseRelease(body, currentVersion);
}

} // namespace updater
