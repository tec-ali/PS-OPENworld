// Minimal HTML-to-"reader view" converter.
// Turns a page into a flat list of blocks (headings, text, links) that the
// browser can render and navigate with a controller.
#pragma once

#include <string>
#include <vector>

struct PageBlock {
    enum Kind { Heading, Text, Link, ListItem, Rule };
    Kind        kind  = Text;
    int         level = 0;     // heading level 1..6
    std::string text;
    std::string href;          // absolute URL for links
    bool        isPkg = false; // link points to a .pkg file
};

struct Page {
    std::string            url;
    std::string            title;
    std::vector<PageBlock> blocks;
    int                    pkgCount = 0;
};

// Parses `html` that was loaded from `baseUrl`.
Page parseHtml(const std::string& html, const std::string& baseUrl);

// Wraps plain text (non-HTML responses) into a page.
Page plainTextPage(const std::string& text, const std::string& url);
