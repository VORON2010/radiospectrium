// Общее для экрана: шапка со вкладками, подвал с подсказками, иконки, текст, палитры графиков.
#pragma once

TFT_eSPI tft;
TFT_eSprite chart(&tft);        // полоса 320x50, 16 бит: графики рисуются в два захода
bool chartOk = false;
int SW = 320, SHH = 240;        // размер экрана после поворота
bool big = true;                // 320x240 или маленький 160x128
bool dispOn = true;

const int HDR_H = 18;
const int FTR_Y = 229;
const int GX = 24, GW = CH_N * 2;       // график спектра: 2 пикселя на МГц
const int SY = 22, SH = 92;
const int WY = 142;                     // водопад, высота WH из nrf.h
const int SIDE_X = GX + GW + 4;         // правая колонка, 40 px
const int SIDE_W = 320 - SIDE_X;
const int CY = HDR_H, CHH = 100;        // графики на других экранах
const int STRIP = 50;                   // высота спрайта
const int BAND = 8;

uint16_t bandBuf[GW * BAND];
uint16_t edgeCol[SH];                   // яркая кромка огибающей
uint16_t fillCol[SH];                   // тёмная заливка под ней
uint16_t bgCol[SH][2];                  // фон графика, снизу светлее; два варианта под дизеринг
uint16_t bgTint[SH][2];                 // фон под каналами Wi-Fi 1/6/11
uint8_t  chZone[CH_N];

// плавный градиент на 16 битах: порог 2x2 Байера вместо ступенек
uint16_t ditherRGB(float r, float g, float b, int x, int y) {
  static const uint8_t bay[4] = {0, 2, 3, 1};
  float t = (bay[(y & 1) * 2 + (x & 1)] + 0.5f) / 4.0f;
  int ri = min(255, (int)(r + t * 8)), gi = min(255, (int)(g + t * 4)), bi = min(255, (int)(b + t * 8));
  return RGB(ri, gi, bi);
}

uint16_t gradAt(float k, int x, int y, const uint8_t *lo, const uint8_t *hi) {
  return ditherRGB(lo[0] + (hi[0] - lo[0]) * k, lo[1] + (hi[1] - lo[1]) * k, lo[2] + (hi[2] - lo[2]) * k, x, y);
}

void buildPalettes() {
  for (int y = 0; y < SH; y++) {
    uint16_t c = heat[70 + y * 185 / (SH - 1)];
    edgeCol[y] = c;
    fillCol[y] = mix(c, C_BG, 92);
    float k = 1 - y / (float)(SH - 1);
    for (int px = 0; px < 2; px++) {
      bgCol[y][px] = gradAt(k, px, y, BG_TOP, BG_LOW);
      bgTint[y][px] = gradAt(k, px, y, TINT_TOP, TINT_LOW);
    }
  }
  for (int ch = 0; ch < CH_N; ch++) {
    chZone[ch] = 0;
    for (int c : {1, 6, 11})
      if (abs(ch - wifiCenter(c)) <= 10) chZone[ch] = 1;
  }
}

void txt(const char *s, int x, int y, uint16_t fg, uint16_t bg = C_BG, int pad = 0, int font = 1) {
  tft.setTextColor(fg, bg);
  tft.setTextPadding(pad);
  tft.drawString(s, x, y, font);
  tft.setTextPadding(0);
}

void txtR(const char *s, int x, int y, uint16_t fg, uint16_t bg = C_BG, int pad = 0, int font = 1) {
  tft.setTextDatum(TR_DATUM);
  txt(s, x, y, fg, bg, pad, font);
  tft.setTextDatum(TL_DATUM);
}

void txtC(const char *s, int x, int y, uint16_t fg, uint16_t bg = C_BG, int pad = 0, int font = 1) {
  tft.setTextDatum(TC_DATUM);
  txt(s, x, y, fg, bg, pad, font);
  tft.setTextDatum(TL_DATUM);
}

// текст без фона, с тенью: читается поверх графика
void sprLabel(const char *s, int x, int y, uint16_t col) {
  chart.setTextColor(C_SHADOW);
  chart.drawString(s, x + 1, y + 1, 1);
  chart.setTextColor(col);
  chart.drawString(s, x, y, 1);
}

// подпись прямо в буфер полосы (шрифт 1 из TFT_eSPI), чтобы не мигала поверх графика
void bufText(uint16_t *buf, int bw, int rows, int y0, const char *s, int x, int y, uint16_t col, uint16_t shadow) {
  for (int pass = 0; pass < 2; pass++) {
    int ox = pass ? 0 : 1, oy = pass ? 0 : 1;
    uint16_t c = pass ? col : shadow;
    int cx = x;
    for (const char *p = s; *p; p++, cx += 6) {
      for (int col5 = 0; col5 < 5; col5++) {
        uint8_t line = pgm_read_byte(&font[(uint8_t)*p * 5 + col5]);
        for (int r = 0; r < 8; r++) {
          if (!(line & (1 << r))) continue;
          int px = cx + col5 + ox, py = y + r + oy - y0;
          if (px < 0 || px >= bw || py < 0 || py >= rows) continue;
          buf[py * bw + px] = c;
        }
      }
    }
  }
}

void signalBars(int x, int y, int rssi, uint16_t col, uint16_t bg) {
  int lit = rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : rssi >= -88 ? 1 : 0;
  for (int i = 0; i < 4; i++) {
    int h = 2 + i * 2;
    tft.fillRect(x + i * 3, y + 8 - h, 2, h, i < lit ? col : C_GRID);
    tft.fillRect(x + i * 3, y, 2, 8 - h, bg);
  }
}

void lockIcon(int x, int y, bool open, uint16_t col, uint16_t bg) {
  tft.fillRect(x, y, 7, 8, bg);
  tft.drawRect(x + 1 + (open ? 2 : 0), y, 4, 4, col);
  tft.fillRect(x, y + 3, 6, 5, col);
  tft.drawPixel(x + 2, y + 5, bg);
  tft.drawPixel(x + 3, y + 5, bg);
}

// иконки 9x9
const char *const ICONS[P_COUNT][9] = {
  { "####.####", "#..#.#..#", "#..#.#..#", "####.####", ".........", "####.####", "#..#.#..#", "#..#.#..#", "####.####" },
  { ".........", "...#.....", "..###....", "..###..#.", ".#####.#.", ".########", "#########", ".........", "#########" },
  { "....#....", "..#####..", ".#..#..#.", ".#.....#.", "####.####", ".#.....#.", ".#..#..#.", "..#####..", "....#...." },
  { "..#####..", ".#.....#.", "#.......#", "..#####..", ".#.....#.", "...###...", ".........", "....#....", "........." },
  { ".........", "#########", "##.....##", "#.#...#.#", "#..#.#..#", "#...#...#", "#.......#", "#########", "........." },
  { "....#....", "....##...", "..#.#.#..", "...###...", "....#....", "...###...", "..#.#.#..", "....##...", "....#...." },
  { "#.......#", "#..#.#..#", "#.#...#.#", "#.#.#.#.#", "#.#...#.#", "#..#.#..#", "#...#...#", "....#....", "...###..." },
  { "...###...", "..#####..", ".##...##.", ".##...##.", "..#####..", "..#####..", "...###...", "....#....", "........." },
  { ".......##", ".......##", "....##.##", "....##.##", ".##.##.##", ".##.##.##", ".##.##.##", ".##.##.##", "#########" },
  { ".#######.", "#.......#", "#.##.##.#", "#.##.##.#", "#.......#", "#.#...#.#", "#..###..#", "#.......#", ".#######." },
  { ".........", "..#####..", ".#.....#.", "#.#..#..#", "###.#.#.#", "#.#..#..#", "#.......#", ".##...##.", "........." },
  { "#.#######", ".........", "#.#######", ".........", "#.#####..", ".........", "#.#######", ".........", "#.####..." },
  { "...#.#...", ".#######.", "..#...#..", "##.....##", ".#..#..#.", "##.....##", "..#...#..", ".#######.", "...#.#..." },
};

uint16_t pageColor(int p) {
  switch (p) {
    case P_SPEC: return C_ACCENT;
    case P_HUNT: return C_WARN;
    case P_WIFI: return C_WIFI;
    case P_PKT: return C_PKT;
    case P_BLE: return C_BLE;
    case P_SUB: return C_SUB;
    case P_GPS: return C_GPS;
    case P_STATS: return C_AMBER;
    case P_PET: return C_ACCENT;
    case P_GAME: return C_AMBER;
    case P_LOG: return C_TEXT;
  }
  return C_TEXT;
}

void drawIcon(int id, int x, int y, uint16_t col, uint16_t bg, int sc = 1) {
  for (int r = 0; r < 9; r++)
    for (int c = 0; c < 9; c++)
      tft.fillRect(x + c * sc, y + r * sc, sc, sc, ICONS[id][r][c] == '#' ? col : bg);
}

// ---------------------------------------------------------------- шапка

int tabX[P_COUNT], tabW[P_COUNT];
int tabsEnd = 0;

void layoutTabs() {
  int on = 0;
  for (int i = 0; i < P_COUNT; i++) if (pageOn(i)) on++;
  int inact = on > 10 ? 12 : on > 7 ? 14 : 23, gap = on > 7 ? 1 : 2;
  int x = 3;
  for (int i = 0; i < P_COUNT; i++) {
    if (!pageOn(i)) { tabX[i] = -1; tabW[i] = 0; continue; }
    tabX[i] = x;
    tabW[i] = i == page ? 9 + 4 + strlen(PAGE_NAMES[i]) * 6 + (on > 10 ? 8 : 12) : inact;
    x += tabW[i] + gap;
  }
  tabsEnd = x;
}

void drawHeader() {
  layoutTabs();
  tft.fillRect(0, 0, SW, HDR_H, C_PANEL);
  tft.drawFastHLine(0, HDR_H - 1, SW, C_GRID);
  for (int i = 0; i < P_COUNT; i++) {
    if (tabX[i] < 0) continue;
    int x = tabX[i];
    if (i == page) {
      tft.fillRect(x, 2, tabW[i], HDR_H - 5, C_PANEL2);
      drawIcon(i, x + 6, 4, pageColor(i), C_PANEL2);
      txt(PAGE_NAMES[i], x + 19, 5, C_WHITE, C_PANEL2);
    } else {
      drawIcon(i, x + (tabW[i] - 9) / 2, 4, C_DIM, C_PANEL);
    }
  }
  tft.drawFastVLine(tabsEnd + 2, 4, HDR_H - 8, C_GRID);
}

void drawUnderline(int x, int w, uint16_t col) {
  tft.fillRect(0, HDR_H - 3, SW, 2, C_PANEL);
  tft.fillRect(x, HDR_H - 3, w, 2, col);
}

// подчёркивание переезжает со старой вкладки на новую
void slideUnderline(int ox, int ow, int nx, int nw, uint16_t col) {
  const int steps = 6;
  for (int s = 1; s < steps; s++) {
    float t = s / (float)steps;
    t = 1 - (1 - t) * (1 - t);
    drawUnderline(ox + (int)((nx - ox) * t), ow + (int)((nw - ow) * t), col);
    delay(12);
  }
  drawUnderline(nx, nw, col);
}

int bleActiveCount();

void drawHeaderStatus() {
  char b[28];
  bool roomCounters = tabsEnd < 168;
  if (roomCounters) {
    snprintf(b, sizeof(b), "%d", netCount);
    drawIcon(P_WIFI, 172, 4, mix(C_WIFI, C_PANEL, 170), C_PANEL);
    txt(b, 183, 5, C_TEXT, C_PANEL, 13);
    snprintf(b, sizeof(b), "%d", bleActiveCount());
    drawIcon(P_BLE, 197, 4, mix(C_BLE, C_PANEL, 190), C_PANEL);
    txt(b, 207, 5, C_TEXT, C_PANEL, 13);
  }

  // сообщение или пауза закрывают и часы, обычно — fps и часы
  bool wide = millis() < flashUntil || paused;
  uint16_t fg = C_DIM, bg = C_PANEL;
  if (millis() < flashUntil) { snprintf(b, sizeof(b), "%s", flashMsg); fg = C_BG; bg = flashCol ? flashCol : C_ACCENT; }
  else if (paused) { snprintf(b, sizeof(b), "PAUSED"); fg = C_WHITE; bg = C_WARN; }
  else if (cfg.useNrf && !nrfOk) { snprintf(b, sizeof(b), "NO nRF"); fg = C_WARN; }
  else if (gpsHasFix()) snprintf(b, sizeof(b), "GPS %d", gps.sats);
  else snprintf(b, sizeof(b), "%.0ffps", fps);
  int cw = wide ? 94 : 42;
  tft.fillRect(224, 3, cw, 11, bg);
  txtC(b, 224 + cw / 2, 5, fg, bg);
  if (wide) return;
  tft.fillRect(224 + cw, 3, 318 - 224 - cw, 11, C_PANEL);

  uint32_t s = gpsUtc();
  if (s) s = s % 86400;                  // по GPS — время UTC
  else s = millis() / 1000;
  fmtUptime(b, sizeof(b), s);
  txt(b, 269, 5, gpsUtc() ? C_GPS : C_TEXT, C_PANEL);
}

// ---------------------------------------------------------------- подвал

const char *footerHint = "";
bool footerAlert = false;

// подсказка вида "клавиша:действие|клавиша:действие", клавиши — как кнопки
void drawFooterText(const char *hint) {
  tft.fillRect(0, FTR_Y, SW, SHH - FTR_Y, C_PANEL);
  tft.drawFastHLine(0, FTR_Y, SW, C_GRID);
  int x = 4;
  char part[32];
  const char *p = hint;
  while (*p && x < SW - 10) {
    const char *end = strchr(p, '|');
    int len = end ? end - p : strlen(p);
    len = min(len, (int)sizeof(part) - 1);
    memcpy(part, p, len);
    part[len] = 0;
    char *colon = strchr(part, ':');
    if (colon) {
      *colon = 0;
      int kw = strlen(part) * 6 + 3;
      tft.fillRect(x, FTR_Y + 2, kw, 9, C_PANEL2);
      tft.drawFastHLine(x, FTR_Y + 10, kw, C_GRID);
      txt(part, x + 2, FTR_Y + 2, C_WHITE, C_PANEL2);
      x += kw + 3;
      txt(colon + 1, x, FTR_Y + 2, C_DIM, C_PANEL);
      x += strlen(colon + 1) * 6 + 8;
    } else {
      txt(part, x, FTR_Y + 2, C_DIM, C_PANEL);
      x += strlen(part) * 6 + 8;
    }
    p += len;
    if (*p == '|') p++;
  }
}

// подсказки зависят от того, чем управляют
const char *hintFor(const char *board, const char *keys) { return cfg.control == CTRL_BOARD || cfg.control == CTRL_WEB ? board : keys; }

void drawFooter(const char *hint) {
  footerHint = hint;
  footerAlert = false;
  if (big && dispOn) drawFooterText(hint);
}

void drawAlertFooter() {
  bool on = millis() < alertNow.until;
  if (on == footerAlert) return;
  footerAlert = on;
  if (!big) return;
  if (on) {
    tft.fillRect(0, FTR_Y, SW, SHH - FTR_Y, C_WARN);
    char b[56];
    snprintf(b, sizeof(b), "! %s", alertNow.text);
    txt(b, 4, FTR_Y + 2, C_WHITE, C_WARN);
  } else drawFooterText(footerHint);
}

// ---------------------------------------------------------------- карточки правой колонки

void sideCard(int y, int h, const char *label, uint16_t col) {
  tft.fillRect(SIDE_X, y, SIDE_W, h, C_PANEL);
  tft.fillRect(SIDE_X, y, 2, h, col);
  txt(label, SIDE_X + 5, y + 2, C_DIM, C_PANEL);
}

// полоска слева у карточки заодно и шкала: заполнена снизу на долю bar
void sideValue(int y, int h, const char *v, uint16_t col, float bar) {
  tft.fillRect(SIDE_X + 4, y + 11, SIDE_W - 5, h - 11, C_PANEL);
  tft.setTextColor(col);
  tft.drawString(v, SIDE_X + 5, y + 8, 2);
  int f = (int)(constrain(bar, 0.0f, 1.0f) * h + 0.5f);
  tft.fillRect(SIDE_X, y, 2, h - f, mix(col, C_PANEL, 56));
  tft.fillRect(SIDE_X, y + h - f, 2, f, col);
}

// ---------------------------------------------------------------- спрайт-полоса

// заливка столбца с прозрачностью прямо в буфере спрайта (там байты переставлены)
void sprBlendV(int x, int y0, int y1, uint16_t col, uint8_t a) {
  if (x < 0 || x >= 320) return;
  y0 = max(y0, 0);
  y1 = min(y1, STRIP - 1);
  uint16_t *buf = (uint16_t *)chart.getPointer();
  for (int y = y0; y <= y1; y++) {
    uint16_t &p = buf[y * 320 + x];
    uint16_t c = (p >> 8) | (p << 8);
    c = mix(col, c, a);
    p = (c >> 8) | (c << 8);
  }
}

void sprDottedH(int x0, int x1, int y, uint16_t c, int step = 3) {
  for (int x = x0; x <= x1; x += step) chart.drawPixel(x, y, c);
}

// фон графика: сверху в тёмный
void sprBackdrop(int yo, int top, int base) {
  chart.fillSprite(C_BG);
  for (int y = 0; y < STRIP; y++) {
    int gy = y + yo;
    if (gy < top || gy > base) continue;
    float k = (gy - top) / (float)(base - top);
    uint16_t c0 = gradAt(k, 0, gy, BG_TOP, BG_LOW), c1 = gradAt(k, 1, gy, BG_TOP, BG_LOW);
    for (int x = 22; x < 320; x++) chart.drawPixel(x, y, (x & 1) ? c1 : c0);
  }
}

// строки таблиц через одну чуть светлее
uint16_t rowBg(int i) { return (i & 1) ? C_ROW : C_BG; }

bool touchRead(int &x, int &y) {
#if HAS_TOUCH
  uint16_t tx, ty;
  if (!tft.getTouch(&tx, &ty)) return false;
  x = tx; y = ty;
  return true;
#else
  (void)x; (void)y;
  return false;
#endif
}
