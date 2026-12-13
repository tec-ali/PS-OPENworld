#include "gfx.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static const float PI = 3.14159265f;

Color rgb(uint32_t hex, uint8_t a)
{
    return Color((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, a);
}

Color mix(Color a, Color b, float t)
{
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return Color((uint8_t)(a.r + (b.r - a.r) * t), (uint8_t)(a.g + (b.g - a.g) * t),
                 (uint8_t)(a.b + (b.b - a.b) * t), (uint8_t)(a.a + (b.a - a.a) * t));
}

uint32_t utf8Next(const std::string& s, size_t& i)
{
    unsigned char c = (unsigned char)s[i];
    uint32_t cp;
    int extra;
    if (c < 0x80) { i++; return c; }
    else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
    else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
    else { i++; return 0xFFFD; }
    for (int k = 1; k <= extra; k++) {
        if (i + k >= s.size()) { i++; return 0xFFFD; }
        unsigned char cc = (unsigned char)s[i + k];
        if ((cc & 0xC0) != 0x80) { i++; return 0xFFFD; }
        cp = (cp << 6) | (cc & 0x3F);
    }
    i += extra + 1;
    return cp;
}

struct Gfx::FaceInfo {
    int font = 0;
    float scale = 1.f;
    int ascender = 0;
    int height = 0;
    int descender = 0;
};

bool Gfx::init(SDL_Surface* target, const std::string& fontDir)
{
    if (!target || target->format->BytesPerPixel != 4) {
        SDL_SetError("unsupported window surface format");
        return false;
    }
    surf_ = target;
    w_ = target->w;
    h_ = target->h;
    rs_ = target->format->Rshift;
    gs_ = target->format->Gshift;
    bs_ = target->format->Bshift;
    amask_ = target->format->Amask;
    clearClip();

    fontPaths_ = {fontDir + "/Poppins-Regular.ttf", fontDir + "/Poppins-SemiBold.ttf",
                  fontDir + "/Poppins-Bold.ttf"};
    // Make sure at least the regular font loads.
    return face(FONT_REGULAR, 24) != nullptr;
}

void Gfx::shutdown()
{
    for (auto& g : glyphs_) delete g.second.tex;
    glyphs_.clear();
    for (auto& c : circles_) delete c.second;
    circles_.clear();
    for (auto& f : faces_) delete f.second;
    faces_.clear();
    for (int i = 0; i < 3; i++) {
        delete (stbtt_fontinfo*)fonts_[i];
        fonts_[i] = nullptr;
        fontData_[i].clear();
    }
    surf_ = nullptr;
}

void* Gfx::font(int f)
{
    if (fonts_[f]) return fonts_[f];
    if (trace) trace("load font " + fontPaths_[f]);
    FILE* fp = fopen(fontPaths_[f].c_str(), "rb");
    if (!fp) return nullptr;
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (n > 0) {
        fontData_[f].resize((size_t)n);
        if (fread(fontData_[f].data(), 1, (size_t)n, fp) != (size_t)n) fontData_[f].clear();
    }
    fclose(fp);
    if (fontData_[f].empty()) return nullptr;
    stbtt_fontinfo* info = new stbtt_fontinfo();
    if (!stbtt_InitFont(info, fontData_[f].data(), stbtt_GetFontOffsetForIndex(fontData_[f].data(), 0))) {
        delete info;
        fontData_[f].clear();
        return nullptr;
    }
    fonts_[f] = info;
    return info;
}

Gfx::FaceInfo* Gfx::face(FontId f, int size)
{
    uint64_t key = ((uint64_t)f << 32) | (uint32_t)size;
    auto it = faces_.find(key);
    if (it != faces_.end()) return it->second;
    stbtt_fontinfo* info = (stbtt_fontinfo*)font(f);
    if (!info) {
        if (f != FONT_REGULAR) return face(FONT_REGULAR, size);
        return nullptr;
    }
    // Same metrics as FreeType's pixel size: size = pixels per em.
    float scale = stbtt_ScaleForMappingEmToPixels(info, (float)size);
    int asc, desc, gap;
    stbtt_GetFontVMetrics(info, &asc, &desc, &gap);
    FaceInfo* fi = new FaceInfo();
    fi->font = f;
    fi->scale = scale;
    fi->ascender = (int)lroundf(asc * scale);
    fi->descender = (int)lroundf(-desc * scale);
    fi->height = (int)lroundf((asc - desc + gap) * scale);
    faces_[key] = fi;
    return fi;
}

const Gfx::Glyph& Gfx::glyph(FontId f, int size, uint32_t cp)
{
    uint64_t key = ((uint64_t)f << 56) | ((uint64_t)size << 32) | cp;
    auto it = glyphs_.find(key);
    if (it != glyphs_.end()) return it->second;

    Glyph g;
    FaceInfo* fi = face(f, size);
    stbtt_fontinfo* info = fi ? (stbtt_fontinfo*)font(fi->font) : nullptr;
    if (info) {
        if (trace) {
            char buf[48];
            snprintf(buf, sizeof(buf), "glyph U+%04X size %d", (unsigned)cp, size);
            trace(buf);
        }
        int idx = stbtt_FindGlyphIndex(info, (int)cp);
        if (idx == 0 && cp != ' ') idx = stbtt_FindGlyphIndex(info, '?');
        int adv, lsb;
        stbtt_GetGlyphHMetrics(info, idx, &adv, &lsb);
        g.advance = (int)lroundf(adv * fi->scale);
        int x0, y0, x1, y1;
        stbtt_GetGlyphBitmapBox(info, idx, fi->scale, fi->scale, &x0, &y0, &x1, &y1);
        g.left = x0;
        g.top = -y0;
        g.w = x1 - x0;
        g.h = y1 - y0;
        if (g.w > 0 && g.h > 0) {
            std::vector<unsigned char> bmp((size_t)g.w * g.h);
            stbtt_MakeGlyphBitmap(info, bmp.data(), g.w, g.h, g.w, fi->scale, fi->scale, idx);
            g.tex = new AlphaTex();
            g.tex->w = g.w;
            g.tex->h = g.h;
            g.tex->a.swap(bmp);
        }
    }
    return glyphs_[key] = g;
}

// Anti-aliased disc (thickness 0) or ring texture of radius r, white with alpha.
Gfx::AlphaTex* Gfx::circleTex(int key)
{
    auto it = circles_.find(key);
    if (it != circles_.end()) return it->second;
    int r = key & 0xFFFF;
    int t = key >> 16;
    int d = r * 2;
    AlphaTex* tex = new AlphaTex();
    tex->w = tex->h = d;
    tex->a.resize((size_t)d * d);
    // Analytic anti-aliasing: one distance per pixel, coverage from the
    // distance to the edge.
    float outer = (float)r, inner = t > 0 ? (float)(r - t) : -1.f;
    for (int y = 0; y < d; y++) {
        float fy = y + 0.5f - r;
        for (int x = 0; x < d; x++) {
            float fx = x + 0.5f - r;
            float dist = sqrtf(fx * fx + fy * fy);
            float cov = std::min(1.f, std::max(0.f, outer - dist + 0.5f));
            if (inner >= 0) cov *= std::min(1.f, std::max(0.f, dist - inner + 0.5f));
            tex->a[(size_t)y * d + x] = (uint8_t)(cov * 255.f + 0.5f);
        }
    }
    circles_[key] = tex;
    return tex;
}

void Gfx::blendSpan(uint32_t* row, int n, Color c, int alpha)
{
    if (alpha <= 0) return;
    uint32_t cr = c.r, cg = c.g, cb = c.b;
    if (alpha >= 255) {
        uint32_t v = (cr << rs_) | (cg << gs_) | (cb << bs_) | amask_;
        for (int i = 0; i < n; i++) row[i] = v;
        return;
    }
    uint32_t ia = 255 - (uint32_t)alpha;
    for (int i = 0; i < n; i++) {
        uint32_t p = row[i];
        uint32_t r = (((p >> rs_) & 0xFF) * ia + cr * alpha + 127) / 255;
        uint32_t g = (((p >> gs_) & 0xFF) * ia + cg * alpha + 127) / 255;
        uint32_t b = (((p >> bs_) & 0xFF) * ia + cb * alpha + 127) / 255;
        row[i] = (r << rs_) | (g << gs_) | (b << bs_) | amask_;
    }
}

void Gfx::blit(const AlphaTex* t, int sx, int sy, int dx, int dy, int w, int h, Color c)
{
    if (!t || !surf_ || c.a == 0) return;
    // clip against the texture
    if (sx < 0) { w += sx; dx -= sx; sx = 0; }
    if (sy < 0) { h += sy; dy -= sy; sy = 0; }
    w = std::min(w, t->w - sx);
    h = std::min(h, t->h - sy);
    // clip against the clip rectangle
    int x0 = std::max(dx, clipX_), y0 = std::max(dy, clipY_);
    int x1 = std::min(dx + w, clipX_ + clipW_), y1 = std::min(dy + h, clipY_ + clipH_);
    if (x0 >= x1 || y0 >= y1) return;
    uint8_t* base = (uint8_t*)surf_->pixels;
    uint32_t cr = c.r, cg = c.g, cb = c.b, ca = c.a;
    for (int y = y0; y < y1; y++) {
        uint32_t* row = (uint32_t*)(base + (size_t)y * surf_->pitch);
        const uint8_t* src = &t->a[(size_t)(sy + y - dy) * t->w + (sx + x0 - dx)];
        for (int x = x0; x < x1; x++, src++) {
            uint32_t a = *src;
            if (!a) continue;
            a = (a * ca + 127) / 255;
            uint32_t p = row[x];
            if (a >= 255) {
                row[x] = (cr << rs_) | (cg << gs_) | (cb << bs_) | amask_;
                continue;
            }
            uint32_t ia = 255 - a;
            uint32_t r = (((p >> rs_) & 0xFF) * ia + cr * a + 127) / 255;
            uint32_t g = (((p >> gs_) & 0xFF) * ia + cg * a + 127) / 255;
            uint32_t b = (((p >> bs_) & 0xFF) * ia + cb * a + 127) / 255;
            row[x] = (r << rs_) | (g << gs_) | (b << bs_) | amask_;
        }
    }
}

void Gfx::clear(Color c)
{
    if (!surf_) return;
    for (int y = 0; y < h_; y++)
        blendSpan((uint32_t*)((uint8_t*)surf_->pixels + (size_t)y * surf_->pitch), w_, Color(c.r, c.g, c.b), 255);
}

void Gfx::fillRect(int x, int y, int w, int h, Color c)
{
    if (w <= 0 || h <= 0 || c.a == 0) return;
    int x0 = std::max(x, clipX_), y0 = std::max(y, clipY_);
    int x1 = std::min(x + w, clipX_ + clipW_), y1 = std::min(y + h, clipY_ + clipH_);
    if (!surf_ || x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; yy++)
        blendSpan((uint32_t*)((uint8_t*)surf_->pixels + (size_t)yy * surf_->pitch) + x0, x1 - x0, c, c.a);
}

void Gfx::fillRoundRect(int x, int y, int w, int h, int r, Color c)
{
    if (w <= 0 || h <= 0 || c.a == 0) return;
    r = std::min(r, std::min(w / 2, h / 2));
    if (r <= 0) { fillRect(x, y, w, h, c); return; }
    AlphaTex* t = circleTex(r);
    if (t) {
        blit(t, 0, 0, x, y, r, r, c);
        blit(t, r, 0, x + w - r, y, r, r, c);
        blit(t, 0, r, x, y + h - r, r, r, c);
        blit(t, r, r, x + w - r, y + h - r, r, r, c);
    }
    fillRect(x + r, y, w - 2 * r, h, c);
    fillRect(x, y + r, r, h - 2 * r, c);
    fillRect(x + w - r, y + r, r, h - 2 * r, c);
}

void Gfx::strokeRoundRect(int x, int y, int w, int h, int r, int th, Color c)
{
    if (w <= 0 || h <= 0 || c.a == 0) return;
    r = std::min(r, std::min(w / 2, h / 2));
    if (r < th) {
        fillRect(x, y, w, th, c);
        fillRect(x, y + h - th, w, th, c);
        fillRect(x, y + th, th, h - 2 * th, c);
        fillRect(x + w - th, y + th, th, h - 2 * th, c);
        return;
    }
    AlphaTex* t = circleTex(r | (th << 16));
    if (t) {
        blit(t, 0, 0, x, y, r, r, c);
        blit(t, r, 0, x + w - r, y, r, r, c);
        blit(t, 0, r, x, y + h - r, r, r, c);
        blit(t, r, r, x + w - r, y + h - r, r, r, c);
    }
    fillRect(x + r, y, w - 2 * r, th, c);
    fillRect(x + r, y + h - th, w - 2 * r, th, c);
    fillRect(x, y + r, th, h - 2 * r, c);
    fillRect(x + w - th, y + r, th, h - 2 * r, c);
}

void Gfx::fillCircle(int cx, int cy, int r, Color c)
{
    if (r <= 0) return;
    AlphaTex* t = circleTex(r);
    blit(t, 0, 0, cx - r, cy - r, r * 2, r * 2, c);
}

void Gfx::strokeCircle(int cx, int cy, int r, int th, Color c)
{
    if (r <= 0) return;
    AlphaTex* t = circleTex(r | (th << 16));
    blit(t, 0, 0, cx - r, cy - r, r * 2, r * 2, c);
}

void Gfx::line(int x1, int y1, int x2, int y2, int th, Color c)
{
    if (x1 == x2) { fillRect(x1 - th / 2, std::min(y1, y2), th, std::abs(y2 - y1) + 1, c); return; }
    if (y1 == y2) { fillRect(std::min(x1, x2), y1 - th / 2, std::abs(x2 - x1) + 1, th, c); return; }
    float dx = (float)(x2 - x1), dy = (float)(y2 - y1);
    float len = sqrtf(dx * dx + dy * dy);
    int steps = (int)len;
    int r = std::max(1, th / 2);
    // Stamping discs gives a smooth thick line; alpha would accumulate, so
    // draw opaque discs (alpha is applied by the caller's color only for th=1).
    AlphaTex* t = circleTex(r);
    for (int i = 0; i <= steps; i++) {
        float f = steps ? (float)i / steps : 0.f;
        int px = (int)lroundf(x1 + dx * f), py = (int)lroundf(y1 + dy * f);
        blit(t, 0, 0, px - r, py - r, r * 2, r * 2, c);
    }
}

void Gfx::arc(int cx, int cy, int r, int th, float start, float sweep, Color c)
{
    int rr = std::max(1, th / 2);
    AlphaTex* t = circleTex(rr);
    float circumference = fabsf(sweep) / 360.f * 2 * PI * r;
    int steps = std::max(2, (int)circumference);
    for (int i = 0; i <= steps; i++) {
        float a = (start + sweep * i / steps) * PI / 180.f;
        int px = cx + (int)lroundf(cosf(a) * r), py = cy + (int)lroundf(sinf(a) * r);
        blit(t, 0, 0, px - rr, py - rr, rr * 2, rr * 2, c);
    }
}

void Gfx::verticalGradient(int x, int y, int w, int h, Color top, Color bottom)
{
    for (int i = 0; i < h; i += 2) fillRect(x, y + i, w, std::min(2, h - i), mix(top, bottom, (float)i / h));
}

void Gfx::horizontalGradient(int x, int y, int w, int h, int r, Color left, Color right)
{
    if (w <= 0) return;
    r = std::min(r, std::min(w / 2, h / 2));
    fillRoundRect(x, y, std::max(r * 2, 1), h, r, left);
    fillRoundRect(x + w - r * 2, y, r * 2, h, r, right);
    int inner = w - 2 * r;
    for (int i = 0; i < inner; i += 2)
        fillRect(x + r + i, y, std::min(2, inner - i), h, mix(left, right, (float)i / std::max(1, inner)));
}

void Gfx::shadow(int x, int y, int w, int h, int r, int spread, uint8_t alpha)
{
    for (int i = spread; i > 0; i -= 2) {
        uint8_t a = (uint8_t)(alpha * (spread - i + 1) / (spread * 4));
        fillRoundRect(x - i, y - i + spread / 3, w + 2 * i, h + 2 * i, r + i, Color(0, 0, 0, a));
    }
}

int Gfx::lineHeight(int size, FontId font)
{
    FaceInfo* fi = face(font, size);
    return fi ? fi->height : size;
}

int Gfx::textWidth(const std::string& text, int size, FontId font)
{
    int w = 0;
    size_t i = 0;
    while (i < text.size()) w += glyph(font, size, utf8Next(text, i)).advance;
    return w;
}

int Gfx::drawText(const std::string& textIn, int x, int y, int size, FontId font, Color c, int maxWidth, Align align)
{
    if (trace) trace("text: " + textIn.substr(0, 40));
    std::string text = maxWidth > 0 ? ellipsize(textIn, size, font, maxWidth) : textIn;
    FaceInfo* fi = face(font, size);
    if (!fi) return 0;
    int tw = textWidth(text, size, font);
    if (align == ALIGN_CENTER) x -= tw / 2;
    else if (align == ALIGN_RIGHT) x -= tw;
    int base = y + fi->ascender + (fi->height - fi->ascender - fi->descender) / 2;
    int pen = x;
    size_t i = 0;
    while (i < text.size()) {
        const Glyph& g = glyph(font, size, utf8Next(text, i));
        if (g.tex) blit(g.tex, 0, 0, pen + g.left, base - g.top, g.w, g.h, c);
        pen += g.advance;
    }
    return tw;
}

std::string Gfx::ellipsize(const std::string& text, int size, FontId font, int maxWidth, bool middle)
{
    if (textWidth(text, size, font) <= maxWidth) return text;
    const std::string dots = "\xE2\x80\xA6";
    std::vector<size_t> starts;
    size_t i = 0;
    while (i < text.size()) { starts.push_back(i); utf8Next(text, i); }
    starts.push_back(text.size());
    size_t n = starts.size() - 1;
    if (middle) {
        size_t lo = 0, hi = n;
        while (lo < hi) {
            size_t mid = (lo + hi + 1) / 2;
            size_t head = (mid + 1) / 2, tail = mid / 2;
            std::string cand = text.substr(0, starts[head]) + dots + text.substr(starts[n - tail]);
            if (textWidth(cand, size, font) <= maxWidth) lo = mid; else hi = mid - 1;
        }
        size_t head = (lo + 1) / 2, tail = lo / 2;
        return text.substr(0, starts[head]) + dots + text.substr(starts[n - tail]);
    }
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        if (textWidth(text.substr(0, starts[mid]) + dots, size, font) <= maxWidth) lo = mid; else hi = mid - 1;
    }
    return text.substr(0, starts[lo]) + dots;
}

std::vector<std::string> Gfx::wrap(const std::string& text, int size, FontId font, int maxWidth, int maxLines)
{
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    auto push = [&](const std::string& l) { lines.push_back(l); };
    while (i < text.size()) {
        size_t sp = text.find(' ', i);
        std::string word = text.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
        i = sp == std::string::npos ? text.size() : sp + 1;
        std::string cand = cur.empty() ? word : cur + " " + word;
        if (textWidth(cand, size, font) <= maxWidth) { cur = cand; continue; }
        if (!cur.empty()) { push(cur); cur.clear(); }
        // break very long words
        while (textWidth(word, size, font) > maxWidth) {
            std::string part;
            size_t k = 0;
            while (k < word.size()) {
                size_t k2 = k;
                utf8Next(word, k2);
                if (textWidth(part + word.substr(k, k2 - k), size, font) > maxWidth) break;
                part += word.substr(k, k2 - k);
                k = k2;
            }
            if (part.empty()) { part = word.substr(0, 1); k = 1; }
            push(part);
            word = word.substr(k);
        }
        cur = word;
    }
    if (!cur.empty()) push(cur);
    if (maxLines > 0 && (int)lines.size() > maxLines) {
        lines.resize(maxLines);
        lines.back() = ellipsize(lines.back() + " \xE2\x80\xA6\xE2\x80\xA6", size, font, maxWidth);
    }
    return lines;
}

void Gfx::setClip(int x, int y, int w, int h)
{
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(w_, x + w), y1 = std::min(h_, y + h);
    clipX_ = x0;
    clipY_ = y0;
    clipW_ = std::max(0, x1 - x0);
    clipH_ = std::max(0, y1 - y0);
}

void Gfx::clearClip()
{
    clipX_ = clipY_ = 0;
    clipW_ = w_;
    clipH_ = h_;
}

void Gfx::icon(Icon ic, int cx, int cy, int s, Color c)
{
    int h = s / 2;
    int t = std::max(2, s / 12);
    switch (ic) {
    case ICON_GLOBE: {
        strokeCircle(cx, cy, h, t, c);
        line(cx - h, cy, cx + h, cy, t, c);
        // meridian approximated with an elongated arc pair
        int rx = h / 2;
        for (int k = -1; k <= 1; k += 2) {
            int steps = s * 2;
            for (int i = 0; i <= steps; i++) {
                float a = (-90.f + 180.f * i / steps) * PI / 180.f;
                int px = cx + k * (int)lroundf(cosf(a) * rx), py = cy + (int)lroundf(sinf(a) * (h - 1));
                fillRect(px - t / 2, py - t / 2, t, t, c);
            }
        }
        line(cx - h + t, cy - h / 2, cx + h - t, cy - h / 2, std::max(1, t - 1), c);
        line(cx - h + t, cy + h / 2, cx + h - t, cy + h / 2, std::max(1, t - 1), c);
        break;
    }
    case ICON_DOWNLOAD:
        line(cx, cy - h, cx, cy + h / 3, t, c);
        line(cx - h / 2, cy - h / 6, cx, cy + h / 3, t, c);
        line(cx + h / 2, cy - h / 6, cx, cy + h / 3, t, c);
        fillRoundRect(cx - h, cy + h - t, s, t, t / 2, c);
        fillRect(cx - h, cy + h / 2, t, h / 2, c);
        fillRect(cx + h - t, cy + h / 2, t, h / 2, c);
        break;
    case ICON_FOLDER:
        fillRoundRect(cx - h, cy - h + s / 6, s / 2, s / 4, s / 14, c);
        fillRoundRect(cx - h, cy - h + s / 4, s, s - s / 4 - s / 10, s / 10, c);
        break;
    case ICON_FILE:
        strokeRoundRect(cx - h * 3 / 4, cy - h, h * 3 / 2, s, s / 10, t, c);
        line(cx - h / 3, cy - h / 6, cx + h / 3, cy - h / 6, t, c);
        line(cx - h / 3, cy + h / 4, cx + h / 3, cy + h / 4, t, c);
        break;
    case ICON_PKG:
        fillRoundRect(cx - h, cy - h * 3 / 4, s, h * 3 / 2 + 2, s / 8, c);
        fillRect(cx - h, cy - h / 4, s, t, Color(0, 0, 0, 90));
        fillRect(cx - t, cy - h * 3 / 4, t * 2, h / 2, Color(255, 255, 255, 120));
        break;
    case ICON_SETTINGS: {
        for (int i = 0; i < 8; i++) {
            float a = i * 45.f * PI / 180.f;
            int px = cx + (int)lroundf(cosf(a) * h * 0.78f), py = cy + (int)lroundf(sinf(a) * h * 0.78f);
            fillCircle(px, py, std::max(2, s / 9), c);
        }
        fillCircle(cx, cy, h * 3 / 4, c);
        fillCircle(cx, cy, h / 3, Color(0, 0, 0, 160));
        break;
    }
    case ICON_LINK:
        strokeCircle(cx - h / 3, cy + h / 3, h / 2, t, c);
        strokeCircle(cx + h / 3, cy - h / 3, h / 2, t, c);
        break;
    case ICON_BACK:
        line(cx - h, cy, cx + h, cy, t, c);
        line(cx - h, cy, cx - h / 4, cy - h * 2 / 3, t, c);
        line(cx - h, cy, cx - h / 4, cy + h * 2 / 3, t, c);
        break;
    case ICON_STAR: {
        int px[10], py[10];
        for (int i = 0; i < 10; i++) {
            float rr = (i % 2 == 0) ? h : h * 0.45f;
            float a = (-90.f + i * 36.f) * PI / 180.f;
            px[i] = cx + (int)lroundf(cosf(a) * rr);
            py[i] = cy + (int)lroundf(sinf(a) * rr);
        }
        for (int i = 0; i < 10; i++) line(px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], t, c);
        break;
    }
    case ICON_TRASH:
        fillRoundRect(cx - h, cy - h * 2 / 3, s, t, t / 2, c);
        fillRect(cx - h / 4, cy - h, h / 2, t, c);
        line(cx - h * 2 / 3, cy - h / 2, cx - h / 2, cy + h, t, c);
        line(cx + h * 2 / 3, cy - h / 2, cx + h / 2, cy + h, t, c);
        line(cx - h / 2, cy + h, cx + h / 2, cy + h, t, c);
        line(cx, cy - h / 4, cx, cy + h * 2 / 3, t, c);
        break;
    case ICON_CHECK:
        line(cx - h * 2 / 3, cy, cx - h / 6, cy + h / 2, t + 1, c);
        line(cx - h / 6, cy + h / 2, cx + h * 2 / 3, cy - h / 2, t + 1, c);
        break;
    case ICON_WARN:
        line(cx, cy - h, cx - h, cy + h * 3 / 4, t, c);
        line(cx, cy - h, cx + h, cy + h * 3 / 4, t, c);
        line(cx - h, cy + h * 3 / 4, cx + h, cy + h * 3 / 4, t, c);
        line(cx, cy - h / 3, cx, cy + h / 4, t, c);
        fillCircle(cx, cy + h / 2, std::max(1, t * 2 / 3), c);
        break;
    case ICON_PAUSE:
        fillRoundRect(cx - h * 2 / 3, cy - h * 2 / 3, h / 2, h * 4 / 3, 2, c);
        fillRoundRect(cx + h / 6, cy - h * 2 / 3, h / 2, h * 4 / 3, 2, c);
        break;
    case ICON_LOCK:
    case ICON_UNLOCK: {
        fillRoundRect(cx - h * 3 / 4, cy - h / 6, h * 3 / 2, h + h / 6, s / 10, c);
        int ox = ic == ICON_UNLOCK ? h / 2 : 0;
        arc(cx + ox, cy - h / 6, h / 2, t, 180.f, 180.f, c);
        line(cx + ox - h / 2, cy - h / 6, cx + ox - h / 2, cy, t, c);
        if (ic == ICON_LOCK) line(cx + h / 2, cy - h / 6, cx + h / 2, cy, t, c);
        break;
    }
    case ICON_HOME:
        line(cx - h, cy, cx, cy - h, t, c);
        line(cx, cy - h, cx + h, cy, t, c);
        strokeRoundRect(cx - h * 2 / 3, cy - h / 6, h * 4 / 3, h + h / 6, 2, t, c);
        break;
    case ICON_DRIVE:
        strokeRoundRect(cx - h, cy - h / 2, s, h, s / 8, t, c);
        fillCircle(cx + h / 2, cy, std::max(2, t), c);
        break;
    }
}

int Gfx::hint(PadGlyph g, const std::string& label, int x, int cy, Color textColor)
{
    const int r = 17;
    int w = 0;
    if (swapConfirm_ && (g == GLYPH_CROSS || g == GLYPH_CIRCLE)) g = g == GLYPH_CROSS ? GLYPH_CIRCLE : GLYPH_CROSS;
    Color bg = rgb(0x262f4d);
    switch (g) {
    case GLYPH_CROSS:
    case GLYPH_CIRCLE:
    case GLYPH_SQUARE:
    case GLYPH_TRIANGLE: {
        int cx = x + r;
        fillCircle(cx, cy, r, bg);
        if (g == GLYPH_CROSS) {
            Color c = rgb(0x8fb0ff);
            line(cx - 7, cy - 7, cx + 7, cy + 7, 3, c);
            line(cx + 7, cy - 7, cx - 7, cy + 7, 3, c);
        } else if (g == GLYPH_CIRCLE) {
            strokeCircle(cx, cy, 8, 3, rgb(0xff7a85));
        } else if (g == GLYPH_SQUARE) {
            strokeRoundRect(cx - 7, cy - 7, 14, 14, 1, 3, rgb(0xf09ad8));
        } else {
            Color c = rgb(0x4fe0b0);
            line(cx, cy - 8, cx - 8, cy + 6, 3, c);
            line(cx, cy - 8, cx + 8, cy + 6, 3, c);
            line(cx - 8, cy + 6, cx + 8, cy + 6, 3, c);
        }
        w = r * 2;
        break;
    }
    case GLYPH_DPAD: {
        int cx = x + r;
        fillCircle(cx, cy, r, bg);
        Color c = rgb(0xc8d2f0);
        fillRect(cx - 3, cy - 10, 6, 20, c);
        fillRect(cx - 10, cy - 3, 20, 6, c);
        w = r * 2;
        break;
    }
    default: {
        const char* txt = g == GLYPH_L1 ? "L1" : g == GLYPH_R1 ? "R1" : g == GLYPH_L2 ? "L2" : g == GLYPH_R2 ? "R2" : g == GLYPH_TOUCH ? "TOUCHPAD" : "OPTIONS";
        int tw = textWidth(txt, 17, FONT_BOLD);
        w = tw + 22;
        fillRoundRect(x, cy - r, w, r * 2, 9, bg);
        drawText(txt, x + 11, cy - lineHeight(17, FONT_BOLD) / 2, 17, FONT_BOLD, rgb(0xc8d2f0));
        break;
    }
    }
    int lh = lineHeight(22, FONT_REGULAR);
    int tw = drawText(label, x + w + 10, cy - lh / 2, 22, FONT_REGULAR, textColor);
    return w + 10 + tw;
}
