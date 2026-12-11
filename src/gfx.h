// Small 2D drawing layer on top of the SDL2 software renderer:
// anti-aliased rounded rectangles, FreeType text with a glyph cache,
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
                GLYPH_L2, GLYPH_R2, GLYPH_OPTIONS, GLYPH_DPAD };

class Gfx {
public:
    bool init(SDL_Surface* target, const std::string& fontDir);
    void shutdown();

    SDL_Renderer* renderer() { return ren_; }
    int width() const { return w_; }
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
    struct Glyph {
        SDL_Texture* tex = nullptr;
        int w = 0, h = 0, left = 0, top = 0, advance = 0;
    };
    struct FaceInfo;

    FaceInfo* face(FontId f, int size);
    const Glyph& glyph(FontId f, int size, uint32_t cp);
    SDL_Texture* circleTex(int r);

    SDL_Renderer* ren_ = nullptr;
    int w_ = 0, h_ = 0;
    void* ftlib_ = nullptr;
    std::vector<std::string> fontPaths_;
    // One FreeType face per font file, loaded into memory once; the pixel
    // size is switched on demand (the console's FreeType has little memory).
    std::vector<unsigned char> fontData_[3];
    void* ftFaces_[3] = {nullptr, nullptr, nullptr};
    int ftFaceSize_[3] = {0, 0, 0};
    void* sharedFace(int f, int size);
    std::map<uint64_t, FaceInfo*> faces_;
    std::map<uint64_t, Glyph> glyphs_;
    std::map<int, SDL_Texture*> circles_;
};

// Decodes the next UTF-8 code point (invalid bytes become U+FFFD).
uint32_t utf8Next(const std::string& s, size_t& i);
