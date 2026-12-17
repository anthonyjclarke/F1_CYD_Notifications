#pragma once
// Pixel-accurate host stand-in for the parts of TFT_eSPI 2.5.43 the renderer uses.
// Free-font metrics, datum handling and glyph drawing follow TFT_eSPI.cpp
// (setFreeFont, textWidth, drawString, drawChar); round rects follow fillCircleHelper.
#include "Arduino.h"
#include <cstdint>
#include <cstring>
#include <vector>

// Same layout as TFT_eSPI's Fonts/GFXFF/gfxfont.h (which, with LOAD_GFXFF, includes every font)
typedef struct { uint32_t bitmapOffset; uint8_t width, height, xAdvance; int8_t xOffset, yOffset; } GFXglyph;
typedef struct { uint8_t* bitmap; GFXglyph* glyph; uint16_t first, last; uint8_t yAdvance; } GFXfont;
#include <Fonts/GFXFF/FreeSans9pt7b.h>
#include <Fonts/GFXFF/FreeSans12pt7b.h>
#include <Fonts/GFXFF/FreeSansBold9pt7b.h>
#include <Fonts/GFXFF/FreeSansBold12pt7b.h>
#include <Fonts/GFXFF/FreeMonoBold24pt7b.h>

#define TFT_BLACK 0x0000
#define TFT_WHITE 0xFFFF
#define TL_DATUM 0
#define TC_DATUM 1
#define TR_DATUM 2
#define ML_DATUM 3
#define MC_DATUM 4
#define MR_DATUM 5
#define BL_DATUM 6
#define BC_DATUM 7
#define BR_DATUM 8

class TFT_eSPI {
public:
    static constexpr int W = 320, H = 240;
    std::vector<uint16_t> pixels = std::vector<uint16_t>(W * H, 0);

    void init() {}
    void setRotation(int) {}
    void startWrite() {}
    void endWrite() {}
    bool getSwapBytes() const { return swap; }
    void setSwapBytes(bool value) { swap = value; }
    int width() const { return W; }
    int height() const { return H; }

    void setTextDatum(uint8_t d) { datum = d; }
    void setTextColor(uint16_t c) { fg = bg = c; }
    void setTextColor(uint16_t c, uint16_t b, bool = false) { fg = c; bg = b; }
    void setFreeFont(const GFXfont* f) {
        font = f;
        ab = bb = 0;
        uint16_t n = f->last - f->first;
        for (uint16_t c = 0; c < n; c++) {
            int8_t a = -f->glyph[c].yOffset;
            if (a > ab) ab = a;
            int8_t b = f->glyph[c].height - a;
            if (b > bb) bb = b;
        }
    }
    int fontHeight() const { return font ? font->yAdvance : 8; }
    int textWidth(const char* s) const {
        int w = 0;
        for (; *s; ++s) {
            const GFXglyph* g = glyph((uint8_t)*s);
            if (!g) continue;
            w += s[1] ? g->xAdvance : (g->xOffset + g->width);
        }
        return w;
    }
    int drawString(const char* s, int x, int y) {
        int cw = textWidth(s);
        int ch = ab;
        y += ch;
        if (datum == BL_DATUM || datum == BC_DATUM || datum == BR_DATUM) ch += bb;
        switch (datum) {
            case TC_DATUM: x -= cw / 2; break;
            case TR_DATUM: x -= cw; break;
            case ML_DATUM: y -= ch / 2; break;
            case MC_DATUM: x -= cw / 2; y -= ch / 2; break;
            case MR_DATUM: x -= cw; y -= ch / 2; break;
            case BL_DATUM: y -= ch; break;
            case BC_DATUM: x -= cw / 2; y -= ch; break;
            case BR_DATUM: x -= cw; y -= ch; break;
        }
        if (fg != bg && *s) {
            const GFXglyph* g = glyph((uint8_t)*s);
            int xo = g ? g->xOffset : 0;
            if (xo > 0) xo = 0; else cw -= xo;
            fillRect(x + xo, y - ab, cw, ab + bb, bg);
        }
        int sum = 0;
        for (; *s; ++s) {
            const GFXglyph* g = glyph((uint8_t)*s);
            if (!g) continue;
            drawGlyph(*g, x + sum, y);
            sum += g->xAdvance;
        }
        return sum;
    }

    void fillScreen(uint16_t c) { std::fill(pixels.begin(), pixels.end(), c); }
    void drawPixel(int x, int y, uint16_t c) {
        if (x >= 0 && x < W && y >= 0 && y < H) pixels[y * W + x] = c;
    }
    void fillRect(int x, int y, int w, int h, uint16_t c) {
        for (int yy = y; yy < y + h; ++yy)
            for (int xx = x; xx < x + w; ++xx) drawPixel(xx, yy, c);
    }
    void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
    void drawFastVLine(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
    void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
        fillRect(x, y + r, w, h - r - r, c);
        fillCircleHelper(x + r, y + h - r - 1, r, 1, w - r - r - 1, c);
        fillCircleHelper(x + r, y + r, r, 2, w - r - r - 1, c);
    }
    uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
        return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    }
    // PROGMEM assets hold the value to display when swapBytes is true; with it off the
    // ESP32 sends the other byte order. Both on-screen images are checked against captures.
    void pushImage(int x, int y, int w, int h, const uint16_t* data) {
        for (int yy = 0; yy < h; ++yy)
            for (int xx = 0; xx < w; ++xx) {
                uint16_t v = data[yy * w + xx];
                drawPixel(x + xx, y + yy, swap ? v : (uint16_t)((v << 8) | (v >> 8)));
            }
    }
    void readRect(int, int, int, int, uint16_t*) {}

private:
    const GFXfont* font = nullptr;
    int8_t ab = 0, bb = 0;
    uint8_t datum = TL_DATUM;
    uint16_t fg = TFT_WHITE, bg = TFT_WHITE;
    bool swap = false;

    const GFXglyph* glyph(uint8_t c) const {
        if (!font || c < font->first || c > font->last) return nullptr;
        return &font->glyph[c - font->first];
    }
    void drawGlyph(const GFXglyph& g, int x, int y) {
        const uint8_t* bm = font->bitmap;
        uint32_t bo = g.bitmapOffset;
        uint8_t bits = 0, bit = 0;
        for (int yy = 0; yy < g.height; ++yy)
            for (int xx = 0; xx < g.width; ++xx) {
                if (bit == 0) { bits = bm[bo++]; bit = 0x80; }
                if (bits & bit) drawPixel(x + g.xOffset + xx, y + g.yOffset + yy, fg);
                bit >>= 1;
            }
    }
    void fillCircleHelper(int x0, int y0, int r, uint8_t corner, int delta, uint16_t c) {
        int f = 1 - r, ddx = 1, ddy = -r - r, y = 0;
        delta++;
        while (y < r) {
            if (f >= 0) {
                if (corner & 1) drawFastHLine(x0 - y, y0 + r, y + y + delta, c);
                if (corner & 2) drawFastHLine(x0 - y, y0 - r, y + y + delta, c);
                r--; ddy += 2; f += ddy;
            }
            y++; ddx += 2; f += ddx;
            if (corner & 1) drawFastHLine(x0 - r, y0 + y, r + r + delta, c);
            if (corner & 2) drawFastHLine(x0 - r, y0 - y, r + r + delta, c);
        }
    }
};
