// Мастер первого запуска: управление, тема, модули (с проверкой, что они на месте), сеть.
// Запускается, пока настройки не сохранены, или если держать кнопку на плате при включении.
#pragma once

enum { WZ_HELLO, WZ_CONTROL, WZ_THEME, WZ_MODULES, WZ_NET, WZ_DONE, WZ_COUNT };

int wzStep = 0, wzSel = 0;
bool wzTouchedNrf = false, wzTouchedCc = false, wzTouchedGps = false;
uint32_t wzGpsFrom = 0;

int wzOptions(int step) {
  switch (step) {
    case WZ_CONTROL: return HAS_WIFI ? CTRL_COUNT : CTRL_COUNT - 1;
    case WZ_THEME: return THEME_COUNT;
    case WZ_MODULES: return 1 + HAS_CC1101 + 1 + 1;   // nRF, CC1101, GPS, дальше
    case WZ_NET: return WEB_COUNT;
  }
  return 1;
}

const char *ctrlHelp(int c, char *b, int n) {
  switch (c) {
    case CTRL_BOARD: snprintf(b, n, "Only the button on the board. Click: next, double: choose, hold: pause."); break;
    case CTRL_BUTTONS: snprintf(b, n, "Up %d, Down %d, OK %d, Back %d to GND. Hold up/down to switch pages.", PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_OK, PIN_BTN_BACK); break;
    case CTRL_JOY:
      if (PIN_JOY_X < 0) snprintf(b, n, "This board has no ADC for a joystick.");
      else snprintf(b, n, "Joystick X %d, Y %d, press %d. Left/right: pages, up/down: lists.", PIN_JOY_X, PIN_JOY_Y, PIN_JOY_SW);
      break;
    case CTRL_WEB: snprintf(b, n, "Phone or PC through the device's own Wi-Fi. The screen just shows."); break;
  }
  return b;
}

// перенос по словам в ширину
int wrapText(const char *s, int x, int y, int w, uint16_t col, int maxLines) {
  int perLine = w / 6, line = 0;
  char buf[64];
  while (*s && line < maxLines) {
    int len = strlen(s);
    int take = min(len, perLine);
    if (take < len) {
      int sp = take;
      while (sp > 0 && s[sp] != ' ') sp--;
      if (sp > 0) take = sp;
    }
    memcpy(buf, s, take);
    buf[take] = 0;
    txt(buf, x, y + line * 10, col, C_BG, w);
    s += take;
    while (*s == ' ') s++;
    line++;
  }
  for (; line < maxLines; line++) tft.fillRect(x, y + line * 10, w, 10, C_BG);
  return line;
}

void wzDraw(bool full) {
  int W = SW, H = SHH;
  int m = big ? 12 : 4;
  char b[96];
  if (full) {
    tft.fillScreen(C_BG);
    tft.fillRect(0, 0, W, big ? 22 : 14, C_PANEL);
    tft.drawFastHLine(0, big ? 22 : 14, W, C_GRID);
    snprintf(b, sizeof(b), "SETUP %d/%d", wzStep + 1, WZ_COUNT);
    txt(b, m, big ? 7 : 3, C_DIM, C_PANEL);
    // точки шагов
    for (int i = 0; i < WZ_COUNT; i++) tft.fillRect(W - m - (WZ_COUNT - i) * 8, big ? 9 : 5, 5, 4, i <= wzStep ? C_ACCENT : C_GRID);
  }
  const char *title = "";
  switch (wzStep) {
    case WZ_HELLO: title = FW_NAME " " FW_VERSION; break;
    case WZ_CONTROL: title = "How will you control it?"; break;
    case WZ_THEME: title = "Theme"; break;
    case WZ_MODULES: title = "Modules"; break;
    case WZ_NET: title = "Network"; break;
    case WZ_DONE: title = "Ready"; break;
  }
  int y = big ? 30 : 18;
  txt(title, m, y, C_WHITE, C_BG, W - 2 * m, big ? 4 : 2);
  y += big ? 30 : 18;
  int tw = W - 2 * m;
  int rh = big ? 18 : 12;

  if (wzStep == WZ_HELLO) {
    snprintf(b, sizeof(b), "Board %s, screen %dx%d%s.", BOARD_NAME, SW, SHH, HAS_TOUCH ? ", touch" : "");
    y += wrapText(b, m, y, tw, C_TEXT, 2) * 10 + 6;
    y += wrapText("A few questions, then the scanner starts. Everything can be changed later in SETUP or on the site.", m, y, tw, C_DIM, 4) * 10 + 8;
    wrapText("Board button: click = next option, double click = choose, hold = back.", m, y, tw, C_ACCENT, 3);
    txt(" OK: start ", m, H - (big ? 22 : 13), C_BG, C_ACCENT);
    return;
  }
  if (wzStep == WZ_DONE) {
    const char *lines[6];
    char l1[48], l2[48], l3[64], l4[48];
    snprintf(l1, sizeof(l1), "control   %s", CTRL_NAMES[cfg.control]);
    snprintf(l2, sizeof(l2), "theme     %s", theme->name);
    snprintf(l3, sizeof(l3), "modules   %s%s%s", cfg.useNrf ? "nRF24 " : "", cfg.useCc ? "CC1101 " : "", cfg.useGps ? "GPS" : "");
    snprintf(l4, sizeof(l4), "network   %s", WEB_NAMES[cfg.web]);
    lines[0] = l1; lines[1] = l2; lines[2] = l3; lines[3] = l4;
    for (int i = 0; i < 4; i++) { txt(lines[i], m, y, C_TEXT, C_BG, tw); y += big ? 14 : 10; }
    y += 6;
    if (cfg.web != WEB_OFF) {
      snprintf(b, sizeof(b), "Site: join Wi-Fi BLACKBOX-%04X, password %s, open 192.168.4.1", (unsigned)(chipId() & 0xFFFF), cfg.apPass);
      y += wrapText(b, m, y, tw, C_WIFI, 3) * 10 + 4;
    }
    wrapText("Hold the board button while powering on to run this again.", m, y, tw, C_DIM, 2);
    txt(" OK: start scanning ", m, H - (big ? 22 : 13), C_BG, C_ACCENT);
    return;
  }

  int n = wzOptions(wzStep);
  int helpY = y + n * rh + 6;
  for (int i = 0; i < n; i++) {
    int ry = y + i * rh;
    bool sel = i == wzSel;
    uint16_t bg = sel ? C_PANEL2 : C_BG;
    tft.fillRect(m - 4, ry, tw + 8, rh - 2, bg);
    if (sel) tft.fillRect(m - 4, ry, 3, rh - 2, C_ACCENT);
    char label[40] = "", val[24] = "";
    uint16_t vc = C_DIM;
    bool chosen = false;
    switch (wzStep) {
      case WZ_CONTROL: strcpy(label, CTRL_NAMES[i]); chosen = cfg.control == i; break;
      case WZ_THEME: strcpy(label, THEMES[i].name); chosen = cfg.theme == i; break;
      case WZ_NET: strcpy(label, WEB_NAMES[i]); chosen = cfg.web == i; break;
      case WZ_MODULES: {
        int k = i;
        if (!HAS_CC1101 && k >= 1) k++;
        if (k == 0) { strcpy(label, "nRF24L01 2.4 GHz"); snprintf(val, sizeof(val), "%s %s", cfg.useNrf ? "[on] " : "[off]", nrfOk ? "found" : "not found"); vc = nrfOk ? C_ACCENT : C_WARN; }
        else if (k == 1) { strcpy(label, "CC1101 sub-GHz"); snprintf(val, sizeof(val), "%s %s", cfg.useCc ? "[on] " : "[off]", ccOk ? "found" : "not found"); vc = ccOk ? C_ACCENT : C_WARN; }
        else if (k == 2) { strcpy(label, "GPS (NEO-6M etc)"); snprintf(val, sizeof(val), "%s %s", cfg.useGps ? "[on] " : "[off]", gpsSeen ? "data ok" : "listening"); vc = gpsSeen ? C_ACCENT : C_AMBER; }
        else strcpy(label, "Continue >");
        break;
      }
    }
    if (chosen) tft.fillCircle(m + 3, ry + rh / 2 - 1, 2, C_ACCENT);
    txt(label, m + 10, ry + (big ? 1 : 2), sel ? C_WHITE : C_TEXT, bg, 0, big ? 2 : 1);
    if (val[0]) txtR(val, m + tw, ry + (big ? 4 : 2), vc, bg);
  }
  // пояснение к выбранному
  b[0] = 0;
  if (wzStep == WZ_CONTROL) ctrlHelp(wzSel, b, sizeof(b));
  else if (wzStep == WZ_THEME) snprintf(b, sizeof(b), "The whole screen shows the theme while you pick it.");
  else if (wzStep == WZ_MODULES) {
    int k = wzSel; if (!HAS_CC1101 && k >= 1) k++;
    if (k == 0) snprintf(b, sizeof(b), "CE %d, CSN %d. Shares SPI with the screen.", PIN_NRF_CE, PIN_NRF_CSN);
    else if (k == 1) snprintf(b, sizeof(b), "CS %d, GDO0 %d. Same SPI. Receive only.", PIN_CC_CS, PIN_CC_GDO0);
    else if (k == 2) snprintf(b, sizeof(b), "GPS TX -> pin %d, %d baud. Fix needs open sky.", PIN_GPS_RX, GPS_BAUD);
    else snprintf(b, sizeof(b), "OK on a module turns it on or off.");
  } else if (wzStep == WZ_NET) {
    if (wzSel == WEB_OFF) snprintf(b, sizeof(b), "No site. Wi-Fi only listens.");
    else if (wzSel == WEB_AP) snprintf(b, sizeof(b), "The box makes its own Wi-Fi, open 192.168.4.1 on the phone.");
    else snprintf(b, sizeof(b), "Joins your Wi-Fi (set it on the site first). Needed to send the log to a server.");
  }
  wrapText(b, m, helpY, tw, C_DIM, big ? 4 : 3);
}

void wzEnterStep(int s) {
  wzStep = constrain(s, 0, WZ_COUNT - 1);
  wzSel = 0;
  if (wzStep == WZ_CONTROL) wzSel = cfg.control;
  if (wzStep == WZ_THEME) wzSel = cfg.theme;
  if (wzStep == WZ_NET) wzSel = cfg.web;
  if (wzStep == WZ_MODULES) {
    // проверяем, что подключено: так меньше гадать с проводами
    cfg.useNrf = 1;
    nrfOk = nrfInit();
    if (!wzTouchedNrf) cfg.useNrf = nrfOk || !HAS_WIFI;
    if (HAS_CC1101) {
      cfg.useCc = 1;
      ccOk = ccInit();
      if (!wzTouchedCc) cfg.useCc = ccOk;
    }
    cfg.useGps = 1;
    gpsInit();
    wzGpsFrom = millis();
  }
  wzDraw(true);
}

void wzToggleModule(int i) {
  int k = i;
  if (!HAS_CC1101 && k >= 1) k++;
  if (k == 0) { cfg.useNrf = !cfg.useNrf; wzTouchedNrf = true; }
  else if (k == 1) { cfg.useCc = !cfg.useCc; wzTouchedCc = true; }
  else if (k == 2) { cfg.useGps = !cfg.useGps; wzTouchedGps = true; }
  else { if (!wzTouchedGps) cfg.useGps = gpsSeen; wzEnterStep(HAS_WIFI ? WZ_NET : WZ_DONE); return; }
  wzDraw(false);
}

void wzChoose() {
  switch (wzStep) {
    case WZ_HELLO: wzEnterStep(WZ_CONTROL); break;
    case WZ_CONTROL:
      cfg.control = wzSel;
      if (cfg.control == CTRL_WEB && cfg.web == WEB_OFF) cfg.web = WEB_AP;
      wzEnterStep(WZ_THEME);
      break;
    case WZ_THEME: cfg.theme = wzSel; wzEnterStep(WZ_MODULES); break;
    case WZ_MODULES: wzToggleModule(wzSel); break;
    case WZ_NET:
      cfg.web = wzSel;
      if (cfg.control == CTRL_WEB && cfg.web == WEB_OFF) cfg.web = WEB_AP;
      wzEnterStep(WZ_DONE);
      break;
    case WZ_DONE: inWizard = false; break;
  }
}

void wzMove(int d) {
  int n = wzOptions(wzStep);
  wzSel = (wzSel + d + n) % n;
  if (wzStep == WZ_THEME) {
    applyTheme(wzSel);
    buildPalettes();
    wzDraw(true);
  } else wzDraw(false);
}

int wzHit(int x, int y) {
  int top = (big ? 30 : 18) + (big ? 30 : 18);
  int rh = big ? 18 : 12;
  if (y < top) return -1;
  int i = (y - top) / rh;
  return i < wzOptions(wzStep) ? i : -1;
}

void touchCalibrate();

void runWizard() {
  inWizard = true;
#if HAS_TOUCH
  if (!cfg.touchOk) touchCalibrate();
#endif
  wzEnterStep(WZ_HELLO);
  uint32_t gpsDrawAt = 0;
  while (inWizard) {
    pollInput();
    if (wzStep == WZ_MODULES) {
      serviceGps();
      if (millis() - gpsDrawAt > 500) { gpsDrawAt = millis(); wzDraw(false); }
    }
    int x, y;
    for (uint8_t e = popEv(x, y); e != EV_NONE && inWizard; e = popEv(x, y)) {
      switch (e) {
        case EV_NEXT: case EV_DOWN: wzMove(1); break;
        case EV_PREV: case EV_UP: wzMove(-1); break;
        case EV_OK: wzChoose(); break;
        case EV_BACK: case EV_PAUSE:
          if (wzStep > 0) {
            int s = wzStep - 1;
            if (s == WZ_NET && !HAS_WIFI) s--;
            wzEnterStep(s);
          }
          break;
        case EV_TAP: {
          if (wzStep == WZ_HELLO || wzStep == WZ_DONE) { wzChoose(); break; }
          int i = wzHit(x, y);
          if (i < 0) break;
          wzSel = i;
          if (wzStep == WZ_THEME) { applyTheme(wzSel); buildPalettes(); }
          wzChoose();
          break;
        }
      }
    }
    serviceNet();
    delay(5);
  }
  applyTheme(cfg.theme);
  buildPalettes();
  cfg.wizardDone = 1;
  settingsSave();
}
