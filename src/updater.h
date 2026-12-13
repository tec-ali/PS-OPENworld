// Checks GitHub for a newer release of the app.
#pragma once

#include <cstdint>
#include <string>

#define APP_RELEASES_API "https://api.github.com/repos/tec-ali/PS-OPENworld/releases/latest"
#define APP_CONTENT_ID   "IV0000-OPWB00001_00-OPENWORLDBROWSER"

struct UpdateInfo {
    bool        ok = false;        // the check itself worked
    bool        available = false; // a newer version exists
    std::string version;           // e.g. "1.6.0"
    std::string url;               // .pkg download address
    std::string fileName;          // e.g. "OpenWorld-Browser-v1.6.0.pkg"
    int64_t     size = -1;
    std::string error;
};

namespace updater {

// Blocking: asks the GitHub API for the latest release (run it off the UI thread).
UpdateInfo check(const std::string& currentVersion);

// Parses the GitHub "latest release" JSON (exposed for tests).
UpdateInfo parseRelease(const std::string& json, const std::string& currentVersion);

// <0 when a < b, 0 when equal, >0 when a > b ("1.10.0" > "1.9.2", a leading "v" is ignored).
int compareVersions(const std::string& a, const std::string& b);

// Version from an update file name like "OpenWorld-Browser-v1.6.0.pkg" (empty if it is not one).
std::string versionFromFileName(const std::string& name);

} // namespace updater
