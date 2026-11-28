// Экраны Wi-Fi и PACKETS (320x240).
#pragma once

int cxW(float off) { return 22 + (int)(off * 3); }
int wifiTop = 0;                         // первая видимая строка списка

void drawWifiChart() {
  if (!chartOk) return;
  const int base = CHH - 13, top = 8;
  const int span = 33;                  // полуширина колокола: 11 МГц по 3 px

  // по слабости: сильные рисуются поверх
  int idx[MAX_NETS], n = netCount;
  for (int i = 0; i < n; i++) idx[i] = i;
  for (int i = 1; i < n; i++) {
    int v = idx[i], j = i - 1;
    while (j >= 0 && nets[idx[j]].rssi > nets[v].rssi) { idx[j + 1] = idx[j]; j--; }
    idx[j + 1] = v;
  }
  int yTop[MAX_NETS];
  for (int k = 0; k < n; k++)
    yTop[k] = base - (constrain((int)nets[idx[k]].rssi, -100, -30) + 100) * (base - top) / 70;

  // подписи шести сильных, без наложения
  int lx[6], ly[6], lk[6], nl = 0;
  for (int k = n - 1; k >= max(0, n - 6); k--) {
    const Net &nt = nets[idx[k]];
    int len = min((int)strlen(nt.ssid[0] ? nt.ssid : "<hidden>"), 10);
    int w = len * 6;
    int x = constrain(cxW(wifiCenter(nt.ch)) - w / 2, 24, 318 - w);
    const int tries[4] = { yTop[k] - 11, yTop[k] - 21, yTop[k] + 3, yTop[k] + 13 };
    for (int t = 0; t < 4; t++) {
      int y = tries[t];
      if (y < 0 || y > base - 9) continue;
      bool hit = false;
      for (int j = 0; j < nl; j++)
        if (abs(ly[j] - y) < 10 && x < lx[j] + 62 && lx[j] < x + w + 2) { hit = true; break; }
      if (!hit) { lx[nl] = x; ly[nl] = y; lk[nl] = k; nl++; break; }
    }
  }

  char b[16];
  for (int yo = 0; yo < CHH; yo += STRIP) {
    sprBackdrop(yo, top, base);
    chart.setTextDatum(TR_DATUM);
    for (int d = -90; d <= -30; d += 20) {
      int y = base - (d + 100) * (base - top) / 70 - yo;
      sprDottedH(22, 319, y, C_GRID);
      snprintf(b, sizeof(b), "%d", d);
      chart.setTextColor(C_DIM);
      chart.drawString(b, 19, y - 3, 1);
    }
    chart.setTextDatum(TL_DATUM);
    chart.setTextColor(C_DIM);
    chart.drawString("dBm", 0, base + 4 - yo, 1);

    if (nrfOk) {
      for (int off = 0; off < 96; off++) {
        int h = (int)(level[off] * (base - top));
        if (h > 0) chart.fillRect(cxW(off), base - h - yo, 3, h, C_NRFBG);
      }
    }

    for (int k = 0; k < n; k++) {
      const Net &nt = nets[idx[k]];
      uint16_t col = netColor(nt);
      int cx = cxW(wifiCenter(nt.ch));
      for (int x = cx - span; x <= cx + span; x++) {
        float t = (x - cx) / (float)span;
        int y = base - (int)((base - yTop[k]) * (1 - t * t));
        sprBlendV(x, y - yo, base - 1 - yo, col, k >= n - 3 ? 54 : 34);
      }
    }
    for (int k = 0; k < n; k++) {
      const Net &nt = nets[idx[k]];
      uint16_t col = netColor(nt);
      int cx = cxW(wifiCenter(nt.ch));
      int px = -1, py = 0;
      for (int x = cx - span; x <= cx + span; x += 3) {
        float t = (x - cx) / (float)span;
        int y = base - (int)((base - yTop[k]) * (1 - t * t));
        if (px >= 0) chart.drawLine(px, py - yo, x, y - yo, col);
        px = x;
        py = y;
      }
      chart.fillRect(cx - 1, yTop[k] - 1 - yo, 3, 3, col);
    }

    chart.drawFastHLine(22, base - yo, 298, C_DIM);
    chart.setTextDatum(TC_DATUM);
    for (int c = 1; c <= 14; c++) {
      int x = cxW(wifiCenter(c));
      bool major = c == 1 || c == 6 || c == 11;
      chart.drawFastVLine(x, base + 1 - yo, major ? 3 : 2, C_DIM);
      snprintf(b, sizeof(b), "%d", c);
      chart.setTextColor(major ? C_TEXT : C_DIM);
      chart.drawString(b, x, base + 4 - yo, 1);
    }
    chart.setTextDatum(TL_DATUM);

    for (int j = 0; j < nl; j++) {
      const Net &nt = nets[idx[lk[j]]];
      char s[11];
      strncpy(s, nt.ssid[0] ? nt.ssid : "<hidden>", 10);
      s[10] = 0;
      sprLabel(s, lx[j], ly[j] - yo, netColor(nt));
    }
    chart.pushSprite(0, CY + yo);
  }
}

// подробности о выбранной сети вместо графика
void drawWifiDetail(const Net &nt) {
  const int y0 = CY + 2;
  tft.fillRect(0, CY, 320, CHH, C_BG);
  tft.fillRect(4, y0, 312, CHH - 4, C_PANEL);
  tft.fillRect(4, y0, 2, CHH - 4, netColor(nt));
  char b[64], mac[18];
  txt(nt.ssid[0] ? nt.ssid : "<hidden>", 12, y0 + 5, C_WHITE, C_PANEL, 0, 2);
  macStr(mac, nt.bssid);
  const char *v = ouiName(nt.bssid);
  snprintf(b, sizeof(b), "%s  %s", mac, v[0] ? v : "unknown vendor");
  txt(b, 12, y0 + 24, C_TEXT, C_PANEL);
  snprintf(b, sizeof(b), "channel %d   %d MHz   %s", nt.ch, 2400 + wifiCenter(nt.ch), SEC_NAMES[nt.sec]);
  txt(b, 12, y0 + 36, C_TEXT, C_PANEL);
  snprintf(b, sizeof(b), "now %d dBm   min %d   max %d", nt.rssi, nt.rssiMin, nt.rssiMax);
  txt(b, 12, y0 + 48, C_TEXT, C_PANEL);
  uint32_t age = (millis() - nt.first) / 1000;
  int same = 0;
  for (int i = 0; i < netCount; i++) if (abs(nets[i].ch - nt.ch) <= 4) same++;
  snprintf(b, sizeof(b), "seen for %lum%02lus   %d nets overlap this channel", (unsigned long)(age / 60), (unsigned long)(age % 60), same - 1);
  txt(b, 12, y0 + 60, C_DIM, C_PANEL);
  if (nt.flags & NF_TWIN) txt("! same name with other security nearby", 12, y0 + 74, C_WARN, C_PANEL);
  else if (nt.sec == SEC_OPEN) txt("! open network, traffic is not encrypted", 12, y0 + 74, C_WARN, C_PANEL);
  else if (nt.sec == SEC_WEP) txt("! WEP is broken, treat as open", 12, y0 + 74, C_WARN, C_PANEL);
  if (nt.bestRssi > -127) {
    snprintf(b, sizeof(b), "best at %.5f, %.5f", nt.lat, nt.lon);
    txt(b, 12, y0 + 86, C_GPS, C_PANEL);
  }
}

void drawWifiList() {
  const int y0 = CY + CHH + 2;
  char b[64];
  tft.fillRect(0, y0, 320, 10, C_PANEL);
  txt("SSID", 20, y0 + 1, C_DIM, C_PANEL);
  txt("CH   dBm  SEC", 146, y0 + 1, C_DIM, C_PANEL);
  WifiSummary ws = wifiSummary();
  int k = snprintf(b, sizeof(b), "%d", netCount);
  if (ws.open) k += snprintf(b + k, sizeof(b) - k, " %dopen", ws.open);
  if (ws.twins) k += snprintf(b + k, sizeof(b) - k, " %dtwin", ws.twins);
  if (wifiByChannel) snprintf(b + k, sizeof(b) - k, " ch");
  txtR(b, 316, y0 + 1, ws.twins || ws.open ? C_AMBER : C_WIFI, C_PANEL, 84);

  int idx[MAX_NETS];
  int n = sortedNets(idx);
  const int rows = 9;
  if (wifiCursor >= n) wifiCursor = n - 1;
  if (wifiCursor >= 0) {
    if (wifiCursor < wifiTop) wifiTop = wifiCursor;
    if (wifiCursor >= wifiTop + rows) wifiTop = wifiCursor - rows + 1;
  } else wifiTop = 0;
  wifiTop = constrain(wifiTop, 0, max(0, n - rows));
  for (int i = 0; i < rows; i++) {
    int y = y0 + 12 + i * 10;
    int li = wifiTop + i;
    bool sel = li == wifiCursor;
    uint16_t bg = sel ? C_PANEL2 : rowBg(i);
    if (li >= n) { tft.fillRect(0, y, 320, 10, bg); continue; }
    const Net &nt = nets[idx[li]];
    uint16_t col = netColor(nt);
    tft.fillRect(0, y, 4, 10, sel ? C_WHITE : bg);
    signalBars(4, y + 1, nt.rssi, col, bg);
    tft.fillRect(16, y, 4, 10, bg);
    bool hidden = !nt.ssid[0];
    snprintf(b, sizeof(b), "%-20.20s", hidden ? "<hidden>" : nt.ssid);
    txt(b, 20, y + 1, hidden ? C_DIM : (nt.flags & NF_TWIN) ? C_AMBER : C_TEXT, bg, 124);
    snprintf(b, sizeof(b), "%2d", nt.ch);
    bool mainCh = nt.ch == 1 || nt.ch == 6 || nt.ch == 11;
    txt(b, 144, y + 1, mainCh ? C_TEXT : C_AMBER, bg, 18);
    snprintf(b, sizeof(b), "%4d", nt.rssi);
    txt(b, 162, y + 1, C_TEXT, bg, 30);
    bool open = nt.sec == SEC_OPEN || nt.sec == SEC_WEP;
    lockIcon(194, y + 1, nt.sec == SEC_OPEN, open ? C_WARN : C_DIM, bg);
    txt(SEC_NAMES[nt.sec], 203, y + 1, open ? C_WARN : C_DIM, bg, 28);
    int w = constrain((nt.rssi + 100) * 82 / 70, 0, 82);
    tft.fillRect(231, y, 3, 10, bg);
    tft.fillRect(234, y + 3, w, 4, mix(col, bg, 150));
    if (w > 0) tft.fillRect(234 + w - 2, y + 3, 2, 4, col);
    tft.fillRect(234 + w, y + 3, 82 - w, 4, C_PANEL);
    tft.fillRect(234, y, 82, 3, bg);
    tft.fillRect(234, y + 7, 82, 3, bg);
    tft.fillRect(316, y, 4, 10, bg);
  }
}

void drawWifiPage() {
  if (wifiDetail && wifiCursor >= 0 && wifiCursor < netCount) {
    int idx[MAX_NETS];
    sortedNets(idx);
    drawWifiDetail(nets[idx[wifiCursor]]);
  } else drawWifiChart();
  drawWifiList();
}

// ================================================================= PACKETS

const uint16_t *pktColors() {
  static uint16_t c[PK_COUNT];
  c[PK_BEACON] = C_AVG; c[PK_PROBE] = C_WIFI; c[PK_RESP] = mix(C_WIFI, C_BG, 150);
  c[PK_DATA] = C_ACCENT; c[PK_DEAUTH] = C_WARN; c[PK_OTHER] = C_DIM;
  return c;
}

void drawPktChrome() {
  drawFooter(hintFor("click:next|2x:lock/hop|hold:pause", "OK:lock/hop|up/dn:channel|back:menu"));
}

void drawPktPage() {
#if HAS_PROMISC
  const uint16_t *pc = pktColors();
  char b[48];
  if (chartOk) {
    // столбики по каналам, корень по высоте: маяки и данные различаются в разы
    const int base = CHH - 12, top = 4, x0 = 24, step = 22, bw = 16;
    uint32_t mx = 1;
    for (int c = 0; c < 13; c++) {
      uint32_t t = 0;
      for (int k = 0; k < PK_COUNT; k++) t += pktCh[c].n[k];
      mx = max(mx, t);
    }
    float sc = (base - top) / sqrtf((float)mx);
    for (int yo = 0; yo < CHH; yo += STRIP) {
      sprBackdrop(yo, top, base);
      for (int c = 0; c < 13; c++) {
        int x = x0 + c * step;
        uint32_t t = 0;
        for (int k = 0; k < PK_COUNT; k++) t += pktCh[c].n[k];
        int h = (int)(sqrtf((float)t) * sc);
        int y = base;
        for (int k = 0; k < PK_COUNT && t; k++) {
          int hh = (int)((float)h * pktCh[c].n[k] / t + 0.5f);
          if (hh <= 0) continue;
          chart.fillRect(x, y - hh - yo, bw, hh, pc[k]);
          y -= hh;
        }
        bool cur = c + 1 == pktChan;
        chart.setTextDatum(TC_DATUM);
        chart.setTextColor(cur ? C_WHITE : C_DIM);
        snprintf(b, sizeof(b), "%d", c + 1);
        chart.drawString(b, x + bw / 2, base + 3 - yo, 1);
        if (cur) chart.fillRect(x, base + 1 - yo, bw, 1, pktLock ? C_AMBER : C_WHITE);
      }
      chart.setTextDatum(TR_DATUM);
      chart.setTextColor(C_DIM);
      snprintf(b, sizeof(b), "%lu", (unsigned long)mx);
      chart.drawString(b, 21, top - yo, 1);
      chart.setTextDatum(TL_DATUM);
      chart.drawFastHLine(x0 - 2, base - yo, 13 * step, C_DIM);
      chart.pushSprite(0, CY + yo);
    }

    // кадров в секунду за минуту
    const int hy = CY + CHH + 2, hh = STRIP - 12;
    chart.fillSprite(C_BG);
    uint16_t mxh = 1;
    for (int s = 0; s < 3; s++) for (int i = 0; i < 60; i++) mxh = max(mxh, pktHist[s][i]);
    sprDottedH(24, 318, 2, C_GRID);
    sprDottedH(24, 318, hh / 2 + 2, C_GRID);
    const uint16_t hc[3] = { C_AVG, C_ACCENT, C_WARN };
    for (int s = 0; s < 3; s++) {
      int px = -1, py = 0;
      for (int i = 0; i < 60; i++) {
        int v = pktHist[s][(pktHistHead + 1 + i) % 60];
        int x = 24 + i * 294 / 59, y = 2 + hh - v * hh / mxh;
        if (px >= 0) chart.drawLine(px, py, x, y, hc[s]);
        px = x; py = y;
      }
    }
    chart.drawFastHLine(24, hh + 2, 294, C_DIM);
    chart.setTextColor(C_DIM);
    chart.setTextDatum(TR_DATUM);
    snprintf(b, sizeof(b), "%u", mxh);
    chart.drawString(b, 21, 0, 1);
    chart.drawString("/s", 21, 10, 1);
    chart.setTextDatum(TL_DATUM);
    chart.drawString("-60s", 24, hh + 4, 1);
    chart.drawString("now", 300, hh + 4, 1);
    chart.setTextColor(C_AVG);  chart.drawString("mgmt", 90, hh + 4, 1);
    chart.setTextColor(C_ACCENT); chart.drawString("data", 130, hh + 4, 1);
    chart.setTextColor(C_WARN); chart.drawString("deauth", 170, hh + 4, 1);
    chart.pushSprite(0, hy);
  }

  // итоги
  int y = CY + CHH + STRIP + 6;
  const char *names[PK_COUNT] = { "beacon", "probe", "reply", "data", "deauth", "other" };
  for (int k = 0; k < PK_COUNT; k++) {
    int col = k % 3, row = k / 3;
    int x = 4 + col * 106, yy = y + row * 12;
    tft.fillRect(x, yy + 2, 5, 5, pc[k]);
    txt(names[k], x + 9, yy, C_DIM, C_BG, 58);
    snprintf(b, sizeof(b), "%lu", (unsigned long)pktTotal[k]);
    txtR(b, x + 100, yy, k == PK_DEAUTH && pktTotal[k] ? C_WARN : C_TEXT, C_BG, 40);
  }
  y += 26;
  uint32_t t = (millis() - pktStartedAt) / 1000;
  snprintf(b, sizeof(b), "%u transmitters, %u phones probing, %lus", uniqTxN, uniqProbeN, (unsigned long)t);
  txt(b, 4, y, C_TEXT, C_BG, 316);
  if (pktLock) snprintf(b, sizeof(b), "locked on ch %d%s", pktChan, webChannel() ? " (web on this channel)" : "");
  else snprintf(b, sizeof(b), "hopping 1-13, now ch %d", pktChan);
  txt(b, 4, y + 11, pktLock ? C_AMBER : C_DIM, C_BG, 316);
#endif
}
