#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace util {

std::string toLower(std::string s);
std::string trim(const std::string& s);
bool startsWith(const std::string& s, const std::string& prefix);
bool endsWithNoCase(const std::string& s, const std::string& suffix);

std::string formatBytes(double bytes);
std::string formatSpeed(double bytesPerSec);
std::string formatDuration(double seconds);

// URL helpers
std::string urlDecode(const std::string& s);
std::string urlEncodePath(const std::string& s);   // encodes spaces and unsafe chars
std::string resolveUrl(const std::string& base, const std::string& href);
std::string normalizeUserUrl(const std::string& input); // adds http:// when missing
std::string urlPath(const std::string& url);        // path part without query/fragment
std::string urlHost(const std::string& url);
std::string fileNameFromUrl(const std::string& url);
bool looksLikePkg(const std::string& url);

std::string sanitizeFileName(const std::string& name);

// HTTP header helpers (raw header block -> value)
std::string headerValue(const std::string& headers, const std::string& name);
std::string fileNameFromContentDisposition(const std::string& value);
int64_t totalFromContentRange(const std::string& value); // "bytes 0-1/1234" -> 1234

// File system helpers
std::string joinPath(const std::string& dir, const std::string& name);
std::string parentPath(const std::string& path);
bool mkdirs(const std::string& path);
bool fileExists(const std::string& path);
int64_t fileSize(const std::string& path);
std::string uniquePath(const std::string& path); // appends " (1)" etc.

} // namespace util
