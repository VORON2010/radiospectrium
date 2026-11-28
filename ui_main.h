// Переходы между страницами, события и что когда перерисовывать.
#pragma once

uint32_t nextDraw = 0, nextSide = 0, nextHdr = 0;

void touchCalibrate() {
#if HAS_TOUCH
  if (!dispOn) return;
  tft.fillScreen(C_BG);
  txtC("Touch the corners as they light up", SW / 2, SHH / 2 - 10, C_TEXT);
  tft.calibrateTouch(cfg.touchCal, C_WHITE, C_BG, 15);
  tft.setTouch(cfg.touchCal);
  cfg.touchOk = 1 + cfg.flip;          // калибровка привязана к повороту
  settingsSave();
#endif
}

void onLeavePage(int old, int p) {
  if (old == P_PKT && p != P_PKT) pktStop();
  if (old == P_SUB && p != P_SUB) subSetListen(true, SUB_BANDS[cfg.subBand].listen);   // в фоне ловим посылки
  if (old == P_WIFI) { wifiDetail = false; }
}

void onEnterPage(int p) {
  if (p == P_PKT) pktStart();
  if (p == P_SUB) subSetListen(false, subFreq);
}

void enterPage(int p) {
  if (!pageOn(p)) p = P_HOME;
  int old = page;
  if (old != p) onLeavePage(old, p);
  if (dispOn && big) layoutTabs();
  int ox = old >= 0 && old < P_COUNT ? tabX[old] : 0, ow = old >= 0 && old < P_COUNT ? tabW[old] : 0;
  page = p;
  if (old != p) onEnterPage(p);
  if (p == P_HOME) layoutMenu();
  if (p == P_SET) drawSetChrome();
  nextDraw = nextSide = 0;
  if (!dispOn) return;

  if (p == P_PET) { petFaceKey = petSmallKey = 0xFFFFFFFF; petShown[0] = 0; }
  if (!big) {
    tft.fillScreen(C_BG);
    sHeader();
    sStatus();
    if (p == P_GAME) gameEnter();
    return;
  }
  tft.fillRect(0, HDR_H, SW, SHH - HDR_H, C_BG);
  drawHeader();
  if (old != p && ox >= 0 && tabX[p] >= 0) slideUnderline(ox, ow, tabX[p], tabW[p], pageColor(p));
  else drawUnderline(tabX[p], tabW[p], pageColor(p));
  drawHeaderStatus();
  switch (page) {
    case P_HOME: drawHomeChrome(); break;
    case P_SPEC:
      drawSpectrumChrome();
      if (!nrfOk) {
        tft.fillRect(GX, SY, GW, SH, C_BG);
        tft.fillRect(GX, WY, GW, WH, C_BG);
        drawNoNrf(GX + 16, SY + 18, GW - 32);
      } else { drawSpectrum(); drawWaterfall(); }
      break;
    case P_WIFI: drawFooter(hintFor("click:next|2x:sort rssi/ch|scan:passive", "up/dn:select|OK:details|back:menu")); break;
    case P_PKT: drawPktChrome(); break;
    case P_BLE: drawBleChrome(); break;
    case P_SUB: drawSubChrome(); break;
    case P_GPS: drawGpsChrome(); break;
    case P_STATS: drawStatsChrome(); break;
    case P_LOG: drawLogChrome(); break;
    case P_PET: drawPetChrome(); break;
    case P_HUNT: drawHuntChrome(); break;
    case P_GAME: gameEnter(); break;
    case P_SET: drawFooter(hintFor("click:next row|2x:change", "up/dn:row|OK:change|back:menu")); break;
  }
}

void redrawAll() {
  if (!dispOn) return;
  buildPalettes();
  tft.fillScreen(C_BG);
  enterPage(page);
}

void reinitModules() {
  bool oldCc = ccOk;
  nrfOk = cfg.useNrf ? nrfInit() : false;
#if HAS_CC1101
  if (cfg.useCc && !ccOk) ccOk = ccInit();
  else if (!cfg.useCc && oldCc) { detachInterrupt(digitalPinToInterrupt(PIN_CC_GDO0)); ccOk = false; }
  if (ccOk) subSetBand(cfg.subBand);
#endif
  gpsInit();
  enterPage(pageOn(page) ? page : P_HOME);
}

void cycleControl() {
  for (int i = 0; i < CTRL_COUNT; i++) {
    cfg.control = (cfg.control + 1) % CTRL_COUNT;
    if (cfg.control == CTRL_WEB && !HAS_WIFI) continue;
    if (cfg.control == CTRL_JOY && PIN_JOY_X < 0) continue;
    break;
  }
  if (cfg.control == CTRL_WEB && cfg.web == WEB_OFF) { cfg.web = WEB_AP; setDirty = true; }
  inputInit();
}

void setChange(int row) {
  switch (row) {
    case S_BACK: enterPage(P_HOME); return;
    case S_THEME: cfg.theme = (cfg.theme + 1) % THEME_COUNT; applyTheme(cfg.theme); settingsSave(); redrawAll(); return;
    case S_CONTROL: cycleControl(); break;
    case S_PET: cfg.pet = !cfg.pet; settingsSave(); if (!cfg.pet) petSave(); reinitModules(); return;
    case S_NRF: cfg.useNrf = !cfg.useNrf; settingsSave(); reinitModules(); return;
    case S_CC: cfg.useCc = !cfg.useCc; settingsSave(); reinitModules(); return;
    case S_GPS: cfg.useGps = !cfg.useGps; settingsSave(); reinitModules(); return;
    case S_BAND: subSetBand((cfg.subBand + 1) % SUB_COUNT); break;
    case S_WEB: cfg.web = (cfg.web + 1) % WEB_COUNT; setDirty = true; break;
    case S_UPLOAD: cfg.upload = !cfg.upload; break;
    case S_LOG: cfg.logging = !cfg.logging; break;
    case S_SPEC: cfg.logSpectrum = !cfg.logSpectrum; break;
    case S_FLIP:
      cfg.flip = !cfg.flip;
      settingsSave();
      if (dispOn) tft.setRotation(cfg.flip ? 1 : 3);
      redrawAll();
      return;
    case S_TOUCH: touchCalibrate(); redrawAll(); return;
    case S_WIZARD: {
      Settings before = cfg;
      runWizard();
      if (before.web != cfg.web || before.control != cfg.control) { flash("REBOOT"); delay(400); reboot(); }
      reinitModules();
      redrawAll();
      return;
    }
    case S_CLEAR: logClear(); flash("CLEARED"); break;
    case S_REBOOT: reboot(); return;
  }
  settingsSave();
  nextDraw = 0;
}

// касание по экрану: шапка — вкладки, подвал — действие, дальше по странице
void handleTap(int x, int y) {
#if HAS_TOUCH
  if (cfg.touchOk && cfg.touchOk != 1 + cfg.flip) { x = SW - 1 - x; y = SHH - 1 - y; }
#endif
  if (!big) {
    if (y < sHDR) { enterPage(P_HOME); return; }
    if (page == P_HOME) {
      int i = (y - sHDR - 1) / 13;
      if (i >= 0 && i < menuN) { if (i == menuSel) enterPage(menuPages[i]); else { menuSel = i; nextDraw = 0; } }
      return;
    }
    if (page == P_SET) {
      int i = setTop + (y - sHDR - 2) / 10;
      if (i >= 0 && i < setRowsN) { if (i == setSel) setChange(setRows[i]); else setSel = i; nextDraw = 0; }
      return;
    }
    pushEv(EV_OK);
    return;
  }
  if (y < HDR_H) {
    for (int i = 0; i < P_COUNT; i++)
      if (tabX[i] >= 0 && x >= tabX[i] && x < tabX[i] + tabW[i]) { enterPage(i); return; }
    return;
  }
  if (y >= FTR_Y) { pushEv(EV_OK); return; }
  switch (page) {
    case P_HOME: {
      int i = menuHit(x, y);
      if (i < 0) return;
      if (i == menuSel) enterPage(menuPages[i]);
      else { int o = menuSel; menuSel = i; drawTile(o); drawTile(i); nextDraw = 0; }
      return;
    }
    case P_SET: {
      int i = setTop + (y - 21) / 13;
      if (i >= 0 && i < setRowsN) { if (i == setSel) setChange(setRows[i]); else setSel = i; nextDraw = 0; }
      return;
    }
    case P_WIFI:
      if (y > CY + CHH + 12) {
        int i = wifiTop + (y - (CY + CHH + 14)) / 10;
        if (i < netCount) { if (i == wifiCursor) wifiDetail = !wifiDetail; else wifiCursor = i; nextDraw = 0; }
      } else if (wifiDetail) { wifiDetail = false; nextDraw = 0; }
      return;
    case P_BLE:
      if (y > PROX_Y + PROX_H + 14) { bleCursor = bleTop + (y - (PROX_Y + PROX_H + 15)) / 10; nextDraw = 0; }
      return;
  }
  pushEv(EV_OK);
}

void menuMove(int d) {
  int o = menuSel;
  menuSel = (menuSel + d + menuN * 4) % menuN;
  if (big && dispOn) { drawTile(o); drawTile(menuSel); }
  nextDraw = 0;
}

void pageAction() {
  switch (page) {
    case P_HOME: enterPage(menuPages[menuSel]); break;
    case P_SPEC: {
      wfSpeed = wfSpeed >= 8 ? 1 : wfSpeed * 2;
      wfAcc = 0;
      char m[12];
      snprintf(m, sizeof(m), "WF x%d", wfSpeed);
      flash(m);
      break;
    }
    case P_WIFI:
      if (wifiCursor >= 0) { wifiDetail = !wifiDetail; if (!wifiDetail && dispOn && big) tft.fillRect(0, CY, 320, CHH, C_BG); }
      else { wifiByChannel = !wifiByChannel; flash(wifiByChannel ? "SORT CH" : "SORT RSSI"); }
      break;
    case P_PKT:
      if (webChannel()) { flash("WEB ON CH", C_AMBER); break; }
      pktLock = !pktLock;
      flash(pktLock ? "LOCKED" : "HOPPING");
      break;
    case P_BLE: bleByAge = !bleByAge; flash(bleByAge ? "SORT NEW" : "SORT RSSI"); break;
    case P_SUB:
#if HAS_CC1101
      if (!ccOk) break;
      if (subListen) { subSetListen(false, subFreq); flash("SWEEP"); }
      else { subSetListen(true, subPointMhz(subPeakIndex())); flash("LISTEN"); }
#endif
      break;
    case P_STATS: resetStats(); flash("RESET"); break;
    case P_PET: petPickLine(); petShown[0] = 0; break;
    case P_HUNT: { huntAuto(); huntSet(huntCh); char m[16]; snprintf(m, sizeof(m), "TARGET %d", 2400 + huntCh); flash(m); break; }
    case P_LOG:
      if (!cfg.upload) flash("UPLOAD OFF", C_AMBER);
      else { upAt = 0; upBackoff = 0; flash("SENDING"); }
      break;
    case P_SET: setChange(setRows[setSel]); break;
  }
  nextDraw = 0;
}

// вверх/вниз: на страницах со списком листают, иначе — соседняя страница
bool pageScroll(int d) {
  switch (page) {
    case P_HOME: menuMove(big ? d * menuCols : d); return true;
    case P_WIFI: wifiCursor = constrain(wifiCursor + d, -1, netCount - 1); if (wifiCursor < 0) wifiDetail = false; nextDraw = 0; return true;
    case P_BLE: bleCursor = max(-1, bleCursor + d); nextDraw = 0; return true;
    case P_LOG: logTop = max(0, logTop + d); nextDraw = 0; return true;
    case P_HUNT: huntSet(huntCh - d); nextDraw = 0; return true;
    case P_SET: setSel = (setSel + d + setRowsN) % setRowsN; nextDraw = 0; return true;
    case P_PKT:
      if (pktLock && !webChannel()) { pktSetChannel((pktChan - 1 + d + 13) % 13 + 1); nextDraw = 0; return true; }
      return false;
    case P_SUB:
#if HAS_CC1101
      if (ccOk) { subSetBand((cfg.subBand + (d > 0 ? 1 : SUB_COUNT - 1)) % SUB_COUNT); settingsSave(); nextDraw = 0; return true; }
#endif
      return false;
  }
  return false;
}

void handleEvents() {
  int x, y;
  for (uint8_t e = popEv(x, y); e != EV_NONE; e = popEv(x, y)) {
    if (e >= EV_PAGE) { enterPage(e - EV_PAGE); continue; }
    if (page == P_GAME && gameEvent(e, x, y)) continue;
    switch (e) {
      case EV_NEXT:
        if (page == P_HOME) menuMove(1);
        else if (page == P_SET) pageScroll(1);
        else enterPage(pageStep(page, 1));
        break;
      case EV_PREV:
        if (page == P_HOME) menuMove(-1);
        else if (page == P_SET) pageScroll(-1);
        else enterPage(pageStep(page, -1));
        break;
      case EV_UP: if (!pageScroll(-1)) enterPage(pageStep(page, -1)); break;
      case EV_DOWN: if (!pageScroll(1)) enterPage(pageStep(page, 1)); break;
      case EV_OK: pageAction(); break;
      case EV_BACK:
        if (page == P_WIFI && wifiDetail) { wifiDetail = false; if (dispOn && big) tft.fillRect(0, CY, 320, CHH, C_BG); nextDraw = 0; }
        else if (page != P_HOME) enterPage(P_HOME);
        break;
      case EV_PAUSE: paused = !paused; break;
      case EV_RESET:
        paused = false;                  // держали 3 с: первое срабатывание поставило паузу
        resetStats();
        pktReset();
        flash("RESET");
        break;
      case EV_TAP: handleTap(x, y); break;
    }
    if (dispOn) { if (big) drawHeaderStatus(); else sStatus(); }
  }
}

void serviceSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'n': pushEv(EV_NEXT); break;
      case 'p': pushEv(EV_PREV); break;
      case 'o': pushEv(EV_OK); break;
      case 'b': pushEv(EV_BACK); break;
      case 'u': pushEv(EV_UP); break;
      case 'd': pushEv(EV_DOWN); break;
      case 's': streamCsv = !streamCsv; break;
      case 'r': resetStats(); flash("RESET"); break;
      case ' ': paused = !paused; break;
      case '?':
        Serial.println(F("n/p next/prev page, o ok, b back, u/d up/down, s CSV stream (ms,h0..h125, 0..8), r reset, space pause"));
        Serial.printf("%s %s on %s, display %dx%d, nRF %d, CC1101 %d, GPS %d, heap %u\n", FW_NAME, FW_VERSION, BOARD_NAME,
                      SW, SHH, nrfOk, ccOk, gpsSeen, (unsigned)heapFree());
        Serial.printf("wifi: %d nets now, %lu ever, %lu scans, scanning %d | ble: %d near, %lu ever\n", netCount, (unsigned long)netsEver,
                      (unsigned long)wifiScans, wifiScanning, bleActiveCount(), (unsigned long)bleEverSeen);
        break;
    }
  }
}

// что перерисовывать в этом проходе
void drawTick(bool fresh, uint32_t now) {
  if (!dispOn) return;
  if (page == P_GAME) {
    gameTick(now);
    if (big && now >= nextHdr) { drawHeaderStatus(); nextHdr = now + 500; }
    return;
  }
  if (!big) {
    uint32_t gap = page == P_SPEC ? 120 : page == P_SUB ? 200 : 400;
    if (now >= nextDraw) { drawSmall(); nextDraw = now + gap; }
    return;
  }
  switch (page) {
    case P_HOME:
      if (now >= nextDraw) { drawHome(); nextDraw = now + 400; }
      else if (menuList) drawHomePet(false);      // моргать надо чаще, чем обновлять цифры
      break;
    case P_SPEC:
      if (fresh) { drawSpectrum(); drawWaterfall(); }
      if (now >= nextSide) { if (nrfOk) drawSpectrumSide(); nextSide = now + 250; }
      break;
    case P_WIFI: if (now >= nextDraw) { drawWifiPage(); nextDraw = now + 400; } break;
    case P_PKT: if (now >= nextDraw) { drawPktPage(); nextDraw = now + 500; } break;
    case P_BLE: if (now >= nextDraw) { drawBlePage(); nextDraw = now + 500; } break;
    case P_SUB: if (now >= nextDraw) { drawSubPage(); nextDraw = now + 150; } break;
    case P_GPS: if (now >= nextDraw) { drawGpsPage(); nextDraw = now + 500; } break;
    case P_STATS: if (now >= nextDraw) { drawStatsPage(); nextDraw = now + 1000; } break;
    case P_LOG: if (now >= nextDraw) { drawLogPage(); nextDraw = now + 700; } break;
    case P_PET: if (now >= nextDraw) { drawPetPage(); nextDraw = now + 60; } break;
    case P_HUNT: if (now >= nextDraw) { drawHuntPage(); nextDraw = now + 150; } break;
    case P_SET: if (now >= nextDraw) { drawSetPage(); nextDraw = now + 500; } break;
  }
  drawAlertFooter();
  if (now >= nextHdr) { drawHeaderStatus(); nextHdr = now + 500; }
}
