// Экран питомца: лицо по настроению, уровень, что он уже «услышал», реплика.
#pragma once

int netCountNow() { return netCount; }
int bleCountNow() { return bleActiveCount(); }

bool petBlink = false;
int petLook = 0;                         // -1 влево, 0 прямо, 1 вправо
int petBob = 0;                          // покачивание на одну клетку
uint32_t petBlinkAt = 0, petLookAt = 0, petBobAt = 0, petFaceKey = 0xFFFFFFFF;

// Зверёк-приёмник 22x17 клеток, нарисован по клеточкам.
// # контур, o тело, h блик, d дырочки динамика, a кончики антенн
const int CR_W = 22, CR_H = 17;
const char *const CRITTER[CR_H] = {
  "....a............a....",
  ".....#..........#.....",
  "......#........#......",
  "....##############....",
  "...#oooooooooooooo#...",
  "..#ohhooooooooooooo#..",
  "..#ohoooooooooooooo#..",
  "..#oooooooooooooooo#..",
  "..#oooooooooooooooo#..",
  "..#oooooooooooooooo#..",
  "..#oooooooooooooooo#..",
  "..#oooooooooooooooo#..",
  "..#ooooooooooooodod#..",
  "..#oooooooooooooodo#..",
  "...#ooooooooooooo#....",
  "....##############....",
  ".....##........##.....",
};

// глаза 3x3 и рот 6x2, # — тёмные клетки
const char *const EYE_OPEN[3]   = { "##.", "##.", "##." };
const char *const EYE_SHUT[3]   = { "...", "...", "###" };
const char *const EYE_HAPPY[3]  = { "...", ".#.", "#.#" };
const char *const EYE_SLEEPY[3] = { "...", "###", "##." };
const char *const EYE_BORED[3]  = { "...", "###", "..." };
const char *const EYE_WIDE[3]   = { "###", "#.#", "###" };

const char *const MOUTHS[MOOD_COUNT][2] = {
  { "......", "..##.." },   // спит
  { "......", "..##.." },   // сонный
  { "......", "..###." },   // скучает, рот набок
  { ".#..#.", "..##.." },   // спокоен
  { "..##..", "..##.." },   // любопытно
  { "#....#", ".####." },   // рад
  { "######", ".####." },   // в восторге
  { "#.#.#.", ".#.#.#" },   // тревожится
};

uint16_t petBody(int mood) {
  uint16_t base = mix(C_ACCENT, C_PANEL, 175);
  if (mood == MOOD_ALERT) base = mix(C_AMBER, C_PANEL, 190);
  else if (mood == MOOD_SLEEP || mood == MOOD_SLEEPY || mood == MOOD_BORED) base = mix(C_ACCENT, C_DIM, 110);
  return base;
}

uint16_t moodColor(int m) {
  switch (m) {
    case MOOD_ALERT: return C_WARN;
    case MOOD_HAPPY: case MOOD_EXCITED: return C_ACCENT;
    case MOOD_SLEEP: case MOOD_SLEEPY: case MOOD_BORED: return C_DIM;
  }
  return C_TEXT;
}

// x0, y0 — левый верхний угол; sc — размер клетки в пикселях
void drawCritter(TFT_eSPI &g, int x0, int y0, int sc, int mood, bool blink, int look, bool glow) {
  uint16_t body = petBody(mood);
  uint16_t ink = RGB(18, 20, 26);
  uint16_t line = mix(body, ink, 70);
  uint16_t hi = mix(RGB(255, 255, 255), body, 110);
  uint16_t dark = mix(ink, body, 70);
  uint16_t tip = glow ? C_AMBER : mix(body, ink, 150);
  auto px = [&](int c, int r, uint16_t col) { g.fillRect(x0 + c * sc, y0 + r * sc, sc, sc, col); };
  for (int r = 0; r < CR_H; r++)
    for (int c = 0; c < CR_W; c++) {
      char ch = CRITTER[r][c];
      if (ch == '#') px(c, r, line);
      else if (ch == 'o') px(c, r, body);
      else if (ch == 'h') px(c, r, hi);
      else if (ch == 'd') px(c, r, dark);
      else if (ch == 'a') px(c, r, tip);
    }
  const char *const *el;
  const char *const *er;
  switch (mood) {
    case MOOD_SLEEP: el = er = EYE_SHUT; break;
    case MOOD_SLEEPY: el = er = EYE_SLEEPY; break;
    case MOOD_BORED: el = er = EYE_BORED; break;
    case MOOD_HAPPY: case MOOD_EXCITED: el = er = EYE_HAPPY; break;
    case MOOD_ALERT: el = er = EYE_WIDE; break;
    case MOOD_CURIOUS: el = EYE_OPEN; er = EYE_WIDE; break;   // один глаз шире: присматривается
    default: el = er = EYE_OPEN;
  }
  if (blink && el == EYE_OPEN) el = EYE_SHUT;
  if (blink && er == EYE_OPEN) er = EYE_SHUT;
  // открытые глаза смотрят туда же, куда look
  int lx = 6 + (el == EYE_OPEN ? look : 0), rx = 13 + (er == EYE_OPEN ? look : 0);
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++) {
      if (el[r][c] == '#') px(lx + c, 7 + r, ink);
      if (er[r][c] == '#') px(rx + c, 7 + r, ink);
    }
  if (el == EYE_OPEN) px(lx, 7, hi);       // блик
  if (er == EYE_OPEN) px(rx, 7, hi);
  for (int r = 0; r < 2; r++)
    for (int c = 0; c < 6; c++)
      if (MOUTHS[mood][r][c] == '#') px(8 + c, 10 + r, ink);
  if (mood == MOOD_HAPPY || mood == MOOD_EXCITED) {
    uint16_t pink = mix(RGB(230, 110, 110), body, 150);
    px(4, 10, pink); px(5, 10, pink);
    px(15, 10, pink); px(16, 10, pink);
  }
}

void petAnimate() {
  uint32_t now = millis();
  if (!petBlink && now - petBlinkAt > 3800 + (now / 7) % 1900) { petBlink = true; petBlinkAt = now; }
  else if (petBlink && now - petBlinkAt > 140) { petBlink = false; petBlinkAt = now; }
  if (now - petLookAt > 2600) { petLookAt = now; petLook = (int)((now / 2600) * 7 % 3) - 1; }
  uint32_t period = petMood == MOOD_SLEEP ? 1600 : petMood == MOOD_EXCITED ? 300 : 700;
  if (now - petBobAt > period) { petBobAt = now; petBob ^= 1; }
}

bool petGlow() { return petLastNews && millis() - petLastNews < 2500; }

// ---------------------------------------------------------------- 320x240

const int PF_X = 6, PF_Y = 24, PF_W = 150, PF_H = 120;

char petShown[64] = "";
uint32_t petSmallKey = 0xFFFFFFFF;

void drawPetChrome() {
  drawFooter(hintFor("click:next|2x:talk|hold:pause", "OK:talk|up/dn:page|back:menu"));
  petFaceKey = petSmallKey = 0xFFFFFFFF;
  petShown[0] = 0;
}

// зверёк рисуется в спрайт полосами — без мерцания; key — чтобы не перерисовывать то же самое
void petFaceAt(int x, int y, int w, int h, int sc, uint32_t &lastKey) {
  bool glow = petGlow();
  uint32_t key = petMood | (petBlink << 4) | ((petLook + 1) << 5) | (petBob << 7) | (glow << 8) | ((uint32_t)theme->name[0] << 9);
  if (key == lastKey || !chartOk) return;
  lastKey = key;
  int cx0 = (w - CR_W * sc) / 2, cy0 = (h - CR_H * sc) / 2 - sc + petBob * sc;
  int shadowY = (h - CR_H * sc) / 2 - sc + CR_H * sc + sc / 2;
  for (int yo = 0; yo < h; yo += STRIP) {
    int hh = min(STRIP, h - yo);
    chart.fillRect(0, 0, w, STRIP, C_PANEL);
    if (yo == 0) chart.drawFastHLine(3, 0, w - 6, C_GRID);
    if (yo + hh >= h) chart.drawFastHLine(3, h - 1 - yo, w - 6, C_GRID);
    chart.drawFastVLine(0, max(0, 3 - yo), hh, C_GRID);
    chart.drawFastVLine(w - 1, max(0, 3 - yo), hh, C_GRID);
    chart.fillRect(cx0 + 5 * sc, shadowY - yo, 12 * sc, max(1, sc / 2), mix(C_BG, C_PANEL, 140));   // тень под ногами
    TFT_eSPI &g = chart;
    drawCritter(g, cx0, cy0 - yo, sc, petMood, petBlink, petLook, glow);
    if (petMood == MOOD_SLEEP || petMood == MOOD_SLEEPY) {
      chart.setTextColor(C_DIM);
      chart.drawString("z", cx0 + CR_W * sc - sc, cy0 + 2 * sc - yo, 2);
      chart.drawString("z", cx0 + CR_W * sc + sc, cy0 - yo, 1);
    }
    chart.pushSprite(x, y + yo, 0, 0, w, hh);
  }
}

void drawPetFace() { petFaceAt(PF_X, PF_Y, PF_W, PF_H, 6, petFaceKey); }

void drawPetStats() {
  char b[48];
  const int x = 166, w = 150;
  int lvl = petLevel(pet.xp);
  int y = PF_Y;
  txt(pet.name, x, y, C_WHITE, C_BG, 80, 4);
  snprintf(b, sizeof(b), "Lv %d", lvl);
  txtR(b, x + w, y + 2, C_ACCENT, C_BG, 50, 2);
  y += 28;
  txt(MOOD_NAMES[petMood], x, y, moodColor(petMood), C_BG, w);
  y += 12;
  // полоска опыта до следующего уровня
  uint32_t a = petLevelXp(lvl), bnd = petLevelXp(lvl + 1);
  int f = (int)((pet.xp - a) * (w - 2) / max((uint32_t)1, bnd - a));
  tft.drawRect(x, y, w, 7, C_GRID);
  tft.fillRect(x + 1, y + 1, f, 5, C_ACCENT);
  tft.fillRect(x + 1 + f, y + 1, w - 2 - f, 5, C_BG);
  y += 9;
  snprintf(b, sizeof(b), "%lu / %lu xp", (unsigned long)pet.xp, (unsigned long)bnd);
  txt(b, x, y, C_DIM, C_BG, w);
  y += 14;
  struct { const char *k; unsigned long v; uint16_t c; } rows[] = {
    {"networks", pet.nets, C_WIFI}, {"gadgets", pet.bles, C_BLE}, {"bursts", pet.bursts, C_SUB}, {"noticed", pet.alerts, C_WARN},
  };
  for (auto &r : rows) {
    tft.fillRect(x, y + 2, 4, 4, r.c);
    txt(r.k, x + 8, y, C_TEXT, C_BG, 70);
    snprintf(b, sizeof(b), "%lu", r.v);
    txtR(b, x + w, y, C_WHITE, C_BG, 60);
    y += 11;
  }
  snprintf(b, sizeof(b), "%.2f km  age %luh%02lum", pet.km, (unsigned long)(pet.ageSec / 3600), (unsigned long)(pet.ageSec / 60 % 60));
  txt(b, x, y, C_DIM, C_BG, w);
}

void drawPetSpeech() {
  // облачко с хвостиком к лицу
  const int x = 6, y = 158, w = 308, h = 60;
  if (!strcmp(petShown, petSay)) return;
  strcpy(petShown, petSay);
  tft.fillRect(x, y - 8, w, h + 8, C_BG);
  tft.fillRect(x, y, w, h, C_PANEL);
  tft.drawFastHLine(x, y, w, C_GRID);
  tft.fillTriangle(60, y - 7, 52, y, 72, y, C_PANEL);
  tft.drawLine(60, y - 7, 52, y, C_GRID);
  tft.drawLine(60, y - 7, 72, y, C_GRID);
  tft.drawFastHLine(53, y, 18, C_PANEL);
  int perLine = (w - 16) / 8, line = 0;
  const char *s = petSay;
  char buf[48];
  while (*s && line < 3) {
    int len = strlen(s), take = min(len, perLine);
    if (take < len) { int sp = take; while (sp > 0 && s[sp] != ' ') sp--; if (sp > 0) take = sp; }
    memcpy(buf, s, take); buf[take] = 0;
    txt(buf, x + 10, y + 6 + line * 17, C_TEXT, C_PANEL, 0, 2);
    s += take; while (*s == ' ') s++;
    line++;
  }
}

void drawPetPage() {
  petAnimate();
  drawPetFace();
  drawPetStats();
  drawPetSpeech();
}

// ---------------------------------------------------------------- 160x128 и плитка меню

void sPet() {
  petAnimate();
  uint16_t fg = moodColor(petMood);
  petFaceAt(2, sHDR + 3, 72, 56, 3, petSmallKey);
  char b[32];
  snprintf(b, sizeof(b), "%s Lv%d", pet.name, petLevel(pet.xp));
  txt(b, 78, sHDR + 4, C_WHITE, C_BG, 80);
  txt(MOOD_NAMES[petMood], 78, sHDR + 15, fg, C_BG, 80);
  snprintf(b, sizeof(b), "nets %lu", (unsigned long)pet.nets); txt(b, 78, sHDR + 28, C_WIFI, C_BG, 80);
  snprintf(b, sizeof(b), "ble  %lu", (unsigned long)pet.bles); txt(b, 78, sHDR + 38, C_BLE, C_BG, 80);
  snprintf(b, sizeof(b), "433  %lu", (unsigned long)pet.bursts); txt(b, 78, sHDR + 48, C_SUB, C_BG, 80);
  int y = sHDR + 64, line = 0;
  const char *s = petSay;
  char buf[30];
  while (line < 5) {
    int len = strlen(s), take = min(len, 26);
    if (take < len) { int sp = take; while (sp > 0 && s[sp] != ' ') sp--; if (sp > 0) take = sp; }
    memcpy(buf, s, take); buf[take] = 0;
    txt(buf, 2, y + line * 10, C_TEXT, C_BG, SW - 4);
    s += take; while (*s == ' ') s++;
    line++;
  }
}

void petTilePreview(int px, int py, int pw, int ph) {
  if (ph < 17) return;
  int sc = ph >= 36 ? 2 : 1;
  tft.fillRect(px, py, min(pw, CR_W * sc + 2), ph, TB);
  drawCritter(tft, px, py + (ph - CR_H * sc) / 2, sc, petMood, false, 0, petGlow());
  if (pw > CR_W * sc + 40) txt(MOOD_NAMES[petMood], px + CR_W * sc + 6, py + ph / 2 - 4, moodColor(petMood), TB, pw - CR_W * sc - 6);
}
