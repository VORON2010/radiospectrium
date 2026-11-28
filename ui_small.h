// Маленький экран 1.8" (160x128, ST7735): те же страницы, только компактно.
#pragma once

const int sHDR = 11;

void sHeader() {
  tft.fillRect(0, 0, SW, sHDR, C_PANEL);
  tft.fillRect(0, 0, 3, sHDR, pageColor(page));
  txt(PAGE_NAMES[page], 6, 2, C_WHITE, C_PANEL);
}

void sStatus() {
  char b[28];
  uint16_t fg = C_DIM, bg = C_PANEL;
  if (millis() < alertNow.until) { snprintf(b, sizeof(b), "%.12s", alertNow.text); fg = C_WHITE; bg = C_WARN; }
  else if (millis() < flashUntil) { snprintf(b, sizeof(b), "%.10s", flashMsg); fg = C_BG; bg = C_ACCENT; }
  else if (paused) { strcpy(b, "PAUSED"); fg = C_WHITE; bg = C_WARN; }
  else if (gpsHasFix()) snprintf(b, sizeof(b), "GPS%d %.0ff", gps.sats, fps);
  else snprintf(b, sizeof(b), "%.0ffps", fps);
  tft.fillRect(SW - 76, 0, 76, sHDR, bg);
  txtR(b, SW - 2, 2, fg, bg);
}

void sLine(int row, const char *s, uint16_t col, int y0 = sHDR + 2) {
  char b[30];
  snprintf(b, sizeof(b), "%-26.26s", s);
  txt(b, 2, y0 + row * 10, col, C_BG, SW - 4);
}

// ---------------------------------------------------------------- спектр

void sSpectrum() {
  const int gy = sHDR + 1, gh = 48, wy = gy + gh + 9, wh = SHH - wy;
  // график: по пикселю на канал
  for (int y0 = 0; y0 < gh; y0 += BAND) {
    int rows = min(BAND, gh - y0);
    for (int r = 0; r < rows; r++) {
      int fb = gh - 1 - (y0 + r);
      uint16_t *p = bandBuf + r * CH_N;
      for (int ch = 0; ch < CH_N; ch++) {
        int h = (int)(level[ch] * gh + 0.5f);
        int hp = (int)(peak[ch] * gh);
        uint16_t c;
        if (fb < h) c = fb >= h - 2 ? heat[70 + fb * 185 / gh] : mix(heat[70 + fb * 185 / gh], C_BG, 150);
        else c = chZone[ch] ? bgTint[fb * SH / gh][ch & 1] : bgCol[fb * SH / gh][ch & 1];
        if (hp > h + 1 && fb == hp) c = C_PEAKD;
        p[ch] = c;
      }
    }
    tft.pushImage(0, gy + y0, CH_N, rows, bandBuf);
  }
  // ось и каналы Wi-Fi
  tft.fillRect(0, gy + gh, CH_N, 8, C_BG);
  for (int c : {1, 6, 11}) {
    char b[4];
    snprintf(b, sizeof(b), "%d", c);
    tft.drawFastVLine(wifiCenter(c), gy + gh, 2, C_WIFI);
    txtC(b, wifiCenter(c), gy + gh + 1, C_WIFI);
  }
  // водопад, последние строки
  for (int y0 = 0; y0 < wh; y0 += BAND) {
    int rows = min(BAND, wh - y0);
    for (int r = 0; r < rows; r++) {
      const uint8_t *row = wf[(wfHead + y0 + r) % WH];
      for (int ch = 0; ch < CH_N; ch++) bandBuf[r * CH_N + ch] = heat[row[ch]];
    }
    tft.pushImage(0, wy + y0, CH_N, rows, bandBuf);
  }
  // справа цифры
  const int sx = CH_N + 2;
  char b[12];
  int pk = 0;
  for (int ch = 1; ch < CH_N; ch++) if (level[ch] > level[pk]) pk = ch;
  txt("PEAK", sx, gy, C_DIM, C_BG, 32);
  snprintf(b, sizeof(b), "%d", 2400 + pk);
  txt(level[pk] > 0.02f ? b : "----", sx, gy + 9, C_WHITE, C_BG, 32);
  txt("BAND", sx, gy + 20, C_DIM, C_BG, 32);
  snprintf(b, sizeof(b), "%d%%", (int)(meanOf(level, 0, 83) * 100 + 0.5f));
  txt(b, sx, gy + 29, C_ACCENT, C_BG, 32);
  txt("SIG", sx, gy + 40, C_DIM, C_BG, 32);
  char s[12] = "quiet";
  if (sigN) sigShort(sigs[0], s, sizeof(s));
  s[5] = 0;
  txt(s, sx, gy + 49, sigN ? sigColor(sigs[0].type) : C_DIM, C_BG, 32);
  snprintf(b, sizeof(b), "x%d", wfSpeed);
  txt("WF", sx, wy, C_DIM, C_BG, 32);
  txt(b, sx, wy + 9, C_TEXT, C_BG, 32);
}

// ---------------------------------------------------------------- списки

void sWifi() {
  int idx[MAX_NETS];
  int n = sortedNets(idx);
  char b[32];
  WifiSummary ws = wifiSummary();
  snprintf(b, sizeof(b), "%d nets %d open %d twin", n, ws.open, ws.twins);
  sLine(0, b, ws.twins ? C_AMBER : C_DIM);
  const int rows = 10;
  if (wifiCursor >= n) wifiCursor = n - 1;
  int top = wifiCursor >= rows ? wifiCursor - rows + 1 : 0;
  for (int i = 0; i < rows; i++) {
    int y = sHDR + 12 + i * 10;
    int li = top + i;
    uint16_t bg = li == wifiCursor ? C_PANEL2 : rowBg(i);
    if (li >= n) { tft.fillRect(0, y, SW, 10, bg); continue; }
    const Net &nt = nets[idx[li]];
    signalBars(1, y + 1, nt.rssi, netColor(nt), bg);
    snprintf(b, sizeof(b), "%-14.14s%3d%4d", nt.ssid[0] ? nt.ssid : "<hidden>", nt.ch, nt.rssi);
    txt(b, 14, y + 1, nt.sec == SEC_OPEN ? C_WARN : (nt.flags & NF_TWIN) ? C_AMBER : C_TEXT, bg, SW - 14);
  }
}

void sBle() {
  static BleDev snap[MAX_BLE];
  int act;
  int n = bleSnapshot(snap, act);
  char b[32];
  snprintf(b, sizeof(b), "now %d seen %lu tags %d", act, (unsigned long)bleEverSeen, bleTrackers());
  sLine(0, b, C_DIM);
  const int rows = 10;
  int top = bleCursor >= rows ? bleCursor - rows + 1 : 0;
  for (int i = 0; i < rows; i++) {
    int y = sHDR + 12 + i * 10;
    int li = top + i;
    uint16_t bg = li == bleCursor ? C_PANEL2 : rowBg(i);
    if (li >= n) { tft.fillRect(0, y, SW, 10, bg); continue; }
    const BleDev &d = snap[li];
    const char *v = vendorName(d.company, d.appleType);
    bool tag = bleIsTracker(d.kind);
    snprintf(b, sizeof(b), "%-13.13s%4.1fm%4d", d.name[0] ? d.name : tag ? BK_NAMES[d.kind] : (v[0] ? v : "?"), bleDistance(d.rssi), d.rssi);
    tft.fillRect(0, y, 3, 10, tag ? C_AMBER : vendorColor(d.company));
    txt(b, 5, y + 1, tag ? C_AMBER : C_TEXT, bg, SW - 5);
  }
}

void sPkt() {
  char b[32];
#if HAS_PROMISC
  uint32_t mx = 1;
  for (int c = 0; c < 13; c++) { uint32_t t = 0; for (int k = 0; k < PK_COUNT; k++) t += pktCh[c].n[k]; mx = max(mx, t); }
  const int by = sHDR + 2, bh = 40;
  tft.fillRect(0, by, SW, bh + 9, C_BG);
  for (int c = 0; c < 13; c++) {
    uint32_t t = 0;
    for (int k = 0; k < PK_COUNT; k++) t += pktCh[c].n[k];
    int h = (int)(sqrtf((float)t / mx) * bh);
    int x = 4 + c * 12;
    tft.fillRect(x, by + bh - h, 9, h, pktCh[c].n[PK_DEAUTH] ? C_WARN : C_PKT);
    if (c + 1 == pktChan) tft.drawFastHLine(x, by + bh + 1, 9, pktLock ? C_AMBER : C_WHITE);
  }
  int y0 = by + bh + 4;
  const char *names[PK_COUNT] = { "beacon", "probe", "resp", "data", "deauth", "other" };
  for (int k = 0; k < PK_COUNT; k++) {
    snprintf(b, sizeof(b), "%-7s%8lu", names[k], (unsigned long)pktTotal[k]);
    sLine(k, b, k == PK_DEAUTH && pktTotal[k] ? C_WARN : C_TEXT, y0);
  }
  snprintf(b, sizeof(b), "tx %u probe %u ch%d%s", uniqTxN, uniqProbeN, pktChan, pktLock ? " L" : "");
  sLine(6, b, C_DIM, y0);
#else
  sLine(0, "802.11 frames: ESP32 only", C_DIM);
#endif
}

void sSub() {
#if HAS_CC1101
  char b[32];
  if (!ccOk) { sLine(0, "CC1101 not found", C_WARN); return; }
  const int gy = sHDR + 2, gh = 50;
  for (int y0 = 0; y0 < gh; y0 += BAND) {
    int rows = min(BAND, gh - y0);
    for (int r = 0; r < rows; r++) {
      int fb = gh - 1 - (y0 + r);
      for (int x = 0; x < SW; x++) {
        int i = x * SUB_N / SW;
        int h = constrain((int)((subLevel[i] + 120) * gh / 90), 0, gh);
        bandBuf[r * SW + x] = fb < h ? mix(C_SUB, C_BG, 80 + fb * 160 / gh) : (fb % 12 == 0 && x % 3 == 0 ? C_GRID : C_BG);
      }
    }
    tft.pushImage(0, gy + y0, SW, rows, bandBuf);
  }
  int pk = subPeakIndex();
  int y0 = gy + gh + 2;
  if (subListen) snprintf(b, sizeof(b), "LISTEN %.2f %4.0f", subFreq, subRssi);
  else snprintf(b, sizeof(b), "%s pk %.2f %.0f", SUB_BANDS[cfg.subBand].name, subPointMhz(pk), subLevel[pk]);
  sLine(0, b, C_TEXT, y0);
  if (burstCount) {
    const Burst &bu = bursts[(burstHead - 1 + BURSTS) % BURSTS];
    snprintf(b, sizeof(b), "%.2f %dms %up", bu.mhz, bu.ms, bu.n);
    sLine(1, b, C_SUB, y0);
    sLine(2, bu.guess, C_DIM, y0);
    drawPulseWave(2, y0 + 32, SW - 4, 10, bu.p, min((int)bu.n, 64), C_SUB, C_PANEL);
  } else {
    sLine(1, subListen ? "waiting for burst" : "OK: listen on peak", C_DIM, y0);
    sLine(2, "", C_DIM, y0);
  }
  snprintf(b, sizeof(b), "bursts %lu", (unsigned long)burstTotal);
  sLine(4, b, C_DIM, y0);
#else
  sLine(0, "no CC1101 support", C_DIM);
#endif
}

void sGps() {
  char b[32];
  bool fix = gpsHasFix();
  sLine(0, fix ? "FIX" : gpsSeen ? "searching..." : "no data", fix ? C_ACCENT : gpsSeen ? C_AMBER : C_WARN);
  snprintf(b, sizeof(b), "lat %11.6f", gps.lat); sLine(1, b, fix ? C_WHITE : C_DIM);
  snprintf(b, sizeof(b), "lon %11.6f", gps.lon); sLine(2, b, fix ? C_WHITE : C_DIM);
  snprintf(b, sizeof(b), "sats %d/%d hdop %.1f", gps.sats, gps.inView, gps.hdop); sLine(3, b, C_TEXT);
  snprintf(b, sizeof(b), "alt %.0fm %.1fkm/h", gps.alt, gps.kmh); sLine(4, b, C_TEXT);
  uint32_t u = gpsUtc() % 86400;
  snprintf(b, sizeof(b), "UTC %02lu:%02lu:%02lu", (unsigned long)(u / 3600), (unsigned long)(u / 60 % 60), (unsigned long)(u % 60));
  sLine(5, b, C_GPS);
  // уровни спутников
  const int by = SHH - 2, bh = 36;
  tft.fillRect(0, by - bh, SW, bh, C_BG);
  for (int i = 0; i < min((int)gps.satN, 16); i++) {
    int h = min((int)gps.sat[i].snr, 50) * bh / 50;
    tft.fillRect(2 + i * 10, by - h, 7, h, snrColor(gps.sat[i].snr));
  }
}

void sStats() {
  static float duty[CH_N];
  dutyOf(duty);
  char b[32];
  float score[3];
  int best = bestWifiChannel(duty, score);
  if (nrfOk) {
    int busiest = 0;
    for (int ch = 0; ch < CH_N; ch++) if (duty[ch] > duty[busiest]) busiest = ch;
    snprintf(b, sizeof(b), "load now %d%% avg %.0f%%", (int)(meanOf(level, 0, 83) * 100), meanOf(duty, 0, 83) * 100); sLine(0, b, C_ACCENT);
    snprintf(b, sizeof(b), "busiest %d MHz", 2400 + busiest); sLine(1, b, C_TEXT);
    snprintf(b, sizeof(b), "cleanest %d MHz", 2400 + cleanestChannel(duty)); sLine(2, b, C_AMBER);
    snprintf(b, sizeof(b), "zigbee best ch %d", bestZigbee(duty)); sLine(3, b, C_TEXT);
  } else { sLine(0, "no nRF24", C_WARN); sLine(1, "", C_DIM); sLine(2, "", C_DIM); sLine(3, "", C_DIM); }
  snprintf(b, sizeof(b), "wifi best ch %d", best); sLine(4, b, C_WIFI);
  snprintf(b, sizeof(b), "1/6/11 %.0f %.0f %.0f%%", score[0] * 100, score[1] * 100, score[2] * 100); sLine(5, b, C_WIFI);
  snprintf(b, sizeof(b), "ble %d of %lu", bleActiveCount(), (unsigned long)bleEverSeen); sLine(6, b, C_BLE);
  char nm[28] = "quiet";
  if (sigN) sigName(sigs[0], nm, sizeof(nm));
  sLine(7, nm, sigN ? sigColor(sigs[0].type) : C_DIM);
  fmtUptime(b, sizeof(b), (millis() - statsFrom) / 1000);
  sLine(8, b, C_DIM);
  snprintf(b, sizeof(b), "%s heap %uK", BOARD_NAME, (unsigned)(heapFree() / 1024));
  sLine(9, b, C_DIM);
}

void sLog() {
  char b[40];
  snprintf(b, sizeof(b), "%lu rec %.0fK sent %.0fK", (unsigned long)logTotal, logSize / 1024.0f, logSent / 1024.0f);
  sLine(0, b, C_DIM);
  for (int i = 0; i < 10; i++) {
    const LogRow *r = logRow(logTop + i);
    int y = sHDR + 12 + i * 10;
    if (!r) { tft.fillRect(0, y, SW, 10, rowBg(i)); continue; }
    tft.fillRect(0, y, 3, 10, logColor(r->type));
    snprintf(b, sizeof(b), "%-25.25s", r->text);
    txt(b, 5, y + 1, r->type == LT_ALERT ? C_WARN : C_TEXT, rowBg(i), SW - 5);
  }
}

void sSet() {
  char label[32], val[32], b[40];
  const int rows = 11;
  if (setSel >= setRowsN) setSel = setRowsN - 1;
  if (setSel < setTop) setTop = setSel;
  if (setSel >= setTop + rows) setTop = setSel - rows + 1;
  for (int i = 0; i < rows; i++) {
    int y = sHDR + 2 + i * 10;
    int k = setTop + i;
    uint16_t bg = k == setSel ? C_PANEL2 : C_BG;
    if (k >= setRowsN) { tft.fillRect(0, y, SW, 10, C_BG); continue; }
    uint16_t vc;
    setRowText(setRows[k], label, val, vc);
    snprintf(b, sizeof(b), "%-14.14s", label);
    txt(b, 2, y + 1, k == setSel ? C_WHITE : C_TEXT, bg, 86);
    snprintf(b, sizeof(b), "%.12s", val);
    txtR(b, SW - 2, y + 1, vc, bg, 72);
  }
}

void sHome() {
  char b[16];
  const int rh = 13;
  for (int i = 0; i < menuN && i < 9; i++) {
    int y = sHDR + 1 + i * rh;
    int p = menuPages[i];
    bool sel = i == menuSel;
    uint16_t bg = sel ? C_PANEL2 : C_BG;
    tft.fillRect(0, y, SW, rh - 1, bg);
    if (sel) tft.fillRect(0, y, 2, rh - 1, pageColor(p));
    drawIcon(p, 5, y + 2, sel ? pageColor(p) : C_DIM, bg);
    txt(PAGE_TITLES[p], 19, y + 3, sel ? C_WHITE : C_TEXT, bg);
    b[0] = 0;
    switch (p) {
      case P_SPEC: if (nrfOk) snprintf(b, sizeof(b), "%d%%", (int)(meanOf(level, 0, 83) * 100)); else strcpy(b, "no nRF"); break;
      case P_HUNT: snprintf(b, sizeof(b), "%d", 2400 + huntCh); break;
      case P_WIFI: snprintf(b, sizeof(b), "%d nets", netCount); break;
      case P_BLE: snprintf(b, sizeof(b), "%d near", bleActiveCount()); break;
      case P_SUB: strcpy(b, ccOk ? SUB_BANDS[cfg.subBand].name : "no CC"); break;
      case P_GPS: snprintf(b, sizeof(b), gpsHasFix() ? "%d sats" : "no fix", gps.sats); break;
      case P_LOG: snprintf(b, sizeof(b), "%lu", (unsigned long)logTotal); break;
      case P_SET: strcpy(b, theme->name); break;
      case P_PET: snprintf(b, sizeof(b), "Lv%d %s", petLevel(pet.xp), MOOD_NAMES[petMood]); break;
      case P_GAME: strcpy(b, "snake pong"); break;
    }
    txtR(b, SW - 3, y + 3, C_DIM, bg);
  }
}

void sPet();
void sHunt();

void drawSmall() {
  switch (page) {
    case P_HOME: sHome(); break;
    case P_SPEC: if (nrfOk) sSpectrum(); else sLine(0, cfg.useNrf ? "nRF24 not found" : "nRF24 off", C_WARN); break;
    case P_WIFI: sWifi(); break;
    case P_PKT: sPkt(); break;
    case P_BLE: sBle(); break;
    case P_SUB: sSub(); break;
    case P_GPS: sGps(); break;
    case P_STATS: sStats(); break;
    case P_LOG: sLog(); break;
    case P_PET: sPet(); break;
    case P_HUNT: sHunt(); break;
    case P_SET: sSet(); break;
  }
  sStatus();
}
