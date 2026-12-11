#include "html.h"
#include "util.h"

#include <cctype>
#include <cstdlib>

static void appendUtf8(std::string& out, unsigned cp)
{
    if (cp < 0x80) out += (char)cp;
    else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) {
        out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x110000) {
        out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F));
        out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F));
    }
}

static std::string decodeEntities(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '&') { out += s[i]; continue; }
        size_t semi = s.find(';', i);
        if (semi == std::string::npos || semi - i > 10) { out += '&'; continue; }
        std::string ent = s.substr(i + 1, semi - i - 1);
        unsigned cp = 0;
        if (!ent.empty() && ent[0] == '#') {
            if (ent.size() > 1 && (ent[1] == 'x' || ent[1] == 'X')) cp = (unsigned)strtoul(ent.c_str() + 2, nullptr, 16);
            else cp = (unsigned)strtoul(ent.c_str() + 1, nullptr, 10);
        } else {
            static const struct { const char* n; unsigned c; } table[] = {
                {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", ' '},
                {"copy", 0xA9}, {"reg", 0xAE}, {"trade", 0x2122}, {"hellip", 0x2026}, {"mdash", 0x2014},
                {"ndash", 0x2013}, {"laquo", 0xAB}, {"raquo", 0xBB}, {"middot", 0xB7}, {"bull", 0x2022},
                {"auml", 0xE4}, {"ouml", 0xF6}, {"uuml", 0xFC}, {"Auml", 0xC4}, {"Ouml", 0xD6},
                {"Uuml", 0xDC}, {"szlig", 0xDF}, {"eacute", 0xE9}, {"rarr", 0x2192}, {"larr", 0x2190},
            };
            for (auto& t : table) if (ent == t.n) { cp = t.c; break; }
        }
        if (cp == 0) { out += '&'; continue; }
        appendUtf8(out, cp);
        i = semi;
    }
    return out;
}

static std::string collapse(const std::string& s)
{
    std::string out;
    bool space = false;
    for (unsigned char c : s) {
        if (std::isspace(c)) { space = true; continue; }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += (char)c;
    }
    return out;
}

static std::string attrValue(const std::string& tag, const std::string& name)
{
    std::string l = util::toLower(tag);
    size_t p = 0;
    while ((p = l.find(name, p)) != std::string::npos) {
        bool boundary = p > 0 && (std::isspace((unsigned char)l[p - 1]));
        size_t q = p + name.size();
        while (q < l.size() && std::isspace((unsigned char)l[q])) q++;
        if (!boundary || q >= l.size() || l[q] != '=') { p += name.size(); continue; }
        q++;
        while (q < l.size() && std::isspace((unsigned char)l[q])) q++;
        if (q >= l.size()) return "";
        char quote = tag[q];
        if (quote == '"' || quote == '\'') {
            size_t e = tag.find(quote, q + 1);
            return decodeEntities(tag.substr(q + 1, e == std::string::npos ? std::string::npos : e - q - 1));
        }
        size_t e = q;
        while (e < tag.size() && !std::isspace((unsigned char)tag[e]) && tag[e] != '>') e++;
        return decodeEntities(tag.substr(q, e - q));
    }
    return "";
}

namespace {
struct Builder {
    Page&       page;
    std::string text;
    int         heading = 0;
    bool        listItem = false;

    explicit Builder(Page& p) : page(p) {}

    void flush()
    {
        std::string t = collapse(decodeEntities(text));
        text.clear();
        if (t.empty()) return;
        PageBlock b;
        b.text = t;
        if (heading) { b.kind = PageBlock::Heading; b.level = heading; }
        else if (listItem) { b.kind = PageBlock::ListItem; }
        page.blocks.push_back(b);
        listItem = false;
    }

    void addLink(const std::string& href, const std::string& rawText)
    {
        std::string url = util::resolveUrl(page.url, href);
        if (url.empty()) return;
        std::string t = collapse(decodeEntities(rawText));
        if (t.empty()) t = util::fileNameFromUrl(url);
        if (t.empty()) t = url;
        PageBlock b;
        b.kind = PageBlock::Link;
        b.text = t;
        b.href = url;
        b.isPkg = util::looksLikePkg(url);
        if (b.isPkg) page.pkgCount++;
        page.blocks.push_back(b);
        listItem = false;
    }
};
} // namespace

Page parseHtml(const std::string& html, const std::string& baseUrl)
{
    Page page;
    page.url = baseUrl;
    Builder b(page);

    bool inLink = false;
    std::string linkHref, linkText;
    bool inTitle = false;
    std::string title;

    size_t i = 0, n = html.size();
    while (i < n) {
        if (html[i] != '<') {
            size_t e = html.find('<', i);
            if (e == std::string::npos) e = n;
            std::string chunk = html.substr(i, e - i);
            if (inTitle) title += chunk;
            else if (inLink) linkText += chunk;
            else b.text += chunk;
            i = e;
            continue;
        }
        // comment
        if (html.compare(i, 4, "<!--") == 0) {
            size_t e = html.find("-->", i + 4);
            i = e == std::string::npos ? n : e + 3;
            continue;
        }
        size_t e = html.find('>', i);
        if (e == std::string::npos) break;
        std::string tag = html.substr(i + 1, e - i - 1);
        i = e + 1;
        if (tag.empty() || tag[0] == '!' || tag[0] == '?') continue;

        bool closing = tag[0] == '/';
        size_t ns = closing ? 1 : 0;
        size_t ne = ns;
        while (ne < tag.size() && (std::isalnum((unsigned char)tag[ne]))) ne++;
        std::string name = util::toLower(tag.substr(ns, ne - ns));

        // skip raw-text elements entirely
        if (!closing && (name == "script" || name == "style" || name == "noscript" || name == "svg" ||
                         name == "template" || name == "iframe" || name == "select" || name == "textarea")) {
            std::string end = "</" + name;
            size_t lowerSearch = i;
            // case-insensitive search for the closing tag
            while (true) {
                size_t p = html.find("</", lowerSearch);
                if (p == std::string::npos) { i = n; break; }
                if (util::toLower(html.substr(p, end.size())) == end) {
                    size_t gt = html.find('>', p);
                    i = gt == std::string::npos ? n : gt + 1;
                    break;
                }
                lowerSearch = p + 2;
            }
            continue;
        }

        if (name == "title") { inTitle = !closing; continue; }

        if (name == "a") {
            if (!closing) {
                if (inLink) b.addLink(linkHref, linkText);
                std::string href = attrValue(tag, "href");
                if (!href.empty()) {
                    b.flush();
                    inLink = true;
                    linkHref = href;
                    linkText.clear();
                }
            } else if (inLink) {
                b.addLink(linkHref, linkText);
                inLink = false;
            }
            continue;
        }

        if (name == "img" && inLink) {
            std::string alt = attrValue(tag, "alt");
            if (!alt.empty()) linkText += " " + alt + " ";
            continue;
        }

        bool block = name == "p" || name == "div" || name == "br" || name == "tr" || name == "table" ||
                     name == "ul" || name == "ol" || name == "section" || name == "article" ||
                     name == "header" || name == "footer" || name == "nav" || name == "pre" ||
                     name == "main" || name == "form" || name == "blockquote" || name == "dt" ||
                     name == "dd" || name == "li" || name == "aside" || name == "figure" || name == "body";
        bool heading = name.size() == 2 && name[0] == 'h' && name[1] >= '1' && name[1] <= '6';

        if (name == "td" || name == "th") {
            if (inLink) linkText += ' '; else b.text += "   ";
            continue;
        }

        if (name == "hr") {
            b.flush();
            PageBlock r;
            r.kind = PageBlock::Rule;
            page.blocks.push_back(r);
            continue;
        }

        if (heading) {
            if (inLink) { b.addLink(linkHref, linkText); inLink = false; }
            b.flush();
            b.heading = closing ? 0 : name[1] - '0';
            continue;
        }

        if (block) {
            if (inLink) { linkText += ' '; continue; }
            b.flush();
            if (name == "li" && !closing) b.listItem = true;
        }
    }
    if (inLink) b.addLink(linkHref, linkText);
    b.flush();

    page.title = collapse(decodeEntities(title));
    if (page.title.empty()) page.title = util::urlHost(baseUrl);
    return page;
}

Page plainTextPage(const std::string& text, const std::string& url)
{
    Page page;
    page.url = url;
    page.title = util::fileNameFromUrl(url);
    if (page.title.empty()) page.title = util::urlHost(url);
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = util::trim(line);
        if (!t.empty()) {
            PageBlock b;
            std::string lt = util::toLower(t);
            if (util::startsWith(lt, "http://") || util::startsWith(lt, "https://")) {
                b.kind = PageBlock::Link;
                b.href = util::urlEncodePath(t);
                b.text = t;
                b.isPkg = util::looksLikePkg(t);
                if (b.isPkg) page.pkgCount++;
            } else {
                b.text = line;
            }
            page.blocks.push_back(b);
        }
        pos = e + 1;
    }
    return page;
}
