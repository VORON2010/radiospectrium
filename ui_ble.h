// Экран BLE (320x240): полоса «кто рядом» и список.
#pragma once

const int PROX_Y = 32, PROX_H = 46;
int bleTop = 0;

int distX(float d) {
  float t = log10f(max(d, 0.3f) / 0.3f) / 2.0f;    // 0.3 .. 30 м
  return 14 + (int)(constrain(t, 0.0f, 1.0f) * 296);
}

void drawProximity(const BleDev *snap, int n) {
  if (!chartOk) return;
  chart.fillSprite(C_BG);
  chart.fillRect(4, 0, 312, PROX_H, C_PANEL);
  for (int i = 0; i < 3; i++) chart.drawFastVLine(6 + i, PROX_H / 2 - 4 + i, 9 - i * 2, C_BLE);
  chart.setTextDatum(TC_DATUM);
  const float marks[] = {0.5f, 1, 2, 5, 10, 20};
  const char *names[] = {"0.5", "1m", "2m", "5m", "10m", "20m"};
  for (int i = 0; i < 6; i++) {
    int x = distX(marks[i]);
    for (int y = 3; y < PROX_H - 12; y += 2) chart.drawPixel(x, y, C_GRID);
    chart.setTextColor(C_DIM);
    chart.drawString(names[i], x, PROX_H - 10, 1);
  }
  chart.setTextDatum(TL_DATUM);

  uint32_t now = millis();
  int nearest = -1;
  float nd = 1e9;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = n - 1; i >= 0; i--) {
      const BleDev &d = snap[i];
      float dist = bleDistance(d.rssi);
      bool fresh = now - d.last < 10000;
      if (fresh != (pass == 1)) continue;
      int x = distX(dist);
      int y = 5 + (d.addr[5] * 7 + d.addr[4]) % (PROX_H - 20);
      uint16_t col = bleIsTracker(d.kind) ? C_AMBER : vendorColor(d.company);
      if (!fresh) col = mix(col, C_PANEL, 70);
      if (bleIsTracker(d.kind)) chart.drawRect(x - 2, y - 2, 5, 5, col);
      else chart.fillCircle(x, y, fresh ? 2 : 1, col);
      if (fresh && dist < nd) { nd = dist; nearest = i; }
    }
  }
  if (nearest >= 0) {
    const BleDev &d = snap[nearest];
    int x = distX(nd);
    int y = 5 + (d.addr[5] * 7 + d.addr[4]) % (PROX_H - 20);
    chart.drawCircle(x, y, 5, C_WHITE);
    char s[24];
    const char *v = vendorName(d.company, d.appleType);
    snprintf(s, sizeof(s), "%s", d.name[0] ? d.name : (v[0] ? v : "nearest"));
    s[14] = 0;
    int lx = x + 9;
    if (lx + (int)strlen(s) * 6 > 314) lx = x - 9 - strlen(s) * 6;
    sprLabel(s, lx, y - 3, C_WHITE);
  }
  chart.pushSprite(0, PROX_Y);
}

void drawBleChrome() {
  tft.fillRect(0, PROX_Y + PROX_H + 4, 320, 10, C_PANEL);
  txt("NAME / ADDRESS", 14, PROX_Y + PROX_H + 5, C_DIM, C_PANEL);
  txt("VENDOR    dBm  DIST  AGE", 122, PROX_Y + PROX_H + 5, C_DIM, C_PANEL);
  drawFooter(hintFor("click:next|2x:sort rssi/new|dist:rough", "up/dn:scroll|OK:sort|back:menu"));
}

void drawBlePage() {
  static BleDev snap[MAX_BLE];
  int active;
  int n = bleSnapshot(snap, active);
  char b[64];

  int y = 20;
  snprintf(b, sizeof(b), " NOW %d ", active);
  txt(b, 4, y + 1, C_BG, C_BLE, 54);
  snprintf(b, sizeof(b), " SEEN %lu ", (unsigned long)bleEverSeen);
  txt(b, 62, y + 1, C_TEXT, C_PANEL2, 66);
  int tr = bleTrackers();
  if (tr) {
    snprintf(b, sizeof(b), " TAGS %d ", tr);
    txt(b, 132, y + 1, C_BG, C_AMBER, 56);
  } else txt(bleActiveScan ? "active scan" : "passive", 134, y + 1, C_DIM, C_BG, 56);
  snprintf(b, sizeof(b), "%.1f new/s", bleNewRate);
  txt(b, 194, y + 1, bleNewRate > 6 ? C_WARN : C_DIM, C_BG, 60);
  txtR(bleByAge ? "new" : "rssi", 316, y + 1, C_DIM, C_BG, 30);

  drawProximity(snap, n);

  uint32_t now = millis();
  const int rows = 13;
  const int ly = PROX_Y + PROX_H + 15;
  if (bleCursor >= n) bleCursor = n - 1;
  if (bleCursor >= 0) {
    if (bleCursor < bleTop) bleTop = bleCursor;
    if (bleCursor >= bleTop + rows) bleTop = bleCursor - rows + 1;
  } else bleTop = 0;
  bleTop = constrain(bleTop, 0, max(0, n - rows));
  for (int i = 0; i < rows; i++) {
    int ry = ly + i * 10;
    int li = bleTop + i;
    bool sel = li == bleCursor;
    uint16_t bg = sel ? C_PANEL2 : rowBg(i);
    if (li >= n) { tft.fillRect(0, ry, 320, 10, bg); continue; }
    const BleDev &d = snap[li];
    uint32_t age = (now - d.last) / 1000;
    bool tag = bleIsTracker(d.kind);
    uint16_t vc = tag ? C_AMBER : vendorColor(d.company);
    tft.fillRect(0, ry, 12, 10, bg);
    tft.fillRect(5, ry + 2, 4, 6, age > 10 ? mix(vc, bg, 80) : vc);
    char nm[20];
    if (d.name[0]) snprintf(nm, sizeof(nm), "%s", d.name);
    else snprintf(nm, sizeof(nm), "%02x:%02x:%02x:%02x:%02x", d.addr[1], d.addr[2], d.addr[3], d.addr[4], d.addr[5]);
    snprintf(b, sizeof(b), "%-17.17s", nm);
    txt(b, 14, ry + 1, d.name[0] ? C_TEXT : C_DIM, bg, 108);
    float dist = bleDistance(d.rssi);
    char ds[8];
    if (dist < 10) snprintf(ds, sizeof(ds), "%4.1fm", dist);
    else snprintf(ds, sizeof(ds), "%4dm", (int)min(dist, 999.0f));
    const char *vn = tag || d.kind == BK_FASTPAIR ? BK_NAMES[d.kind] : vendorName(d.company, d.appleType);
    if (age < 60) snprintf(b, sizeof(b), "%-9.9s %4d %5s %3lus", vn, d.rssi, ds, (unsigned long)age);
    else snprintf(b, sizeof(b), "%-9.9s %4d %5s %3lum", vn, d.rssi, ds, (unsigned long)(age / 60));
    txt(b, 122, ry + 1, tag ? C_AMBER : age > 10 ? C_DIM : C_TEXT, bg, 174);
    signalBars(300, ry + 1, d.rssi, age > 10 ? C_DIM : C_BLE, bg);
    tft.fillRect(296, ry, 4, 10, bg);
    tft.fillRect(312, ry, 8, 10, bg);
  }
}
