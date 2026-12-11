#include "fs.h"
#include "util.h"
#include "i18n.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs {

bool listDir(const std::string& path, bool showHidden, std::vector<FsEntry>& out, std::string& err)
{
    out.clear();
    DIR* d = opendir(path.c_str());
    if (!d) {
        err = strerror(errno);
        return false;
    }
    struct dirent* de;
    while ((de = readdir(d)) != nullptr) {
        std::string name = de->d_name;
        if (name == "." || name == "..") continue;
        if (!showHidden && !name.empty() && name[0] == '.') continue;
        FsEntry e;
        e.name = name;
        std::string full = util::joinPath(path, name);
        struct stat st;
        if (lstat(full.c_str(), &st) == 0) {
            e.isLink = S_ISLNK(st.st_mode);
            if (e.isLink) {
                struct stat st2;
                if (stat(full.c_str(), &st2) == 0) st = st2;
            }
            e.isDir = S_ISDIR(st.st_mode);
            e.size = (int64_t)st.st_size;
            e.mtime = st.st_mtime;
        } else {
            e.isDir = de->d_type == DT_DIR;
        }
        out.push_back(e);
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const FsEntry& a, const FsEntry& b) {
        if (a.isDir != b.isDir) return a.isDir;
        return util::toLower(a.name) < util::toLower(b.name);
    });
    return true;
}

static bool removeRec(const std::string& path, std::string& err,
                      const std::function<void(const std::string&)>& progress, int depth)
{
    struct stat st;
    if (lstat(path.c_str(), &st) != 0) {
        err = path + ": " + strerror(errno);
        return false;
    }
    if (S_ISDIR(st.st_mode) && depth < 64) {
        DIR* d = opendir(path.c_str());
        if (!d) {
            err = path + ": " + strerror(errno);
            return false;
        }
        std::vector<std::string> children;
        struct dirent* de;
        while ((de = readdir(d)) != nullptr) {
            std::string n = de->d_name;
            if (n != "." && n != "..") children.push_back(n);
        }
        closedir(d);
        for (auto& c : children)
            if (!removeRec(util::joinPath(path, c), err, progress, depth + 1)) return false;
        if (rmdir(path.c_str()) != 0) {
            err = path + ": " + strerror(errno);
            return false;
        }
    } else {
        if (unlink(path.c_str()) != 0) {
            err = path + ": " + strerror(errno);
            return false;
        }
    }
    if (progress) progress(path);
    return true;
}

bool removeAll(const std::string& path, std::string& err,
               const std::function<void(const std::string&)>& progress)
{
    if (path.empty() || path == "/") {
        err = T("Refusing to delete the root directory");
        return false;
    }
    return removeRec(path, err, progress, 0);
}

bool makeDir(const std::string& path, std::string& err)
{
    if (mkdir(path.c_str(), 0777) != 0) {
        err = strerror(errno);
        return false;
    }
    return true;
}

bool renamePath(const std::string& from, const std::string& to, std::string& err)
{
    if (util::fileExists(to)) {
        err = T("An item with this name already exists");
        return false;
    }
    if (rename(from.c_str(), to.c_str()) != 0) {
        err = strerror(errno);
        return false;
    }
    return true;
}

bool isProtected(const std::string& path)
{
    static const char* prot[] = {"/system", "/system_ex", "/system_data", "/preinst", "/preinst2",
                                 "/update", "/dev", "/eap_vsh", "/mnt/sandbox", "/data/system"};
    if (path == "/" || path == "/data" || path == "/user" || path == "/mnt") return true;
    for (auto p : prot) {
        std::string s = p;
        if (path == s || util::startsWith(path, s + "/")) return true;
    }
    return false;
}

std::string formatDate(time_t t)
{
    if (t <= 0) return "";
    struct tm* tm = localtime(&t);
    if (!tm) return "";
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", tm);
    return buf;
}

} // namespace fs
