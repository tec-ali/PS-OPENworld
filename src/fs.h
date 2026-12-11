// File system helpers for the file manager.
#pragma once

#include <cstdint>
#include <ctime>
#include <functional>
#include <string>
#include <vector>

struct FsEntry {
    std::string name;
    bool        isDir = false;
    bool        isLink = false;
    int64_t     size = 0;
    time_t      mtime = 0;
};

namespace fs {

bool listDir(const std::string& path, bool showHidden, std::vector<FsEntry>& out, std::string& err);

// Deletes a file or a directory tree. `progress` is called for every
// deleted item and may be used to keep the UI responsive.
bool removeAll(const std::string& path, std::string& err,
               const std::function<void(const std::string&)>& progress);

bool makeDir(const std::string& path, std::string& err);
bool renamePath(const std::string& from, const std::string& to, std::string& err);

// Paths where deleting things can break the console.
bool isProtected(const std::string& path);

std::string formatDate(time_t t);

} // namespace fs
