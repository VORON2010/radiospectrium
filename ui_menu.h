// Главное меню, журнал и настройки (320x240).
#pragma once

// ================================================================= меню

int menuPages[P_COUNT], menuN = 0, menuSel = 0, menuCols = 2, menuRows = 2;
int tileW = 154, tileH = 99;
bool menuList = false;                   // больше 9 страниц: список, слева питомец
int listX = 4, listW = 312, rowH = 20;
int metricW[P_COUNT];
uint16_t TB;                             // фон текущей плитки: у выбранной светлее

void tileBg(int i) { TB = i == menuSel ? C_PANEL2 : C_PANEL; }

void layoutMenu() {
  menuN = 0;
  for (int p = 1; p < P_COUNT; p++) if (pageOn(p)) menuPages[menuN++] = p;
  if (menuN <= 4) { menuCols = 2; menuRows = 2; }
  else if (menuN <= 6) { menuCols = 3; menuRows = 2; }
  else { menuCols = 3; menuRows = 3; }
  menuList = menuN > 9;
  if (menuList) {
    menuCols = 1;
    menuRows = menuN;
    listX = cfg.pet ? 130 : 4;
    listW = 316 - listX;
    rowH = min(20, (FTR_Y - 24) / menuN);
  }
  tileW = (320 - 4 - menuCols * 4) / menuCols;
  tileH = (FTR_Y - 22 - menuRows * 4 + 2) / menuRows;
  if (menuSel >= menuN) menuSel = 0;
}

int tileX(int i) { return menuList ? listX : 4 + (i % menuCols) * (tileW + 4); }
int tileY(int i) { return menuList ? 22 + i * rowH : 22 + (i / menuCols) * (tileH + 4); }

void petFaceAt(int x, int y, int w, int h, int s, uint32_t &lastKey);
void petAnimate();
uint16_t moodColor(int m);
uint32_t homeFaceKey = 0xFFFFFFFF;
char homeSaid[64] = "";

// строка списка: иконка, название, справа живая цифра
void drawListRow(int i) {
  int x = listX, y = tileY(i), p = menuPages[i];
  bool sel = i == menuSel;
  tileBg(i);
  uint16_t col = pageColor(p);
  tft.fillRect(x, y, listW, rowH - 1, TB);
  tft.fillRect(x, y, 2, rowH - 1, sel ? col : TB);
  drawIcon(p, x + 7, y + (rowH - 10) / 2, sel ? col : mix(col, TB, 130), TB);
  txt(PAGE_TITLES[p], x + 22, y + (rowH - 16) / 2, sel ? C_WHITE : C_TEXT, TB, 0, 2);
  metricW[i] = 0;
}

void listMetric(int i, const char *v, uint16_t col) {
  int x = listX, y = tileY(i);
  tileBg(i);
  int w = tft.textWidth(v, 2), cw = max(w, metricW[i]);
  tft.fillRect(x + listW - 6 - cw, y + (rowH - 16) / 2, cw, 16, TB);
  tft.setTextColor(col);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(v, x + listW - 6, y + (rowH - 16) / 2, 2);
  tft.setTextDatum(TL_DATUM);
  metricW[i] = w;
}

// левая панель главного экрана: питомец и его реплика
void drawHomePet(bool full) {
  if (!cfg.pet || !menuList) return;
  const int x = 4, w = 120;
  petAnimate();
  if (full) { homeFaceKey = 0xFFFFFFFF; homeSaid[0] = 0; }
  petFaceAt(x, 22, w, 86, 4, homeFaceKey);
  char b[40];
  snprintf(b, sizeof(b), "%s", pet.name);
  txt(b, x + 2, 112, C_WHITE, C_BG, 60, 2);
  snprintf(b, sizeof(b), "Lv %d", petLevel(pet.xp));
  txtR(b, x + w - 2, 114, C_ACCENT, C_BG, 40);
  txt(MOOD_NAMES[petMood], x + 2, 130, moodColor(petMood), C_BG, w);
  int lvl = petLevel(pet.xp);
  uint32_t a = petLevelXp(lvl), bnd = petLevelXp(lvl + 1);
  int f = (int)((pet.xp - a) * (w - 4) / max((uint32_t)1, bnd - a));
  tft.fillRect(x + 2, 141, f, 3, C_ACCENT);
  tft.fillRect(x + 2 + f, 141, w - 4 - f, 3, C_GRID);
  if (strcmp(homeSaid, petSay)) {
    strcpy(homeSaid, petSay);
    tft.fillRect(x, 150, w, FTR_Y - 152, C_PANEL);
    tft.drawFastHLine(x, 150, w, C_GRID);
    const char *s = petSay;
    char ln[24];
    for (int line = 0; line < 6 && *s; line++) {
      int len = strlen(s), take = min(len, 18);
      if (take < len) { int sp = take; while (sp > 0 && s[sp] != ' ') sp--; if (sp > 0) take = sp; }
      memcpy(ln, s, take); ln[take] = 0;
      txt(ln, x + 5, 156 + line * 11, C_TEXT, C_PANEL);
      s += take; while (*s == ' ') s++;
    }
  }
}

const char *tileSub(int p) {
  switch (p) {
    case P_SPEC: return "2400-2525 MHz";
    case P_HUNT: return "find a source";
    case P_WIFI: return "passive scan";
    case P_PKT: return "802.11 frames";
    case P_BLE: return "LE devices";
    case P_SUB: return SUB_BANDS[cfg.subBand].name;
    case P_GPS: return gpsHasFix() ? "fix" : "no fix";
    case P_STATS: return "since reset";
    case P_LOG: return cfg.upload ? "sending" : "on device";
    case P_SET: return theme->name;
    case P_PET: return MOOD_NAMES[petMood];
    case P_GAME: return "snake, pong";
  }
  return "";
}

void drawTile(int i) {
  if (menuList) { drawListRow(i); return; }
  int x = tileX(i), y = tileY(i), p = menuPages[i];
  bool sel = i == menuSel;
  tileBg(i);
  uint16_t col = pageColor(p);
  tft.fillRect(x, y, tileW, tileH, TB);
  // выбранная: светлее и полоска цвета страницы сверху; остальные — тонкая линия
  if (sel) {
    tft.fillRect(x, y, tileW, 2, col);
    tft.drawFastVLine(x, y + 2, tileH - 2, mix(col, TB, 70));
    tft.drawFastVLine(x + tileW - 1, y + 2, tileH - 2, mix(col, TB, 70));
    tft.drawFastHLine(x, y + tileH - 1, tileW, mix(col, TB, 70));
  } else tft.drawFastHLine(x, y, tileW, C_GRID);
  bool wide = tileW > 120;
  int sc = tileH > 80 ? 2 : 1;
  drawIcon(p, x + 8, y + 9, sel ? col : mix(col, TB, 120), TB, sc);
  int tx = x + (sc == 2 ? 33 : 22);
  txt(tileW < 90 ? PAGE_SHORT[p] : PAGE_TITLES[p], tx, y + 7, sel ? C_WHITE : C_TEXT, TB, 0, wide ? 2 : 1);
  if (wide) txt(tileSub(p), tx, y + 24, C_DIM, TB);
  metricW[i] = 0;
}

void tileMetric(int i, const char *v, uint16_t col) {
  if (menuList) { listMetric(i, v, col); return; }
  int x = tileX(i), y = tileY(i);
  tileBg(i);
  if (tileW > 120) {
    int w = tft.textWidth(v, 4), cw = max(w, metricW[i]);
    tft.fillRect(x + tileW - 8 - cw, y + 6, cw, 18, TB);
    tft.setTextColor(col);
    tft.setTextDatum(TR_DATUM);
    tft.drawString(v, x + tileW - 8, y + 5, 4);
    tft.setTextDatum(TL_DATUM);
    metricW[i] = w;
    return;
  }
  // узкая плитка: цифра слева под заголовком
  int tx = x + (tileH > 80 ? 33 : 22), my = y + 17;
  int w = tft.textWidth(v, 2), cw = max(w, metricW[i]);
  tft.fillRect(tx, my, cw, 14, TB);
  tft.setTextColor(col);
  tft.drawString(v, tx, my, 2);
  metricW[i] = w;
}

void petTilePreview(int px, int py, int pw, int ph);
int gameBest();
extern int huntCh;

// маленькие графики в плитках рисуются в спрайт, он шире любой плитки
void miniBars(int px, int py, int pw, int ph, const float *v, int n, float scale, bool heatCol, uint16_t col) {
  if (!chartOk || ph < 6) return;
  ph = min(ph, STRIP);
  chart.fillRect(0, 0, pw, ph, C_BG);
  for (int x = 0; x < pw; x += 3) chart.drawPixel(x, ph / 2, C_GRID);
  for (int x = 0; x < pw; x++) {
    int i = x * n / pw;
    int h = (int)(constrain(v[i] / scale, 0.0f, 1.0f) * (ph - 2) + 0.5f);
    for (int k = 0; k < h; k++) {
      uint16_t c = heatCol ? heat[70 + k * 185 / ph] : col;
      chart.drawPixel(x, ph - 1 - k, k >= h - 1 ? c : mix(c, C_BG, 100));
    }
  }
  chart.pushSprite(px, py, 0, 0, pw, ph);
}

void tileText(int px, int py, int pw, int line, const char *s, uint16_t col) {
  char b[40];
  int maxc = pw / 6;
  snprintf(b, sizeof(b), "%-*.*s", maxc, maxc, s);
  txt(b, px, py + line * 12, col, TB);
}

void tilePreview(int i) {
  if (menuList) return;
  int p = menuPages[i];
  tileBg(i);
  int px = tileX(i) + 8, pw = tileW - 16;
  int py = tileY(i) + (tileH > 80 ? 42 : 32), ph = tileY(i) + tileH - 5 - py;
  if (ph < 8) return;
  int lines = max(1, ph / 12);
  char b[40];
  switch (p) {
    case P_SPEC:
      if (!nrfOk) { tileText(px, py, pw, 0, "nRF24 not found", C_WARN); break; }
      miniBars(px, py, pw, ph, level, CH_N, 1.0f, true, 0);
      break;
    case P_WIFI: {
      int idx[MAX_NETS];
      int n = sortedNets(idx);
      for (int r = 0; r < lines; r++) {
        int y = py + r * 12;
        if (r >= n) { tft.fillRect(px, y, pw, 11, TB); if (!r) txt("scanning...", px, y + 1, C_DIM, TB); continue; }
        const Net &nt = nets[idx[r]];
        signalBars(px, y + 1, nt.rssi, netColor(nt), TB);
        int nc = (pw - 15 - 16) / 6;
        snprintf(b, sizeof(b), "%-*.*s", nc, nc, nt.ssid[0] ? nt.ssid : "<hidden>");
        txt(b, px + 15, y + 1, nt.ssid[0] ? ((nt.flags & NF_TWIN) ? C_AMBER : C_TEXT) : C_DIM, TB);
        snprintf(b, sizeof(b), "%2d", nt.ch);
        txtR(b, px + pw, y + 1, C_DIM, TB, 14);
      }
      break;
    }
    case P_BLE: {
      static BleDev snap[MAX_BLE];
      int act;
      int n = bleSnapshot(snap, act);
      int tr = bleTrackers();
      for (int r = 0; r < lines; r++) {
        if (r < n) {
          const BleDev &d = snap[r];
          const char *v = vendorName(d.company, d.appleType);
          snprintf(b, sizeof(b), "%4.1fm %s", bleDistance(d.rssi), d.name[0] ? d.name : bleIsTracker(d.kind) ? BK_NAMES[d.kind] : (v[0] ? v : "unknown"));
          tileText(px, py, pw, r, b, bleIsTracker(d.kind) ? C_AMBER : C_TEXT);
        } else if (r == n) {
          snprintf(b, sizeof(b), tr ? "%d trackers near" : "seen %lu", tr ? (unsigned long)tr : (unsigned long)bleEverSeen);
          tileText(px, py, pw, r, b, tr ? C_AMBER : C_DIM);
        } else tileText(px, py, pw, r, "", C_DIM);
      }
      break;
    }
    case P_PKT: {
      float v[60];
      float mx = 1;
      for (int k = 0; k < 60; k++) { v[k] = pktHist[0][(pktHistHead + 1 + k) % 60] + pktHist[1][(pktHistHead + 1 + k) % 60]; mx = max(mx, v[k]); }
      if (!pktStartedAt) tileText(px, py, pw, 0, "open to start", C_DIM);
      else miniBars(px, py, pw, ph, v, 60, mx, false, C_PKT);
      break;
    }
    case P_SUB:
#if HAS_CC1101
      if (!ccOk) { tileText(px, py, pw, 0, "CC1101 not found", C_WARN); break; }
      // в фоне CC1101 слушает одну частоту: показываем последние посылки
      snprintf(b, sizeof(b), "listen %.2f", subFreq);
      tileText(px, py, pw, 0, b, C_DIM);
      for (int r = 1; r < lines; r++) {
        if (r - 1 < burstCount) {
          const Burst &bu = bursts[(burstHead - r + BURSTS * 2) % BURSTS];
          uint32_t a = (millis() - bu.at) / 1000;
          snprintf(b, sizeof(b), "%3lu%c %ddBm %s", (unsigned long)(a < 60 ? a : a / 60), a < 60 ? 's' : 'm', bu.rssi, bu.guess);
          tileText(px, py, pw, r, b, r == 1 ? C_SUB : C_TEXT);
        } else tileText(px, py, pw, r, r == 1 ? "no bursts yet" : "", C_DIM);
      }
#endif
      break;
    case P_GPS:
      snprintf(b, sizeof(b), "%.5f", gps.lat); tileText(px, py, pw, 0, b, gpsHasFix() ? C_TEXT : C_DIM);
      if (lines > 1) { snprintf(b, sizeof(b), "%.5f", gps.lon); tileText(px, py, pw, 1, b, gpsHasFix() ? C_TEXT : C_DIM); }
      if (lines > 2) { snprintf(b, sizeof(b), "%d sats, %.0f km/h", gps.sats, gps.kmh); tileText(px, py, pw, 2, b, C_DIM); }
      break;
    case P_STATS: {
      static float duty[CH_N];
      dutyOf(duty);
      int busiest = 0;
      for (int ch = 0; ch < CH_N; ch++) if (duty[ch] > duty[busiest]) busiest = ch;
      if (nrfOk) {
        snprintf(b, sizeof(b), "clean %d MHz", 2400 + cleanestChannel(duty)); tileText(px, py, pw, 0, b, C_AMBER);
        if (lines > 1) { snprintf(b, sizeof(b), "busy  %d MHz", 2400 + busiest); tileText(px, py, pw, 1, b, C_TEXT); }
        if (lines > 2) { snprintf(b, sizeof(b), "load  %.1f%%", meanOf(duty, 0, 83) * 100); tileText(px, py, pw, 2, b, C_TEXT); }
      } else tileText(px, py, pw, 0, "no nRF24", C_WARN);
      if (lines > 3) { fmtUptime(b, sizeof(b), (millis() - statsFrom) / 1000); tileText(px, py, pw, 3, b, C_DIM); }
      break;
    }
    case P_LOG:
      for (int r = 0; r < lines; r++) {
        const LogRow *lr = logRow(r);
        tileText(px, py, pw, r, lr ? lr->text : "", lr ? logColor(lr->type) : C_DIM);
      }
      break;
    case P_PET: petTilePreview(px, py, pw, ph); break;
    case P_SET:
      snprintf(b, sizeof(b), "%s", CTRL_NAMES[cfg.control]); tileText(px, py, pw, 0, b, C_TEXT);
      if (lines > 1) { snprintf(b, sizeof(b), "web: %s", WEB_NAMES[cfg.web]); tileText(px, py, pw, 1, b, C_DIM); }
      break;
  }
}

void drawHomeChrome() {
  layoutMenu();
  for (int i = 0; i < menuN; i++) drawTile(i);
  drawHomePet(true);
  drawFooter(hintFor("click:select|2x:open|hold:pause", "arrows:select|OK:open|OK hold:pause"));
}

void drawHome() {
  char b[16];
  for (int i = 0; i < menuN; i++) {
    int p = menuPages[i];
    uint16_t col = pageColor(p);
    b[0] = 0;
    switch (p) {
      case P_SPEC: if (nrfOk) snprintf(b, sizeof(b), "%d%%", min(99, (int)(meanOf(level, 0, 83) * 100 + 0.5f))); else strcpy(b, "--"); break;
      case P_HUNT: snprintf(b, sizeof(b), "%d", 2400 + huntCh); col = C_WARN; break;
      case P_WIFI: snprintf(b, sizeof(b), "%d", netCount); break;
      case P_PKT: snprintf(b, sizeof(b), "%u", pktHist[0][pktHistHead] + pktHist[1][pktHistHead]); break;
      case P_BLE: snprintf(b, sizeof(b), "%d", bleActiveCount()); break;
#if HAS_CC1101
      case P_SUB: if (ccOk) snprintf(b, sizeof(b), "%lu", (unsigned long)burstTotal); else strcpy(b, "--"); break;
#endif
      case P_GPS: snprintf(b, sizeof(b), "%d", gps.sats); col = gpsHasFix() ? C_GPS : C_DIM; break;
      case P_STATS: { static float duty[CH_N]; dutyOf(duty); snprintf(b, sizeof(b), "ch%d", bestWifiChannel(duty)); break; }
      case P_LOG: snprintf(b, sizeof(b), "%lu", (unsigned long)logTotal); break;
      case P_PET: snprintf(b, sizeof(b), "Lv%d", petLevel(pet.xp)); col = C_ACCENT; break;
      case P_GAME: snprintf(b, sizeof(b), "%d", gameBest()); col = C_AMBER; break;
      case P_SET: if (menuList) { snprintf(b, sizeof(b), "%s", theme->name); col = C_DIM; } break;
    }
    if (b[0]) tileMetric(i, b, col);
    tilePreview(i);
  }
  drawHomePet(false);
}

int menuHit(int x, int y) {
  for (int i = 0; i < menuN; i++) {
    int w = menuList ? listW : tileW, h = menuList ? rowH : tileH;
    if (x >= tileX(i) && x < tileX(i) + w && y >= tileY(i) && y < tileY(i) + h) return i;
  }
  return -1;
}

// ================================================================= журнал

int logTop = 0;

void drawLogChrome() {
  drawFooter(hintFor("click:next|2x:send now|hold:pause", "up/dn:scroll|OK:send now|back:menu"));
}

void drawLogPage() {
  char b[64];
  int y = 21;
  snprintf(b, sizeof(b), "%lu this run", (unsigned long)logTotal);
  txt(b, 4, y, C_TEXT, C_BG, 90);
  if (!fsOk) txt("no flash FS", 96, y, C_WARN, C_BG, 120);
  else if (!cfg.logging) txt("journal off", 96, y, C_AMBER, C_BG, 120);
  else { snprintf(b, sizeof(b), "file %.1fK sent %.1fK", logSize / 1024.0f, logSent / 1024.0f); txt(b, 96, y, C_DIM, C_BG, 130); }
  const char *srv = !cfg.upload ? "upload off" : !cfg.server[0] ? "no server" : !staConnected() ? "no Wi-Fi" : upStatus == 200 ? "server ok" : "server err";
  txtR(srv, 316, y, upStatus == 200 && cfg.upload ? C_ACCENT : C_DIM, C_BG, 64);
  y += 12;
  // счётчики по типам
  int x = 4;
  tft.fillRect(0, y, 320, 10, C_BG);
  for (int t = 1; t < LT_COUNT && x < 300; t++) {
    if (!logTypeCount[t]) continue;
    snprintf(b, sizeof(b), "%s %lu", LT_KEYS[t], (unsigned long)logTypeCount[t]);
    txt(b, x, y, logColor(t));
    x += strlen(b) * 6 + 8;
  }
  y += 12;
  const int rows = 17;
  logTop = constrain(logTop, 0, max(0, logCount - rows));
  uint32_t now = millis();
  for (int i = 0; i < rows; i++) {
    int ry = y + i * 10;
    uint16_t bg = rowBg(i);
    const LogRow *r = logRow(logTop + i);
    if (!r) { tft.fillRect(0, ry, 320, 10, bg); continue; }
    uint32_t a = (now - r->ms) / 1000;
    if (a < 60) snprintf(b, sizeof(b), "%2lus", (unsigned long)a);
    else if (a < 3600) snprintf(b, sizeof(b), "%2lum", (unsigned long)(a / 60));
    else snprintf(b, sizeof(b), "%2luh", (unsigned long)(a / 3600));
    txt(b, 2, ry + 1, C_DIM, bg, 22);
    tft.fillRect(24, ry, 3, 10, logColor(r->type));
    snprintf(b, sizeof(b), "%-5.5s", LT_KEYS[r->type]);
    txt(b, 30, ry + 1, logColor(r->type), bg, 32);
    snprintf(b, sizeof(b), "%-46.46s", r->text);
    txt(b, 62, ry + 1, r->type == LT_ALERT ? C_WARN : C_TEXT, bg, 256);
  }
}

// ================================================================= настройки

enum { S_BACK, S_THEME, S_CONTROL, S_PET, S_NRF, S_CC, S_GPS, S_BAND, S_WEB, S_UPLOAD, S_LOG, S_SPEC, S_FLIP, S_TOUCH, S_WIZARD, S_CLEAR, S_REBOOT, S_COUNT };
int setSel = 0, setTop = 0;
bool setDirty = false;                   // поменялось то, что вступит в силу после перезагрузки

bool setRowOn(int r) {
  if (r == S_CC || r == S_BAND) return HAS_CC1101;
  if (r == S_WEB || r == S_UPLOAD) return HAS_WIFI;
  if (r == S_TOUCH) return HAS_TOUCH;
  if (r == S_CONTROL) return true;
  return true;
}

void setRowText(int r, char *label, char *val, uint16_t &vc) {
  vc = C_TEXT;
  val[0] = 0;
  switch (r) {
    case S_BACK: strcpy(label, "< Back to menu"); break;
    case S_THEME: strcpy(label, "Theme"); strcpy(val, theme->name); break;
    case S_CONTROL: strcpy(label, "Control"); strcpy(val, CTRL_NAMES[cfg.control]); break;
    case S_PET: strcpy(label, "Pet"); strcpy(val, cfg.pet ? "on" : "off"); vc = cfg.pet ? C_ACCENT : C_DIM; break;
    case S_NRF: strcpy(label, "nRF24 2.4 GHz"); sprintf(val, "%s%s", cfg.useNrf ? "on" : "off", cfg.useNrf ? (nrfOk ? "  found" : "  not found") : ""); vc = cfg.useNrf ? (nrfOk ? C_ACCENT : C_WARN) : C_DIM; break;
    case S_CC: strcpy(label, "CC1101 sub-GHz"); sprintf(val, "%s%s", cfg.useCc ? "on" : "off", cfg.useCc ? (ccOk ? "  found" : "  not found") : ""); vc = cfg.useCc ? (ccOk ? C_ACCENT : C_WARN) : C_DIM; break;
    case S_GPS: strcpy(label, "GPS module"); sprintf(val, "%s%s", cfg.useGps ? "on" : "off", cfg.useGps ? (gpsSeen ? "  data ok" : "  silent") : ""); vc = cfg.useGps ? (gpsSeen ? C_ACCENT : C_AMBER) : C_DIM; break;
    case S_BAND: strcpy(label, "Sub-GHz band"); sprintf(val, "%s MHz", SUB_BANDS[cfg.subBand].name); break;
    case S_WEB: strcpy(label, "Network"); strcpy(val, WEB_NAMES[cfg.web]); break;
    case S_UPLOAD: strcpy(label, "Send to server"); strcpy(val, cfg.upload ? (cfg.server[0] ? "on" : "on, set URL on site") : "off"); vc = cfg.upload ? C_ACCENT : C_DIM; break;
    case S_LOG: strcpy(label, "Journal"); strcpy(val, cfg.logging ? "on" : "off"); break;
    case S_SPEC: strcpy(label, "Spectrum snapshots"); strcpy(val, cfg.logSpectrum ? "every minute" : "off"); break;
    case S_FLIP: strcpy(label, "Rotate screen 180"); strcpy(val, cfg.flip ? "yes" : "no"); break;
    case S_TOUCH: strcpy(label, "Calibrate touch"); strcpy(val, cfg.touchOk ? "done" : "needed"); break;
    case S_WIZARD: strcpy(label, "Run first-start setup"); break;
    case S_CLEAR: strcpy(label, "Clear journal"); sprintf(val, "%.1f KB", logSize / 1024.0f); break;
    case S_REBOOT: strcpy(label, "Reboot"); if (setDirty) { strcpy(val, "needed"); vc = C_AMBER; } break;
  }
}

int setRows[S_COUNT], setRowsN = 0;

void drawSetChrome() {
  setRowsN = 0;
  for (int r = 0; r < S_COUNT; r++) if (setRowOn(r)) setRows[setRowsN++] = r;
}

void drawSetPage() {
  char label[32], val[32], b[64];
  const int y0 = 21, rh = 13, rows = 14;
  if (setSel >= setRowsN) setSel = setRowsN - 1;
  if (setSel < setTop) setTop = setSel;
  if (setSel >= setTop + rows) setTop = setSel - rows + 1;
  for (int i = 0; i < rows; i++) {
    int y = y0 + i * rh;
    int k = setTop + i;
    bool sel = k == setSel;
    uint16_t bg = sel ? C_PANEL2 : C_BG;
    if (k >= setRowsN) { tft.fillRect(0, y, 320, rh, C_BG); continue; }
    uint16_t vc;
    setRowText(setRows[k], label, val, vc);
    tft.fillRect(0, y, 4, rh, sel ? C_ACCENT : bg);
    txt(label, 10, y + 3, sel ? C_WHITE : C_TEXT, bg, 170);
    txtR(val, 314, y + 3, vc, bg, 136);
    tft.fillRect(314, y, 6, rh, bg);
    tft.drawFastHLine(4, y + rh - 1, 316, sel ? bg : C_ROW);
  }
  // как подключиться к сайту
  int y = y0 + rows * rh + 2;
#if HAS_WIFI
  if (webOn && apOn) snprintf(b, sizeof(b), "Wi-Fi %s / %s  http://%s", apName, strlen(cfg.apPass) >= 8 ? cfg.apPass : "open", WiFi.softAPIP().toString().c_str());
  else if (webOn && staConnected()) snprintf(b, sizeof(b), "site: http://%s on %s", WiFi.localIP().toString().c_str(), cfg.staSsid);
  else snprintf(b, sizeof(b), "site is off, turn on Network");
#else
  snprintf(b, sizeof(b), "%s: no Wi-Fi on this board", BOARD_NAME);
#endif
  txt(b, 4, y, C_DIM, C_BG, 316);
}
