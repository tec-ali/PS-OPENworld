// Small 2D drawing layer that writes straight into the window surface
// (no SDL_Renderer; the console's SDL software renderer hangs):
// anti-aliased rounded rectangles, stb_truetype text with a glyph cache,
// simple vector icons and controller button glyphs.
#pragma once

#include <SDL2/SDL.h>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct Color {
    uint8_t r, g, b, a;
    constexpr Color(uint8_t r_ = 0, uint8_t g_ = 0, uint8_t b_ = 0, uint8_t a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}
    Color alpha(uint8_t na) const { return Color(r, g, b, (uint8_t)(a * na / 255)); }
};

Color rgb(uint32_t hex, uint8_t a = 255);
Color mix(Color a, Color b, float t);

enum FontId { FONT_REGULAR = 0, FONT_SEMIBOLD = 1, FONT_BOLD = 2, FONT_COUNT };

enum Align { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };

enum Icon {
    ICON_GLOBE, ICON_DOWNLOAD, ICON_FOLDER, ICON_FILE, ICON_PKG, ICON_SETTINGS, ICON_LINK,
    ICON_BACK, ICON_STAR, ICON_TRASH, ICON_CHECK, ICON_WARN, ICON_PAUSE, ICON_LOCK, ICON_UNLOCK,
    ICON_HOME, ICON_DRIVE,
};

enum PadGlyph { GLYPH_CROSS, GLYPH_CIRCLE, GLYPH_SQUARE, GLYPH_TRIANGLE, GLYPH_L1, GLYPH_R1,
                GLYPH_L2, GLYPH_R2, GLYPH_OPTIONS, GLYPH_DPAD, GLYPH_TOUCH };

class Gfx {
public:
    bool init(SDL_Surface* target, const std::string& fontDir);
    void shutdown();

    int width() const { return w_; }
    // Draw the Cross and Circle glyphs swapped (consoles where Circle confirms).
    void setSwapConfirm(bool on) { swapConfirm_ = on; }
    int height() const { return h_; }

    void clear(Color c);
    void fillRect(int x, int y, int w, int h, Color c);
    void fillRoundRect(int x, int y, int w, int h, int r, Color c);
    void strokeRoundRect(int x, int y, int w, int h, int r, int thickness, Color c);
    void fillCircle(int cx, int cy, int r, Color c);
    void strokeCircle(int cx, int cy, int r, int thickness, Color c);
    void line(int x1, int y1, int x2, int y2, int thickness, Color c);
    void verticalGradient(int x, int y, int w, int h, Color top, Color bottom);
    void horizontalGradient(int x, int y, int w, int h, int r, Color left, Color right);
    void shadow(int x, int y, int w, int h, int r, int spread, uint8_t alpha);
    void arc(int cx, int cy, int r, int thickness, float startDeg, float sweepDeg, Color c);

    // Text: y is the top of the line box.
    int  drawText(const std::string& text, int x, int y, int size, FontId font, Color c,
                  int maxWidth = 0, Align align = ALIGN_LEFT);
    int  textWidth(const std::string& text, int size, FontId font);
    int  lineHeight(int size, FontId font);
    std::string ellipsize(const std::string& text, int size, FontId font, int maxWidth, bool middle = false);
    // Word-wraps text into lines that fit `maxWidth`.
    std::vector<std::string> wrap(const std::string& text, int size, FontId font, int maxWidth, int maxLines = 0);

    void icon(Icon ic, int cx, int cy, int size, Color c);
    // Draws a controller button glyph with a label, returns the total width.
    int  hint(PadGlyph g, const std::string& label, int x, int cy, Color textColor);

    void setClip(int x, int y, int w, int h);
    void clearClip();

    // Optional trace callback (used for startup diagnostics).
    std::function<void(const std::string&)> trace;

private:
    // White image with per-pixel alpha (glyphs, circles); tinted when drawn.
    struct AlphaTex {
        int w = 0, h = 0;
        std::vector<uint8_t> a;
    };
    struct Glyph {
        AlphaTex* tex = nullptr;
        int w = 0, h = 0, left = 0, top = 0, advance = 0;
    };
    struct FaceInfo;

    FaceInfo* face(FontId f, int size);
    const Glyph& glyph(FontId f, int size, uint32_t cp);
    AlphaTex* circleTex(int r);
    // Blends part of `t` (from sx,sy, size w x h) tinted with `c` at dx,dy.
    void blit(const AlphaTex* t, int sx, int sy, int dx, int dy, int w, int h, Color c);
    void blendSpan(uint32_t* row, int n, Color c, int alpha);

    SDL_Surface* surf_ = nullptr;
    int w_ = 0, h_ = 0;
    bool swapConfirm_ = false;
    int clipX_ = 0, clipY_ = 0, clipW_ = 0, clipH_ = 0;
    int rs_ = 16, gs_ = 8, bs_ = 0;
    uint32_t amask_ = 0;
    std::vector<std::string> fontPaths_;
    // Fonts are rasterised with the bundled stb_truetype (the console's
    // system FreeType library stalls after a number of glyphs).
    std::vector<unsigned char> fontData_[3];
    void* fonts_[3] = {nullptr, nullptr, nullptr}; // stbtt_fontinfo*
    void* font(int f);
    std::map<uint64_t, FaceInfo*> faces_;
    std::map<uint64_t, Glyph> glyphs_;
    std::map<int, AlphaTex*> circles_;
};

// Decodes the next UTF-8 code point (invalid bytes become U+FFFD).
uint32_t utf8Next(const std::string& s, size_t& i);
