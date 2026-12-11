// Tiny translation layer. All UI strings are written in English in the
// source code; T() returns the German version when German is active.
#pragma once

#include <string>

enum Language { LANG_ENGLISH = 0, LANG_GERMAN = 1 };

void        setLanguage(Language lang);
Language    language();
const char* languageName(Language lang);

// Translates an English UI string (returns the input when no translation exists).
const char* T(const char* english);

// Translates a string with placeholders {1} and {2}.
std::string TF(const char* english, const std::string& a, const std::string& b = "");
