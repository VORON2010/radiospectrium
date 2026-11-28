// HUNT: найти, где стоит передатчик, и кто в эфире вещает без перерыва (камеры, радионяни).
// nRF24 на этой странице сканирует не весь диапазон, а 7 каналов вокруг цели — так стрелка живее.
#pragma once

int huntCh = 111;                        // цель, МГц от 2400
float huntLvl = 0, huntPeak = 0, huntFast = 0;
uint8_t huntHist[120];                   // уровень за последние 60 с, по 0.5 с
int huntHistHead = 0;
uint32_t huntHistAt = 0, huntPeakAt = 0;
float huntPrev = 0;                      // уровень полминуты назад — теплее или холоднее

// кто вещает постоянно: канал держится занятым больше 10 с подряд
struct Steady { uint8_t ch; uint32_t since, last; float lvl; };
const int STEADY_N = 6;
Steady steady[STEADY_N];
int steadyN = 0;

void huntTrackSteady() {
  uint32_t now = millis();
  for (int i = 0; i < sigN; i++) {
    const Sig &s = sigs[i];
    if (s.type != SG_CARRIER && !(s.type == SG_NARROW && slowAvg[s.ch] > 0.2f)) continue;
    int k = -1;
    for (int j = 0; j < steadyN; j++) if (abs(steady[j].ch - s.ch) <= 4) { k = j; break; }
    if (k < 0) {
      if (steadyN < STEADY_N) k = steadyN++;
      else { k = 0; for (int j = 1; j < steadyN; j++) if (steady[j].last < steady[k].last) k = j; }
      steady[k] = { s.ch, now, now, s.lvl };
      continue;
    }
    if (now - steady[k].last > 5000) steady[k].since = now;   // был перерыв — считаем заново
    steady[k].ch = s.ch;
    steady[k].last = now;
    steady[k].lvl = s.lvl;
  }
  for (int j = 0; j < steadyN;) {
    bool dup = false;
    for (int i = 0; i < j; i++)
      if (abs(steady[i].ch - steady[j].ch) <= 4) { steady[i].since = min(steady[i].since, steady[j].since); steady[i].last = max(steady[i].last, steady[j].last); dup = true; }
    if (dup || now - steady[j].last > 60000) steady[j] = steady[--steadyN];
    else j++;
  }
}

bool steadyLong(const Steady &s) { return millis() - s.last < 5000 && s.last - s.since > 10000; }

// частый замер вокруг цели вместо полной развёртки
void huntSweep() {
  int hits = 0, n = 0;
  for (int rep = 0; rep < 12; rep++) {
    for (int ch = max(0, huntCh - 3); ch <= min(CH_N - 1, huntCh + 3); ch++) {
      radio.ce(LOW);
      radio.setChannel(ch);
      radio.ce(HIGH);
      delayMicroseconds(SETTLE_US);
      for (int s = 0; s < SAMPLES; s++) {
        if (s) delayMicroseconds(GAP_US);
        bool h = radio.testRPD();
        // центр важнее краёв: так видно, что стрелка именно про эту частоту
        int w = abs(ch - huntCh) <= 1 ? 2 : 1;
        hits += h * w;
        n += w;
      }
    }
    pollInput();
  }
  float v = n ? hits / (float)n : 0;
  huntFast = v;
  huntLvl += (v - huntLvl) * 0.35f;
  uint32_t now = millis();
  if (huntLvl > huntPeak) { huntPeak = huntLvl; huntPeakAt = now; }
  else if (now - huntPeakAt > 4000) huntPeak = max(huntLvl, huntPeak * 0.995f);
  if (now - huntHistAt >= 500) {
    huntHistAt = now;
    huntPrev = huntHist[(huntHistHead + 60) % 120] / 255.0f;
    huntHistHead = (huntHistHead + 1) % 120;
    huntHist[huntHistHead] = (uint8_t)(huntLvl * 255);
  }
  frames++;
  fpsFrames++;
}

// цель — самый долгий постоянный передатчик, а если таких нет — самый сильный пик
void huntAuto() {
  int best = -1;
  for (int j = 0; j < steadyN; j++)
    if (best < 0 || steady[j].last - steady[j].since > steady[best].last - steady[best].since) best = j;
  if (best >= 0) { huntCh = steady[best].ch; return; }
  int pk = 0;
  for (int ch = 1; ch < CH_N; ch++) if (slowAvg[ch] > slowAvg[pk]) pk = ch;
  huntCh = pk;
}

void huntSet(int ch) {
  huntCh = constrain(ch, 0, CH_N - 1);
  huntLvl = huntPeak = 0;
  memset(huntHist, 0, sizeof(huntHist));
}

// ================================================================= экран 320x240

void drawHuntChrome() {
  drawFooter(hintFor("click:next|2x:auto target|hold:pause", "up/dn:freq|OK:auto|back:menu"));
}

void drawHuntPage() {
  char b[48];
  if (!nrfOk) { drawNoNrf(20, 60, 280); return; }
  // слева: большая цифра и шкала
  const int x = 6, y = 22;
  snprintf(b, sizeof(b), "%d MHz", 2400 + huntCh);
  txt(b, x, y, C_WHITE, C_BG, 150, 4);
  int nw = nearestWifi(huntCh);
  if (nw && abs(wifiCenter(nw) - huntCh) <= 8) snprintf(b, sizeof(b), "inside Wi-Fi ch %d", nw);
  else if (huntCh > 95) snprintf(b, sizeof(b), "above Wi-Fi: video, drones");
  else snprintf(b, sizeof(b), "nRF ch %d", huntCh);
  txt(b, x, y + 28, C_DIM, C_BG, 150);

  int pct = (int)(huntLvl * 100 + 0.5f);
  snprintf(b, sizeof(b), "%d%%", pct);
  uint16_t col = pct > 60 ? C_WARN : pct > 25 ? C_AMBER : pct > 5 ? C_ACCENT : C_DIM;
  txt(b, x, y + 44, col, C_BG, 150, 4);
  // теплее / холоднее за полминуты
  float d = huntLvl - huntPrev;
  const char *trend = d > 0.08f ? "warmer" : d < -0.08f ? "colder" : "same";
  txt(trend, x + 90, y + 52, d > 0.08f ? C_ACCENT : d < -0.08f ? C_AMBER : C_DIM, C_BG, 60);

  // горизонтальная шкала с пиком
  const int bx = x, by = y + 76, bw = 150, bh = 14;
  int f = (int)(huntLvl * bw), p = (int)(huntPeak * bw);
  tft.fillRect(bx, by - 3, bw, bh + 6, C_BG);
  for (int i = 0; i < bw; i += 3) {
    uint16_t c = i < f ? heat[70 + i * 185 / bw] : C_PANEL;
    tft.fillRect(bx + i, by, 2, bh, c);
  }
  tft.fillRect(bx + min(p, bw - 2), by - 3, 2, bh + 6, C_WHITE);

  // справа: кто вещает постоянно
  const int lx = 170, ly = 22;
  txt("ALWAYS ON AIR", lx, ly, C_DIM, C_BG, 146);
  int shown = 0;
  for (int j = 0; j < steadyN && shown < 5; j++) {
    const Steady &s = steady[j];
    int ry = ly + 12 + shown * 14;
    bool longOn = steadyLong(s);
    uint32_t dur = (s.last - s.since) / 1000;
    tft.fillRect(lx, ry, 146, 13, abs(s.ch - huntCh) <= 2 ? C_PANEL2 : C_BG);
    snprintf(b, sizeof(b), "%d", 2400 + s.ch);
    txt(b, lx + 2, ry + 3, longOn ? C_WARN : C_TEXT, abs(s.ch - huntCh) <= 2 ? C_PANEL2 : C_BG);
    if (dur < 60) snprintf(b, sizeof(b), "%lus", (unsigned long)dur);
    else snprintf(b, sizeof(b), "%lum", (unsigned long)(dur / 60));
    txt(b, lx + 34, ry + 3, C_DIM, abs(s.ch - huntCh) <= 2 ? C_PANEL2 : C_BG);
    int w = (int)(s.lvl * 70);
    tft.fillRect(lx + 70, ry + 4, w, 5, longOn ? C_WARN : C_AMBER);
    tft.fillRect(lx + 70 + w, ry + 4, 72 - w, 5, C_PANEL);
    shown++;
  }
  for (; shown < 5; shown++) tft.fillRect(lx, ly + 12 + shown * 14, 146, 13, C_BG);
  if (!steadyN) txt("nothing steady yet", lx + 2, ly + 15, C_DIM);
  txt("red: on air > 10 s, like a", lx, ly + 84, C_DIM, C_BG, 146);
  txt("camera or baby monitor", lx, ly + 94, C_DIM, C_BG, 146);

  // история за минуту
  if (chartOk) {
    const int hy = 126, hh = STRIP;
    chart.fillSprite(C_BG);
    sprDottedH(24, 318, 0, C_GRID);
    sprDottedH(24, 318, hh / 2, C_GRID);
    chart.setTextColor(C_DIM);
    chart.drawString("100", 0, 0, 1);
    chart.drawString("-60s", 24, hh - 8, 1);
    int px = -1, py = 0;
    for (int i = 0; i < 120; i++) {
      int v = huntHist[(huntHistHead + 1 + i) % 120];
      int xx = 24 + i * 294 / 119, yy = hh - 2 - v * (hh - 4) / 255;
      if (v) chart.drawFastVLine(xx, yy, hh - 2 - yy, mix(heat[70 + v * 185 / 255], C_BG, 110));
      if (px >= 0) chart.drawLine(px, py, xx, yy, heat[70 + v * 185 / 255]);
      px = xx; py = yy;
    }
    chart.pushSprite(0, hy);
  }
  // как пользоваться — одна строка
  txt("walk around: the number grows near the source", 6, 182, C_DIM, C_BG, 310);
  txt("a directional antenna helps a lot", 6, 194, C_DIM, C_BG, 310);
  snprintf(b, sizeof(b), "now %d%%  peak %d%%  %.0f looks/s", (int)(huntFast * 100), (int)(huntPeak * 100), fps);
  txt(b, 6, 210, C_TEXT, C_BG, 310);
}

void sHunt() {
  char b[32];
  if (!nrfOk) { sLine(0, "nRF24 not found", C_WARN); return; }
  snprintf(b, sizeof(b), "%d MHz", 2400 + huntCh);
  txt(b, 2, sHDR + 3, C_WHITE, C_BG, 100, 2);
  int pct = (int)(huntLvl * 100 + 0.5f);
  snprintf(b, sizeof(b), "%3d%%", pct);
  txtR(b, SW - 2, sHDR + 3, pct > 60 ? C_WARN : pct > 25 ? C_AMBER : C_ACCENT, C_BG, 56, 2);
  int f = (int)(huntLvl * (SW - 4)), p = (int)(huntPeak * (SW - 4));
  tft.fillRect(2, sHDR + 22, f, 8, C_AMBER);
  tft.fillRect(2 + f, sHDR + 22, SW - 4 - f, 8, C_PANEL);
  tft.fillRect(2 + min(p, SW - 6), sHDR + 20, 2, 12, C_WHITE);
  sLine(3, "always on air:", C_DIM);
  for (int j = 0; j < 5; j++) {
    if (j < steadyN) {
      uint32_t dur = (steady[j].last - steady[j].since) / 1000;
      snprintf(b, sizeof(b), "%d  %lus %s", 2400 + steady[j].ch, (unsigned long)dur, steadyLong(steady[j]) ? "steady" : "");
      sLine(4 + j, b, steadyLong(steady[j]) ? C_WARN : C_TEXT);
    } else sLine(4 + j, "", C_DIM);
  }
}
