// Экраны SUB-GHZ и GPS (320x240).
#pragma once

void drawSubChrome() {
  drawFooter(hintFor("click:next|2x:listen/sweep|hold:pause", "OK:listen/sweep|up/dn:band|back:menu"));
}

void drawPulseWave(int x, int y, int w, int h, const uint16_t *p, int n, uint16_t col, uint16_t bg) {
  tft.fillRect(x, y, w, h, bg);
  uint32_t tot = 0;
  for (int i = 0; i < n; i++) tot += min((uint32_t)p[i], (uint32_t)20000);
  if (!tot) return;
  int cx = x, lv = 1;
  for (int i = 0; i < n; i++) {
    int pw = (int)((uint64_t)min((uint32_t)p[i], (uint32_t)20000) * w / tot);
    int yy = lv ? y + 1 : y + h - 2;
    tft.drawFastHLine(cx, yy, max(1, pw), col);
    tft.drawFastVLine(cx + pw, y + 1, h - 2, mix(col, bg, 90));
    cx += pw;
    lv ^= 1;
  }
}

void drawSubPage() {
#if HAS_CC1101
  char b[64];
  const SubBand &bd = SUB_BANDS[cfg.subBand];
  if (!ccOk) {
    tft.fillRect(20, 50, 280, 60, C_PANEL);
    tft.fillRect(20, 50, 2, 60, C_WARN);
    txt("CC1101 not found", 30, 58, C_WARN, C_PANEL, 0, 2);
    snprintf(b, sizeof(b), "CS=%d GDO0=%d, SPI shared, 3.3V only", PIN_CC_CS, PIN_CC_GDO0);
    txt(b, 30, 80, C_TEXT, C_PANEL);
    txt("retry: SETUP > modules", 30, 92, C_DIM, C_PANEL);
    return;
  }
  const int x0 = 30, base = CHH - 13, top = 6;
  auto yOf = [&](float dbm) { return base - (int)((constrain(dbm, -120.0f, -30.0f) + 120) * (base - top) / 90); };
  int pk = subPeakIndex();
  if (chartOk) {
    for (int yo = 0; yo < CHH; yo += STRIP) {
      sprBackdrop(yo, top, base);
      chart.setTextDatum(TR_DATUM);
      for (int d = -110; d <= -40; d += 20) {
        int y = yOf(d) - yo;
        sprDottedH(x0, 319, y, C_GRID);
        snprintf(b, sizeof(b), "%d", d);
        chart.setTextColor(C_DIM);
        chart.drawString(b, x0 - 3, y - 3, 1);
      }
      chart.setTextDatum(TL_DATUM);
      int px = -1, py = 0, qx = -1, qy = 0;
      for (int i = 0; i < SUB_N; i++) {
        int x = x0 + i * 3;
        int y = yOf(subLevel[i]), yp = yOf(subPeak[i]);
        for (int k = y; k < base; k++) {
          int sy = k - yo;
          if (sy < 0 || sy >= STRIP) continue;
          chart.drawFastHLine(x, sy, 3, mix(C_SUB, C_BG, 60 + (base - k) * 120 / (base - top)));
        }
        if (px >= 0) chart.drawLine(px, py - yo, x + 1, y - yo, C_SUB);
        if (qx >= 0) chart.drawLine(qx, qy - yo, x + 1, yp - yo, C_PEAKD);
        px = x + 1; py = y; qx = x + 1; qy = yp;
      }
      if (subListen) {
        int lx = x0 + (int)((subFreq - bd.from) / (bd.to - bd.from) * (SUB_N - 1) * 3);
        for (int y = top; y < base; y += 2) chart.drawPixel(lx, y - yo, C_WHITE);
      }
      chart.drawFastHLine(x0, base - yo, SUB_N * 3, C_DIM);
      chart.setTextColor(C_DIM);
      for (int k = 0; k <= 4; k++) {
        float f = bd.from + (bd.to - bd.from) * k / 4;
        snprintf(b, sizeof(b), "%.1f", f);
        chart.setTextDatum(k == 0 ? TL_DATUM : k == 4 ? TR_DATUM : TC_DATUM);
        chart.drawString(b, x0 + (SUB_N - 1) * 3 * k / 4, base + 4 - yo, 1);
      }
      chart.setTextDatum(TL_DATUM);
      chart.pushSprite(0, CY + yo);
    }
  }

  // водопад развёртки
  const int wy = CY + CHH + 1, rowsPer = 6;
  for (int y0 = 0; y0 < SUB_WH; y0 += rowsPer) {
    int rows = min(rowsPer, SUB_WH - y0);
    for (int r = 0; r < rows; r++) {
      const uint8_t *row = subWf[(subWfHead + 1 + y0 + r) % SUB_WH];
      uint16_t *p = bandBuf + r * (SUB_N * 3);
      for (int i = 0; i < SUB_N; i++) p[i * 3] = p[i * 3 + 1] = p[i * 3 + 2] = heat[row[i]];
    }
    tft.pushImage(x0, wy + y0, SUB_N * 3, rows, bandBuf);
  }

  int y = wy + SUB_WH + 3;
  if (subListen) snprintf(b, sizeof(b), "LISTEN %.3f MHz  %4.0f dBm  floor %.0f", subFreq, subRssi, subFloor);
  else snprintf(b, sizeof(b), "SWEEP %s MHz  peak %.2f MHz %.0f dBm", bd.name, subPointMhz(pk), subLevel[pk]);
  txt(b, 4, y, subListen ? C_WHITE : C_TEXT, C_BG, 316);
  y += 12;
  if (!burstCount) {
    txt(subListen ? "waiting for a burst..." : "OK: listen on the peak, bursts are saved to the log", 4, y, C_DIM, C_BG, 316);
    tft.fillRect(0, y + 10, 320, 34, C_BG);
    return;
  }
  const Burst &bu = bursts[(burstHead - 1 + BURSTS) % BURSTS];
  snprintf(b, sizeof(b), "%.3f %ddBm %ums %up %s", bu.mhz, bu.rssi, bu.ms, bu.n, bu.guess);
  txt(b, 4, y, C_SUB, C_BG, 316);
  drawPulseWave(4, y + 10, 312, 14, bu.p, min((int)bu.n, 64), C_SUB, C_PANEL);
  y += 26;
  snprintf(b, sizeof(b), "short %uus  long %uus  total %lu bursts", bu.shortUs, bu.longUs, (unsigned long)burstTotal);
  txt(b, 4, y, C_DIM, C_BG, 316);
#endif
}

// ================================================================= GPS

void drawGpsChrome() {
  drawFooter(hintFor("click:next|hold:pause", "up/dn:page|back:menu"));
}

uint16_t snrColor(int snr) { return snr >= 35 ? C_ACCENT : snr >= 25 ? C_AMBER : snr > 0 ? C_WARN : C_GRID; }

void drawGpsPage() {
  char b[48];
  // небо: круги 0/30/60 градусов, север сверху
  const int cx = 62, cy = 82, r = 56;
  tft.fillRect(2, 22, 122, 122, C_BG);
  tft.drawCircle(cx, cy, r, C_GRID);
  tft.drawCircle(cx, cy, r * 2 / 3, C_GRID);
  tft.drawCircle(cx, cy, r / 3, C_GRID);
  tft.drawFastHLine(cx - r, cy, r * 2, C_GRID);
  tft.drawFastVLine(cx, cy - r, r * 2, C_GRID);
  txtC("N", cx, cy - r - 2 < 22 ? 22 : cy - r - 9, C_DIM);
  for (int i = 0; i < gps.satN; i++) {
    const Sat &s = gps.sat[i];
    if (!s.prn) continue;
    float rr = r * (90 - min((int)s.elev, 90)) / 90.0f, a = s.az * 0.0174533f;
    int x = cx + (int)(sinf(a) * rr), y = cy - (int)(cosf(a) * rr);
    tft.fillCircle(x, y, 3, snrColor(s.snr));
  }

  int x = 134, y = 24;
  bool fix = gpsHasFix();
  tft.fillRect(x, y, 182, 14, fix ? C_ACCENT : gpsSeen ? C_AMBER : C_WARN);
  txt(fix ? " FIX" : gpsSeen ? " SEARCHING" : " NO DATA", x + 2, y + 3, C_BG, fix ? C_ACCENT : gpsSeen ? C_AMBER : C_WARN);
  snprintf(b, sizeof(b), "%d/%d sat", gps.sats, gps.inView);
  txtR(b, x + 180, y + 3, C_BG, fix ? C_ACCENT : gpsSeen ? C_AMBER : C_WARN);
  y += 20;
  snprintf(b, sizeof(b), "%10.5f", gps.lat);
  txt(b, x, y, fix ? C_WHITE : C_DIM, C_BG, 182, 4);
  y += 26;
  snprintf(b, sizeof(b), "%10.5f", gps.lon);
  txt(b, x, y, fix ? C_WHITE : C_DIM, C_BG, 182, 4);
  y += 28;
  snprintf(b, sizeof(b), "alt %.0f m   hdop %.1f", gps.alt, gps.hdop);
  txt(b, x, y, C_TEXT, C_BG, 182); y += 11;
  snprintf(b, sizeof(b), "%.1f km/h   course %.0f", gps.kmh, gps.course);
  txt(b, x, y, C_TEXT, C_BG, 182); y += 11;
  uint32_t u = gpsUtc();
  if (u) {
    uint32_t s = u % 86400;
    snprintf(b, sizeof(b), "UTC %02lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  } else snprintf(b, sizeof(b), "UTC --:--:--");
  txt(b, x, y, C_GPS, C_BG, 182); y += 11;
  snprintf(b, sizeof(b), "%lu lines  %lu bad", (unsigned long)gps.lines, (unsigned long)gps.bad);
  txt(b, x, y, C_DIM, C_BG, 182);

  // уровень сигнала спутников
  const int by = 152, bh = 52;
  tft.fillRect(0, by - 2, 320, bh + 16, C_BG);
  txt("SNR", 4, by, C_DIM);
  tft.drawFastHLine(26, by + bh, 290, C_GRID);
  int n = min((int)gps.satN, 20);
  for (int i = 0; i < n; i++) {
    const Sat &s = gps.sat[i];
    int bx = 28 + i * 14;
    int h = min((int)s.snr, 50) * bh / 50;
    tft.fillRect(bx, by + bh - h, 11, h, snrColor(s.snr));
    snprintf(b, sizeof(b), "%d", s.prn);
    txtC(b, bx + 5, by + bh + 3, C_DIM);
  }
  if (!n) txt(cfg.useGps ? "no satellites yet: GPS needs open sky" : "GPS is off in SETUP", 40, by + 20, C_DIM);
}
