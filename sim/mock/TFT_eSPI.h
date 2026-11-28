// Программный TFT_eSPI: кадр RGB565 в памяти, шрифты 1/2/4 из самой библиотеки.
// Нужен симулятору и сборке под Linux (Raspberry Pi Zero 2W).
#pragma once
#ifdef BB_LINUX
#include "arduino_linux.h"     // linux/hal: тот же рендер, но кадр уходит во framebuffer
#else
#include "sim_core.h"
#endif

#include <Fonts/glcdfont.c>
#include <Fonts/Font16.h>
#include <Fonts/Font32rle.h>

enum { TL_DATUM, TC_DATUM, TR_DATUM, ML_DATUM, MC_DATUM, MR_DATUM, BL_DATUM, BC_DATUM, BR_DATUM };

inline int simW = 320, simH = 240;      // размер экрана задаёт sim.cpp

class TFT_eSPI {
public:
  int W = 320, H = 240;
  std::vector<uint16_t> fb;
  bool swapStore = false;               // спрайт 16 бит хранит байты переставленными
  uint16_t textcolor = 0xFFFF, textbgcolor = 0xFFFF;
  int textsize = 1, datum = TL_DATUM, padding = 0;

  TFT_eSPI() {}
  virtual ~TFT_eSPI() {}

  void init() { W = simW; H = simH; fb.assign(W * H, 0); }
  void setRotation(int) {}
  int width() const { return W; }
  int height() const { return H; }
  void setSwapBytes(bool) {}

  uint16_t getP(int x, int y) const {
    uint16_t v = fb[y * W + x];
    return swapStore ? (uint16_t)((v >> 8) | (v << 8)) : v;
  }
  bool dirty = false;
  void drawPixel(int x, int y, uint16_t c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    dirty = true;
    fb[y * W + x] = swapStore ? (uint16_t)((c >> 8) | (c << 8)) : c;
  }
  void fillRect(int x, int y, int w, int h, uint16_t c) {
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++) drawPixel(x + i, y + j, c);
  }
  void fillScreen(uint16_t c) { fillRect(0, 0, W, H, c); }
  void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void drawFastVLine(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c) {
    drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c);
    drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c);
  }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
      drawPixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void fillCircle(int cx, int cy, int r, uint16_t c) {
    for (int y = -r; y <= r; y++)
      for (int x = -r; x <= r; x++)
        if (x * x + y * y <= r * r + r) drawPixel(cx + x, cy + y, c);
  }
  void drawCircle(int cx, int cy, int r, uint16_t c) {
    int f = 1 - r, ddx = 1, ddy = -2 * r, x = 0, y = r;
    drawPixel(cx, cy + r, c); drawPixel(cx, cy - r, c); drawPixel(cx + r, cy, c); drawPixel(cx - r, cy, c);
    while (x < y) {
      if (f >= 0) { y--; ddy += 2; f += ddy; }
      x++; ddx += 2; f += ddx;
      drawPixel(cx + x, cy + y, c); drawPixel(cx - x, cy + y, c); drawPixel(cx + x, cy - y, c); drawPixel(cx - x, cy - y, c);
      drawPixel(cx + y, cy + x, c); drawPixel(cx - y, cy + x, c); drawPixel(cx + y, cy - x, c); drawPixel(cx - y, cy - x, c);
    }
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    int minx = min(x0, min(x1, x2)), maxx = max(x0, max(x1, x2));
    int miny = min(y0, min(y1, y2)), maxy = max(y0, max(y1, y2));
    for (int y = miny; y <= maxy; y++)
      for (int x = minx; x <= maxx; x++) {
        int a = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);
        int b = (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1);
        int d = (x0 - x2) * (y - y2) - (y0 - y2) * (x - x2);
        if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) drawPixel(x, y, c);
      }
  }
  void pushImage(int x, int y, int w, int h, const uint16_t *d) {
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++) drawPixel(x + i, y + j, d[j * w + i]);
  }
  uint16_t alphaBlend(uint8_t alpha, uint16_t fgc, uint16_t bgc) {
    uint32_t rxb = bgc & 0xF81F;
    rxb += ((fgc & 0xF81F) - rxb) * (alpha >> 2) >> 6;
    uint32_t xgx = bgc & 0x07E0;
    xgx += ((fgc & 0x07E0) - xgx) * alpha >> 8;
    return (rxb & 0xF81F) | (xgx & 0x07E0);
  }

  // ------------------------------------------------------------ текст
  void setTextColor(uint16_t c) { textcolor = textbgcolor = c; }
  void setTextColor(uint16_t c, uint16_t b) { textcolor = c; textbgcolor = b; }
  void setTextPadding(int p) { padding = p; }
  void setTextDatum(int d) { datum = d; }
  void setTextSize(int s) { textsize = max(1, s); }

  int charWidth(unsigned char ch, int font) {
    if (font == 1) return 6 * textsize;
    if (ch < 32 || ch > 127) return 0;
    if (font == 2) return widtbl_f16[ch - 32] * textsize;
    if (font == 4) return widtbl_f32[ch - 32] * textsize;
    return 0;
  }
  int textWidth(const char *s, int font = 1) {
    int w = 0;
    for (; *s; s++) w += charWidth((unsigned char)*s, font);
    return w;
  }
  int fontHeight(int font) { return (font == 1 ? 8 : font == 2 ? 16 : 26) * textsize; }

  void drawChar(unsigned char ch, int x, int y, int fnt) {
    bool opaque = textcolor != textbgcolor;
    int s = textsize;
    if (fnt == 1) {
      for (int col = 0; col < 6; col++) {
        uint8_t line = col < 5 ? font[ch * 5 + col] : 0;
        for (int row = 0; row < 8; row++) {
          bool on = line & (1 << row);
          if (on) fillRect(x + col * s, y + row * s, s, s, textcolor);
          else if (opaque) fillRect(x + col * s, y + row * s, s, s, textbgcolor);
        }
      }
      return;
    }
    if (ch < 32 || ch > 127) return;
    int idx = ch - 32;
    if (fnt == 2) {
      int width = widtbl_f16[idx], height = chr_hgt_f16;
      int bw = (width + 6) / 8;
      const uint8_t *d = chrtbl_f16[idx];
      for (int i = 0; i < height; i++)
        for (int px = 0; px < width; px++) {
          int k = px / 8;
          bool on = k < bw && (d[bw * i + k] & (0x80 >> (px & 7)));
          if (on) fillRect(x + px * s, y + i * s, s, s, textcolor);
          else if (opaque) fillRect(x + px * s, y + i * s, s, s, textbgcolor);
        }
      return;
    }
    if (fnt == 4) {
      int width = widtbl_f32[idx], height = chr_hgt_f32;
      const uint8_t *d = chrtbl_f32[idx];
      int total = width * height, pc = 0;
      while (pc < total) {
        uint8_t b = *d++;
        bool on = b & 0x80;
        int run = (b & 0x7F) + 1;
        while (run-- && pc < total) {
          int px = pc % width, py = pc / width;
          if (on) fillRect(x + px * s, y + py * s, s, s, textcolor);
          else if (opaque) fillRect(x + px * s, y + py * s, s, s, textbgcolor);
          pc++;
        }
      }
    }
  }

  int drawString(const char *str, int x, int y, int font = 1) {
    int w = textWidth(str, font), h = fontHeight(font);
    int col = datum % 3, row = datum / 3;
    if (col == 1) x -= w / 2;
    else if (col == 2) x -= w;
    if (row == 1) y -= h / 2;
    else if (row == 2) y -= h;
    if (padding > w && textcolor != textbgcolor) {
      int extra = padding - w;
      if (col == 0) fillRect(x + w, y, extra, h, textbgcolor);
      else if (col == 1) { fillRect(x - extra / 2, y, extra / 2, h, textbgcolor); fillRect(x + w, y, extra - extra / 2, h, textbgcolor); }
      else fillRect(x - extra, y, extra, h, textbgcolor);
    }
    int cx = x;
    for (const char *p = str; *p; p++) {
      drawChar((unsigned char)*p, cx, y, font);
      cx += charWidth((unsigned char)*p, font);
    }
    return w;
  }
};

class TFT_eSprite : public TFT_eSPI {
  TFT_eSPI *parent;
public:
  explicit TFT_eSprite(TFT_eSPI *p) : parent(p) {}
  void setColorDepth(int) {}
  void *createSprite(int w, int h) {
    W = w; H = h;
    swapStore = true;
    fb.assign(W * H, 0);
    return fb.data();
  }
  void fillSprite(uint16_t c) { fillRect(0, 0, W, H, c); }
  void *getPointer() { return fb.data(); }
  void pushSprite(int x, int y) {
    for (int j = 0; j < H; j++)
      for (int i = 0; i < W; i++) parent->drawPixel(x + i, y + j, getP(i, j));
  }
  bool pushSprite(int tx, int ty, int sx, int sy, int sw, int sh) {
    for (int j = 0; j < sh; j++)
      for (int i = 0; i < sw; i++)
        if (sx + i < W && sy + j < H) parent->drawPixel(tx + i, ty + j, getP(sx + i, sy + j));
    return true;
  }
};
