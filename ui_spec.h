// Экраны спектра 2.4 ГГц и статистики (320x240).
#pragma once

const int CARD_H = 22;

void drawSpectrumChrome() {
  txtR("100", GX - 3, SY, C_DIM);
  txtR("50", GX - 3, SY + SH / 2 - 4, C_DIM);
  txtR("0", GX - 3, SY + SH - 8, C_DIM);
  txt("%", 2, SY + 12, C_GRID);

  int ay = SY + SH;
  tft.drawFastHLine(GX, ay, GW, C_GRID);
  for (int m = 0; m < CH_N; m += 5)
    tft.drawFastVLine(GX + m * 2, ay + 1, (m % 20 == 0) ? 4 : (m % 10 == 0) ? 3 : 1, C_DIM);
  // рекламные каналы BLE 37/38/39 — фиолетовые засечки
  for (int a : {2, 26, 80}) tft.fillRect(GX + a * 2, ay + 1, 2, 5, C_BLE);

  char b[8];
  for (int m = 0; m <= 120; m += 40) {
    snprintf(b, sizeof(b), "%d", 2400 + m);
    tft.setTextDatum(m == 0 ? TL_DATUM : TC_DATUM);
    txt(b, GX + m * 2, ay + 7, C_DIM);
  }
  tft.setTextDatum(TL_DATUM);

  // каналы Wi-Fi 1 / 6 / 11 скобками по 20 МГц, 13 отдельно
  int wy = ay + 20;
  for (int c : {1, 6, 11, 13}) {
    int cx = GX + wifiCenter(c) * 2;
    uint16_t col = c == 13 ? mix(C_WIFI, C_BG, 120) : C_WIFI;
    if (c != 13) {
      int x0 = cx - 19, x1 = cx + 19;
      tft.drawFastHLine(x0, wy, x1 - x0 + 1, mix(C_WIFI, C_BG, 110));
      tft.drawFastVLine(x0, wy - 2, 3, mix(C_WIFI, C_BG, 110));
      tft.drawFastVLine(x1, wy - 2, 3, mix(C_WIFI, C_BG, 110));
    }
    snprintf(b, sizeof(b), " %d ", c);
    txtC(b, cx, wy - 4, col);
  }
  txt("ch", 4, wy - 4, mix(C_WIFI, C_BG, 140));

  txt("now", 2, WY, C_DIM);
  tft.drawRect(GX - 1, WY - 1, GW + 2, WH + 2, C_GRID);

  int y = SY;
  sideCard(y, CARD_H, "PEAK", C_WHITE);   y += CARD_H + 1;
  sideCard(y, CARD_H, "BAND", C_ACCENT);  y += CARD_H + 1;
  sideCard(y, CARD_H, "WIFI", C_WIFI);    y += CARD_H + 1;
  sideCard(y, CARD_H, "ADV", C_BLE);

  sideCard(WY - 1, CARD_H, "WF", C_DIM);
  // шкала водопада
  int ly = WY + CARD_H + 4, lh = WY + WH - ly;
  for (int i = 0; i < lh; i++) tft.drawFastHLine(SIDE_X + 2, ly + i, 6, heat[255 - i * 255 / (lh - 1)]);
  txt("max", SIDE_X + 12, ly, C_DIM);
  txt("0", SIDE_X + 12, ly + lh - 8, C_DIM);

  drawFooter(hintFor("click:next|2x:wf speed|hold:pause|3s:reset", "OK:wf speed|up/dn:page|OK hold:pause"));
}

void drawNoNrf(int x, int y, int w) {
  tft.fillRect(x, y, w, 56, C_PANEL);
  tft.fillRect(x, y, 2, 56, C_WARN);
  txt(cfg.useNrf ? "nRF24 not found" : "nRF24 is off", x + 10, y + 6, C_WARN, C_PANEL, 0, 2);
  char b[48];
  snprintf(b, sizeof(b), "CE=%d CSN=%d, 3.3V + 10uF cap", PIN_NRF_CE, PIN_NRF_CSN);
  txt(b, x + 10, y + 26, C_TEXT, C_PANEL);
  txt(HAS_WIFI ? "other pages still work" : "check wiring, retry every 3 s", x + 10, y + 38, C_DIM, C_PANEL);
}

void sigShort(const Sig &s, char *b, int n) {
  switch (s.type) {
    case SG_WIFI: snprintf(b, n, "ch%d", s.ch); break;
    case SG_WIDE: snprintf(b, n, "wide"); break;
    case SG_OVEN: snprintf(b, n, "oven?"); break;
    case SG_CARRIER: snprintf(b, n, "CW %d", 2400 + s.ch); break;
    case SG_NARROW: snprintf(b, n, "%d", 2400 + s.ch); break;
    default: b[0] = 0;
  }
}

void drawSpectrum() {
  static uint8_t hx[GW], hp[CH_N], ha[CH_N];
  uint8_t hb[CH_N];
  for (int ch = 0; ch < CH_N; ch++) {
    hb[ch] = (uint8_t)constrain((int)(level[ch] * SH + 0.5f), 0, SH);
    hp[ch] = (uint8_t)min((int)(peak[ch] * SH), SH - 1);
    ha[ch] = (uint8_t)min((int)(slowAvg[ch] * SH), SH - 1);
  }
  // между каналами — середина, так огибающая получается без ступенек
  for (int x = 0; x < GW; x++) {
    int ch = x >> 1;
    hx[x] = (x & 1) && ch + 1 < CH_N ? (hb[ch] + hb[ch + 1] + 1) / 2 : hb[ch];
  }

  // подписи над сигналами, без наложений
  struct Lbl { char s[12]; int x, y; uint16_t c; } lb[4];
  int nl = 0;
  for (int i = 0; i < sigN && nl < 4; i++) {
    char s[12];
    sigShort(sigs[i], s, sizeof(s));
    if (!s[0]) continue;
    int w = strlen(s) * 6;
    int top = 0;
    for (int k = sigs[i].lo; k <= sigs[i].hi; k++) top = max(top, (int)hb[k]);
    int x = constrain((sigs[i].lo + sigs[i].hi) - w / 2, 1, GW - w - 1);
    int y = constrain(SH - top - 12, 1, SH - 20);
    bool hit = false;
    for (int j = 0; j < nl; j++)
      if (abs(lb[j].y - y) < 10 && x < lb[j].x + (int)strlen(lb[j].s) * 6 + 4 && lb[j].x < x + w + 4) hit = true;
    if (hit) continue;
    strcpy(lb[nl].s, s);
    lb[nl].x = x; lb[nl].y = y; lb[nl].c = sigs[i].type == SG_WIFI ? C_WHITE : sigColor(sigs[i].type);
    nl++;
  }

  for (int y0 = 0; y0 < SH; y0 += BAND) {
    int rows = min(BAND, SH - y0);
    for (int r = 0; r < rows; r++) {
      int fb = SH - 1 - (y0 + r);       // высота от низа
      bool gridRow = fb > 0 && fb % (SH / 4) == 0;
      uint16_t *p = bandBuf + r * GW;
      for (int x = 0; x < GW; x++) {
        int ch = x >> 1;
        int h = hx[x];
        uint16_t c;
        if (fb < h) {
          int hl = x > 0 ? hx[x - 1] : h, hr = x < GW - 1 ? hx[x + 1] : h;
          bool edge = fb >= h - 2 || fb >= min(hl, hr);
          c = edge ? edgeCol[fb] : fillCol[fb];
        } else {
          c = chZone[ch] ? bgTint[fb][x & 1] : bgCol[fb][x & 1];
          if (gridRow && x % 3 == 0) c = C_GRID;
          else if (x % 40 == 0 && (fb & 1)) c = C_GRID;
          if (hp[ch] && fb == hp[ch]) c = C_PEAKD;
        }
        if (ha[ch] && fb == ha[ch] && (x & 1) == 0) c = C_AVG;
        p[x] = c;
      }
    }
    for (int j = 0; j < nl; j++)
      if (lb[j].y + 9 >= y0 && lb[j].y < y0 + rows) bufText(bandBuf, GW, rows, y0, lb[j].s, lb[j].x, lb[j].y, lb[j].c, C_SHADOW);
    tft.pushImage(GX, SY + y0, GW, rows, bandBuf);
  }
}

void drawWaterfall() {
  for (int y0 = 0; y0 < WH; y0 += BAND) {
    int rows = min(BAND, WH - y0);
    for (int r = 0; r < rows; r++) {
      const uint8_t *row = wf[(wfHead + y0 + r) % WH];
      uint16_t *p = bandBuf + r * GW;
      for (int ch = 0; ch < CH_N; ch++) {
        p[0] = heat[row[ch]];
        p[1] = ch + 1 < CH_N ? heat[(row[ch] + row[ch + 1]) >> 1] : p[0];
        p += 2;
      }
    }
    tft.pushImage(GX, WY + y0, GW, rows, bandBuf);
  }
}

void drawSpectrumSide() {
  char b[12];
  int y = SY;
  int pk = 0;
  for (int ch = 1; ch < CH_N; ch++) if (level[ch] > level[pk]) pk = ch;
  if (level[pk] > 0.02f) {
    snprintf(b, sizeof(b), "%d", 2400 + pk);
    sideValue(y, CARD_H, b, C_WHITE, level[pk]);
  } else sideValue(y, CARD_H, "----", C_DIM, 0);
  y += CARD_H + 1;

  float band = meanOf(level, 0, 83);
  snprintf(b, sizeof(b), "%d%%", (int)(band * 100 + 0.5f));
  sideValue(y, CARD_H, b, C_ACCENT, band * 2);
  y += CARD_H + 1;

  int best = 1;
  float bv = -1;
  for (int c = 1; c <= 13; c++) {
    float v = meanOf(level, wifiCenter(c) - 10, wifiCenter(c) + 10);
    if (v > bv) { bv = v; best = c; }
  }
  if (bv > 0.02f) snprintf(b, sizeof(b), "ch%d", best);
  else snprintf(b, sizeof(b), "quiet");
  sideValue(y, CARD_H, b, C_WIFI, bv * 2);
  y += CARD_H + 1;

  float adv = (level[2] + level[26] + level[80]) / 3;
  snprintf(b, sizeof(b), "%d%%", (int)(adv * 100 + 0.5f));
  sideValue(y, CARD_H, b, C_BLE, adv * 2);

  snprintf(b, sizeof(b), "x%d", wfSpeed);
  tft.fillRect(SIDE_X + 4, WY + 10, SIDE_W - 5, 11, C_PANEL);
  tft.setTextColor(C_TEXT);
  tft.drawString(b, SIDE_X + 5, WY + 7, 2);
  float span = fps > 0.5f ? WH * wfSpeed / fps : 0;
  if (span >= 100) snprintf(b, sizeof(b), "-%dm", (int)(span / 60 + 0.5f));
  else snprintf(b, sizeof(b), "-%ds", (int)(span + 0.5f));
  txt(b, 2, WY + WH - 8, C_DIM, C_BG, 21);
}

// ================================================================= статистика

const int TILE_Y = CY + CHH + 4, TILE_H = 34, TILE_W = 76;
const char *const TILE_NAMES[4] = { "BAND", "WI-FI", "CLEAN", "BLE" };

void tileFrame(int i, uint16_t col) {
  int x = 4 + i * (TILE_W + 2);
  tft.fillRect(x, TILE_Y, TILE_W, TILE_H, C_PANEL);
  tft.drawFastHLine(x, TILE_Y, TILE_W, col);
}

void tileValue(int i, const char *v, const char *sub, uint16_t col) {
  int x = 4 + i * (TILE_W + 2);
  tft.fillRect(x + 3, TILE_Y + 3, TILE_W - 5, 9, C_PANEL);
  txt(TILE_NAMES[i], x + 4, TILE_Y + 4, C_DIM, C_PANEL);
  txtR(sub, x + TILE_W - 3, TILE_Y + 4, C_DIM, C_PANEL);
  tft.fillRect(x + 3, TILE_Y + 13, TILE_W - 5, TILE_H - 14, C_PANEL);
  tft.setTextColor(col);
  tft.drawString(v, x + 4, TILE_Y + 10, 4);
}

void drawStatsChrome() {
  tileFrame(0, C_ACCENT);
  tileFrame(1, C_WIFI);
  tileFrame(2, C_AMBER);
  tileFrame(3, C_BLE);
  drawFooter(hintFor("click:next|2x:reset|hold:pause", "OK:reset|up/dn:page|back:menu"));
}

void drawStatsPage() {
  static float duty[CH_N];
  dutyOf(duty);
  float mx = 0;
  for (int ch = 0; ch < CH_N; ch++) mx = max(mx, duty[ch]);
  float scale = mx <= 0.05f ? 0.05f : mx <= 0.1f ? 0.1f : mx <= 0.25f ? 0.25f : mx <= 0.5f ? 0.5f : 1.0f;

  const int wc[3] = {1, 6, 11};
  float score[3];
  int bestCh = bestWifiChannel(duty, score);
  int bestW = bestCh == 1 ? 0 : bestCh == 6 ? 1 : 2;
  int busiest = 0;
  for (int ch = 0; ch < CH_N; ch++) if (duty[ch] > duty[busiest]) busiest = ch;
  int cleanest = cleanestChannel(duty);

  uint32_t s = (millis() - statsFrom) / 1000;
  char b[64];

  if (chartOk) {
    const int base = CHH - 12, top = 16, x0 = 22;
    for (int yo = 0; yo < CHH; yo += STRIP) {
      sprBackdrop(yo, top, base);
      chart.setTextDatum(TR_DATUM);
      chart.setTextColor(C_DIM);
      snprintf(b, sizeof(b), "%d%%", (int)(scale * 100));
      chart.drawString(b, 19, top - 3 - yo, 1);
      chart.drawString("0", 19, base - 7 - yo, 1);
      chart.setTextDatum(TL_DATUM);
      sprDottedH(x0, x0 + GW, top - yo, C_GRID);
      sprDottedH(x0, x0 + GW, (top + base) / 2 - yo, C_GRID);

      for (int i = 0; i < 3; i++) {
        int c = wifiCenter(wc[i]);
        uint16_t col = i == bestW ? C_ACCENT : C_GRID;
        int bx0 = x0 + (c - 10) * 2, bx1 = x0 + (c + 10) * 2;
        chart.drawFastHLine(bx0, 10 - yo, bx1 - bx0 + 1, col);
        chart.drawFastVLine(bx0, 10 - yo, 3, col);
        chart.drawFastVLine(bx1, 10 - yo, 3, col);
        snprintf(b, sizeof(b), i == bestW ? "ch%d best" : "ch%d", wc[i]);
        chart.setTextDatum(TC_DATUM);
        chart.setTextColor(i == bestW ? C_ACCENT : C_DIM);
        chart.drawString(b, x0 + c * 2, 1 - yo, 1);
        chart.setTextDatum(TL_DATUM);
      }

      for (int ch = 0; ch < CH_N; ch++) {
        float r = min(1.0f, duty[ch] / scale);
        int h = (int)(r * (base - top) + 0.5f);
        int x = x0 + ch * 2;
        for (int k = 0; k < h; k++) {
          int y = base - 1 - k - yo;
          if (y < 0 || y >= STRIP) continue;
          uint16_t c = heat[70 + k * 185 / (base - top)];
          chart.drawFastHLine(x, y, 2, k >= h - 1 ? c : mix(c, C_BG, 150));
        }
        int hn = (int)(min(1.0f, level[ch] / scale) * (base - top));
        if (hn > 1) chart.drawPixel(x, base - hn - yo, C_PEAK);
      }
      chart.drawFastHLine(x0, base - yo, GW, C_DIM);
      chart.setTextColor(C_DIM);
      for (int m = 0; m <= 120; m += 20) {
        chart.drawFastVLine(x0 + m * 2, base + 1 - yo, m % 40 ? 2 : 3, C_DIM);
        if (m % 40) continue;
        snprintf(b, sizeof(b), "%d", 2400 + m);
        chart.setTextDatum(m == 0 ? TL_DATUM : TC_DATUM);
        chart.drawString(b, x0 + m * 2, base + 4 - yo, 1);
      }
      chart.setTextDatum(TL_DATUM);
      chart.setTextColor(C_DIM);
      chart.drawString("duty", 282, 22 - yo, 1);
      chart.drawString("since", 282, 34 - yo, 1);
      chart.drawString("reset", 282, 44 - yo, 1);
      chart.setTextColor(C_TEXT);
      snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(s / 60 % 100), (unsigned long)(s % 60));
      chart.drawString(b, 282, 56 - yo, 1);
      chart.setTextColor(C_PEAK);
      chart.drawString(". now", 282, 70 - yo, 1);
      chart.pushSprite(0, CY + yo);
    }
  }

  char sub[16];
  if (nrfOk) {
    snprintf(b, sizeof(b), "%d%%", (int)(meanOf(level, 0, 83) * 100 + 0.5f));
    snprintf(sub, sizeof(sub), "~%.0f%%", meanOf(duty, 0, 83) * 100);
    tileValue(0, b, sub, C_ACCENT);
  } else tileValue(0, "--", "no nRF", C_DIM);
  snprintf(b, sizeof(b), "ch %d", bestCh);
  snprintf(sub, sizeof(sub), "%.0f%%", score[bestW] * 100);
  tileValue(1, b, sub, C_WIFI);
  if (nrfOk) {
    snprintf(b, sizeof(b), "%d", 2400 + cleanest);
    snprintf(sub, sizeof(sub), "ch%d", cleanest);
    tileValue(2, b, sub, C_AMBER);
  } else tileValue(2, "--", "", C_DIM);
  snprintf(b, sizeof(b), "%d", bleActiveCount());
  snprintf(sub, sizeof(sub), "of %lu", (unsigned long)bleEverSeen);
  tileValue(3, b, sub, C_BLE);

  int y = TILE_Y + TILE_H + 4;
  const int lh = 11;
  if (nrfOk) {
    int nw = nearestWifi(busiest);
    if (nw) snprintf(b, sizeof(b), "Busiest  %d MHz %.1f%%  Wi-Fi ch %d", 2400 + busiest, duty[busiest] * 100, nw);
    else snprintf(b, sizeof(b), "Busiest  %d MHz %.1f%%", 2400 + busiest, duty[busiest] * 100);
    txt(b, 4, y, C_TEXT, C_BG, 316); y += lh;
    snprintf(b, sizeof(b), "Cleanest %d MHz %.2f%%  Zigbee best %d", 2400 + cleanest, duty[cleanest] * 100, bestZigbee(duty));
    txt(b, 4, y, C_AMBER, C_BG, 316); y += lh;
  } else {
    txt("nRF24 not found - no spectrum data", 4, y, C_WARN, C_BG, 316); y += lh;
    txt("", 4, y, C_BG, C_BG, 316); y += lh;
  }
  snprintf(b, sizeof(b), "Wi-Fi 1/6/11 load  %.0f%%  %.0f%%  %.0f%%", score[0] * 100, score[1] * 100, score[2] * 100);
  txt(b, 4, y, C_WIFI, C_BG, 316); y += lh;

  // что сейчас в эфире — одной строкой
  int x = 4;
  tft.fillRect(0, y, 320, lh, C_BG);
  txt("Now:", x, y, C_DIM); x += 30;
  if (!sigN) txt("quiet", x, y, C_DIM);
  for (int i = 0; i < sigN && x < 300; i++) {
    char nm[28];
    sigName(sigs[i], nm, sizeof(nm));
    if (x + (int)strlen(nm) * 6 > 316) break;
    txt(nm, x, y, sigColor(sigs[i].type));
    x += strlen(nm) * 6 + 8;
  }
  y += lh;
  snprintf(b, sizeof(b), "Time %02lu:%02lu:%02lu  sweeps %lu (%.0f/s)  nets %d", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60),
           (unsigned long)(s % 60), (unsigned long)sweepCount, fps * SWEEPS, netCount);
  txt(b, 4, y, C_TEXT, C_BG, 316); y += lh;
  snprintf(b, sizeof(b), "%s  %s  heap %uK", BOARD_NAME, nrfOk ? (nrfPlus ? "nRF24L01+" : "nRF24L01") : "no nRF24",
           (unsigned)(heapFree() / 1024));
  txt(b, 4, y, C_DIM, C_BG, 316);
}
