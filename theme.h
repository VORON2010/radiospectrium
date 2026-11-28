// Темы. Цвета — переменные, applyTheme() переписывает их и пересобирает палитры.
#pragma once

#define RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

struct Rgb { uint8_t r, g, b; };
struct HeatStop { float p; uint8_t r, g, b; };

struct Theme {
  const char *name;
  Rgb bg, panel, panel2, grid, dim, text, white, accent, warn, amber, peak, peakd, avg, wifi, ble, nrfbg, row, shadow;
  Rgb sub, gps, pkt;
  Rgb bgTop, bgLow, tintTop, tintLow;
  HeatStop heat[8];
  bool light;
};

const Theme THEMES[] = {
  { "Graphite",
    {5, 7, 11}, {15, 19, 27}, {25, 31, 43}, {34, 41, 56}, {100, 110, 128}, {196, 202, 212}, {236, 238, 242},
    {92, 196, 128}, {226, 86, 64}, {224, 172, 70}, {214, 218, 226}, {120, 126, 138}, {76, 156, 232},
    {72, 182, 206}, {178, 112, 222}, {17, 42, 52}, {9, 12, 18}, {0, 0, 0},
    {230, 130, 96}, {120, 200, 220}, {200, 190, 90},
    {5, 7, 11}, {14, 19, 31}, {8, 11, 18}, {18, 27, 45},
    {{0.00f, 4, 6, 16}, {0.12f, 16, 22, 84}, {0.30f, 22, 92, 156}, {0.48f, 30, 168, 150},
     {0.64f, 120, 200, 76}, {0.78f, 230, 194, 56}, {0.90f, 236, 124, 40}, {1.00f, 222, 48, 42}},
    false },
  // красный на чёрном: не слепит в темноте
  { "Night",
    {0, 0, 0}, {14, 4, 4}, {28, 8, 8}, {40, 12, 12}, {120, 40, 36}, {196, 72, 60}, {232, 104, 84},
    {222, 84, 56}, {255, 150, 60}, {200, 110, 50}, {220, 96, 80}, {120, 40, 36}, {180, 60, 50},
    {200, 80, 70}, {170, 60, 90}, {36, 8, 8}, {7, 2, 2}, {0, 0, 0},
    {230, 120, 60}, {200, 90, 80}, {210, 100, 60},
    {0, 0, 0}, {14, 3, 3}, {6, 1, 1}, {22, 5, 5},
    {{0.00f, 0, 0, 0}, {0.15f, 30, 2, 2}, {0.35f, 80, 8, 6}, {0.55f, 140, 20, 12},
     {0.70f, 190, 44, 20}, {0.82f, 226, 80, 30}, {0.92f, 246, 130, 50}, {1.00f, 255, 190, 90}},
    false },
  // монохромный зелёный, как старый осциллограф
  { "Phosphor",
    {2, 6, 3}, {6, 18, 9}, {10, 30, 15}, {16, 44, 22}, {60, 130, 76}, {130, 220, 150}, {190, 250, 200},
    {120, 240, 140}, {240, 210, 90}, {170, 220, 110}, {170, 250, 180}, {60, 130, 76}, {90, 200, 160},
    {100, 220, 170}, {150, 230, 120}, {8, 36, 16}, {4, 12, 6}, {0, 0, 0},
    {200, 230, 110}, {120, 230, 200}, {160, 240, 140},
    {2, 6, 3}, {6, 20, 9}, {4, 12, 6}, {9, 30, 14},
    {{0.00f, 1, 4, 2}, {0.15f, 4, 30, 12}, {0.35f, 10, 70, 30}, {0.55f, 30, 120, 50},
     {0.70f, 60, 170, 80}, {0.82f, 110, 210, 120}, {0.92f, 170, 240, 170}, {1.00f, 230, 255, 230}},
    false },
  // светлая, для улицы днём
  { "Paper",
    {232, 230, 224}, {214, 211, 203}, {198, 194, 184}, {186, 182, 172}, {112, 110, 104}, {44, 46, 52}, {12, 14, 18},
    {30, 130, 70}, {196, 52, 36}, {170, 110, 20}, {40, 42, 48}, {150, 146, 138}, {36, 96, 186},
    {20, 120, 150}, {130, 60, 170}, {200, 214, 214}, {222, 220, 213}, {255, 255, 255},
    {180, 80, 40}, {30, 110, 140}, {120, 110, 20},
    {232, 230, 224}, {218, 215, 207}, {226, 228, 226}, {206, 212, 214},
    {{0.00f, 240, 238, 230}, {0.12f, 190, 200, 220}, {0.30f, 110, 150, 210}, {0.48f, 40, 130, 160},
     {0.64f, 60, 150, 70}, {0.78f, 200, 150, 20}, {0.90f, 210, 90, 20}, {1.00f, 180, 30, 30}},
    true },
};
const int THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);

uint16_t C_BG, C_PANEL, C_PANEL2, C_GRID, C_DIM, C_TEXT, C_WHITE, C_ACCENT, C_WARN, C_AMBER;
uint16_t C_PEAK, C_PEAKD, C_AVG, C_WIFI, C_BLE, C_NRFBG, C_ROW, C_SHADOW, C_SUB, C_GPS, C_PKT;
uint8_t BG_TOP[3], BG_LOW[3], TINT_TOP[3], TINT_LOW[3];
uint16_t heat[256];
uint16_t NET_COLS[8];
const Theme *theme = &THEMES[0];

inline uint16_t rgb(const Rgb &c) { return RGB(c.r, c.g, c.b); }

// смешивание RGB565 без TFT_eSPI, чтобы работало и до init
uint16_t mix(uint16_t fg, uint16_t bg, uint8_t a) {
  uint32_t rxb = bg & 0xF81F;
  rxb += ((fg & 0xF81F) - rxb) * (a >> 2) >> 6;
  uint32_t xgx = bg & 0x07E0;
  xgx += ((fg & 0x07E0) - xgx) * a >> 8;
  return (rxb & 0xF81F) | (xgx & 0x07E0);
}

void applyTheme(int id) {
  if (id < 0 || id >= THEME_COUNT) id = 0;
  theme = &THEMES[id];
  const Theme &t = *theme;
  C_BG = rgb(t.bg); C_PANEL = rgb(t.panel); C_PANEL2 = rgb(t.panel2); C_GRID = rgb(t.grid);
  C_DIM = rgb(t.dim); C_TEXT = rgb(t.text); C_WHITE = rgb(t.white); C_ACCENT = rgb(t.accent);
  C_WARN = rgb(t.warn); C_AMBER = rgb(t.amber); C_PEAK = rgb(t.peak); C_PEAKD = rgb(t.peakd);
  C_AVG = rgb(t.avg); C_WIFI = rgb(t.wifi); C_BLE = rgb(t.ble); C_NRFBG = rgb(t.nrfbg);
  C_ROW = rgb(t.row); C_SHADOW = rgb(t.shadow); C_SUB = rgb(t.sub); C_GPS = rgb(t.gps); C_PKT = rgb(t.pkt);
  memcpy(BG_TOP, &t.bgTop, 3); memcpy(BG_LOW, &t.bgLow, 3);
  memcpy(TINT_TOP, &t.tintTop, 3); memcpy(TINT_LOW, &t.tintLow, 3);

  const HeatStop *st = t.heat;
  for (int i = 0; i < 256; i++) {
    float p = i / 255.0f;
    int k = 0;
    while (k < 6 && p > st[k + 1].p) k++;
    float f = constrain((p - st[k].p) / (st[k + 1].p - st[k].p), 0.0f, 1.0f);
    heat[i] = RGB((uint8_t)(st[k].r + (st[k + 1].r - st[k].r) * f),
                  (uint8_t)(st[k].g + (st[k + 1].g - st[k].g) * f),
                  (uint8_t)(st[k].b + (st[k + 1].b - st[k].b) * f));
  }

  const uint16_t base[8] = {
    RGB(96, 206, 128), RGB(86, 162, 236), RGB(232, 184, 70), RGB(206, 110, 206),
    RGB(90, 204, 204), RGB(234, 126, 86), RGB(176, 206, 86), RGB(156, 146, 236)
  };
  for (int i = 0; i < 8; i++) {
    if (t.light) NET_COLS[i] = mix(base[i], RGB(0, 0, 0), 150);
    else if (id == 1) NET_COLS[i] = mix(base[i], C_WARN, 60);
    else if (id == 2) NET_COLS[i] = mix(base[i], C_ACCENT, 90);
    else NET_COLS[i] = base[i];
  }
}
