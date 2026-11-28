// Мини-игры: змейка и понг. Пока открыта игра, nRF не сканирует, Wi-Fi и BLE слушают дальше.
#pragma once

enum { G_SNAKE, G_PONG, G_COUNT };
const char *const G_NAMES[G_COUNT] = { "Snake", "Pong" };
enum { GS_MENU, GS_PLAY, GS_OVER };

int gGame = 0, gState = GS_MENU;
bool gPause = false, gDirty = true, gLoaded = false;
int gfx = 0, gfy = 0, gfw = 320, gfh = 210, gStrip = 12;   // поле и полоска счёта над ним
uint32_t gSeed = 12345;

struct GameSave { uint32_t magic; uint16_t bestSnake, pongWins, pongPlayed; };
GameSave gsave = { 0x6A3E0001u, 0, 0, 0 };

int grand(int n) { gSeed = gSeed * 1103515245u + 12345u; return (int)((gSeed >> 16) % (uint32_t)n); }

void gameSave() {
  if (!fsOk) return;
  File f = LittleFS.open("/games.bin", "w");
  if (f) { f.write((const uint8_t *)&gsave, sizeof(gsave)); f.close(); }
}

void gameLoad() {
  if (gLoaded || !fsOk) return;
  gLoaded = true;
  File f = LittleFS.open("/games.bin", "r");
  if (!f) return;
  GameSave s;
  if (f.read((uint8_t *)&s, sizeof(s)) == sizeof(s) && s.magic == gsave.magic) gsave = s;
  f.close();
}

void gameLayout() {
  if (big) { gfx = 0; gfy = HDR_H + 1; gfw = 320; gfh = FTR_Y - gfy; gStrip = 12; }
  else { gfx = 0; gfy = 12; gfw = SW; gfh = SHH - gfy; gStrip = 9; }
}

void gameText(const char *s, int x, int y, uint16_t c, int font = 1) { txt(s, x, y, c, C_BG, 0, font); }

// ================================================================= змейка

const int SN_CAP = 700;
uint8_t snX[SN_CAP], snY[SN_CAP];
int snHead = 0, snLen = 3, snDir = 0, snNext = 0, snCell = 10, snCols = 32, snRows = 19, snFoodX = 0, snFoodY = 0, snScore = 0;
uint32_t snStepAt = 0;
const int DX[4] = { 1, 0, -1, 0 }, DY[4] = { 0, 1, 0, -1 };   // вправо, вниз, влево, вверх

int snBodyX(int i) { return snX[(snHead - i + SN_CAP) % SN_CAP]; }
int snBodyY(int i) { return snY[(snHead - i + SN_CAP) % SN_CAP]; }

bool snOnBody(int x, int y, int skipTail) {
  for (int i = 0; i < snLen - skipTail; i++) if (snBodyX(i) == x && snBodyY(i) == y) return true;
  return false;
}

void snCellRect(int cx, int cy, uint16_t c) {
  int x = gfx + cx * snCell, y = gfy + gStrip + cy * snCell;
  tft.fillRect(x + 1, y + 1, snCell - 1, snCell - 1, c);
}

void snDrawFood() {
  int x = gfx + snFoodX * snCell, y = gfy + gStrip + snFoodY * snCell;
  tft.fillRect(x + 1, y + 1, snCell - 1, snCell - 1, C_BG);
  // еда — маленькая «антенна» с точкой сигнала
  int m = snCell / 2, t = big ? 2 : 1;
  tft.fillRect(x + m - t / 2, y + 2, t, snCell - 3, C_AMBER);
  tft.fillRect(x + m - 2, y + snCell - 2, 5, 1, C_AMBER);
  tft.fillRect(x + m - 2, y + 1, 4, big ? 3 : 2, C_WHITE);
}

void snPlaceFood() {
  for (int tries = 0; tries < 400; tries++) {
    int x = grand(snCols), y = grand(snRows);
    if (!snOnBody(x, y, 0)) { snFoodX = x; snFoodY = y; snDrawFood(); return; }
  }
}

uint16_t snBodyCol(int i) { return mix(C_ACCENT, C_BG, i & 1 ? 150 : 175); }

void snScoreLine() {
  char b[40];
  snprintf(b, sizeof(b), "SNAKE  %d", snScore);
  tft.fillRect(gfx, gfy, gfw, gStrip - 1, C_PANEL);
  txt(b, gfx + 4, gfy + (gStrip - 8) / 2, C_WHITE, C_PANEL);
  snprintf(b, sizeof(b), "best %d", gsave.bestSnake);
  txtR(b, gfx + gfw - 4, gfy + (gStrip - 8) / 2, C_DIM, C_PANEL);
}

void snStart() {
  snCell = big ? 10 : 5;
  snCols = gfw / snCell;
  snRows = (gfh - gStrip) / snCell;
  snLen = 3; snHead = 2; snDir = snNext = 0; snScore = 0;
  for (int i = 0; i < 3; i++) { snX[i] = 4 + i; snY[i] = snRows / 2; }
  tft.fillRect(gfx, gfy, gfw, gfh, C_BG);
  // сетка точками: видно клетки, но не рябит
  for (int y = 0; y <= snRows; y += 2)
    for (int x = 0; x <= snCols; x += 2) tft.drawPixel(gfx + x * snCell, gfy + gStrip + y * snCell, C_GRID);
  tft.drawRect(gfx, gfy + gStrip, snCols * snCell + 1, snRows * snCell + 1, C_GRID);
  for (int i = 0; i < snLen; i++) snCellRect(snBodyX(i), snBodyY(i), i ? snBodyCol(i) : C_ACCENT);
  snScoreLine();
  snPlaceFood();
  snStepAt = millis() + 300;
}

void snOver() {
  gState = GS_OVER;
  gDirty = true;
  if (snScore > gsave.bestSnake) gsave.bestSnake = snScore;
  gameSave();
  if (cfg.pet && snScore) petGain(snScore / 2 + 1);
}

void snStep() {
  int nd = snNext;
  if ((nd + 2) % 4 != snDir) snDir = nd;     // развернуться в себя нельзя
  int nx = snBodyX(0) + DX[snDir], ny = snBodyY(0) + DY[snDir];
  bool eat = nx == snFoodX && ny == snFoodY;
  if (nx < 0 || ny < 0 || nx >= snCols || ny >= snRows || snOnBody(nx, ny, eat ? 0 : 1)) { snOver(); return; }
  if (!eat) snCellRect(snBodyX(snLen - 1), snBodyY(snLen - 1), C_BG);
  snCellRect(snBodyX(0), snBodyY(0), snBodyCol(snLen));
  snHead = (snHead + 1) % SN_CAP;
  snX[snHead] = nx;
  snY[snHead] = ny;
  if (eat && snLen < SN_CAP - 1) { snLen++; snScore++; snScoreLine(); }
  // голова с глазом по направлению движения
  snCellRect(nx, ny, C_ACCENT);
  int hx = gfx + nx * snCell, hy = gfy + gStrip + ny * snCell;
  int ex = hx + snCell / 2 + DX[snDir] * snCell / 4, ey = hy + snCell / 2 + DY[snDir] * snCell / 4;
  tft.fillRect(ex - (big ? 1 : 0), ey - (big ? 1 : 0), big ? 2 : 1, big ? 2 : 1, C_BG);
  if (eat) snPlaceFood();
}

void snTurn(int d) { snNext = d; }

// ================================================================= понг

float pbX, pbY, pvX, pvY, pY, aiY, pTarget;
int pDir = 1, pScoreMe = 0, pScoreAi = 0, pServe = 1;
int pPadH = 40, pPadW = 4, pBall = 4;
int pOldBx = -1, pOldBy = -1, pOldMe = -1, pOldAi = -1;
uint32_t pAt = 0, pServeAt = 0;
const int P_WIN = 5;

int pFx() { return gfx; }
int pFy() { return gfy + gStrip; }
int pFh() { return gfh - gStrip; }

void pScoreLine() {
  char b[32];
  tft.fillRect(gfx, gfy, gfw, gStrip - 1, C_PANEL);
  snprintf(b, sizeof(b), "YOU %d", pScoreMe);
  txt(b, gfx + 4, gfy + (gStrip - 8) / 2, C_ACCENT, C_PANEL);
  snprintf(b, sizeof(b), "%d BOX", pScoreAi);
  txtR(b, gfx + gfw - 4, gfy + (gStrip - 8) / 2, C_AMBER, C_PANEL);
  snprintf(b, sizeof(b), "to %d", P_WIN);
  txtC(b, gfx + gfw / 2, gfy + (gStrip - 8) / 2, C_DIM, C_PANEL);
}

void pServeBall() {
  pbX = pFx() + gfw / 2;
  pbY = pFy() + pFh() / 2;
  float sp = gfw / 1.9f;
  pvX = sp * pServe;
  pvY = sp * 0.35f * (grand(2) ? 1 : -1);
  pServeAt = millis() + 700;
}

void pNet() {
  int x = gfx + gfw / 2;
  for (int y = pFy(); y < pFy() + pFh(); y += 8) tft.fillRect(x, y, 1, 4, C_GRID);
}

void pStart() {
  pPadH = pFh() / 5;
  pPadW = big ? 4 : 2;
  pBall = big ? 4 : 3;
  pScoreMe = pScoreAi = 0;
  pServe = 1;
  pY = aiY = pTarget = pFy() + (pFh() - pPadH) / 2.0f;
  pDir = 1;
  tft.fillRect(gfx, gfy, gfw, gfh, C_BG);
  tft.drawFastHLine(gfx, pFy() - 1, gfw, C_GRID);
  pNet();
  pScoreLine();
  pOldBx = pOldBy = pOldMe = pOldAi = -1;
  pServeBall();
  pAt = millis();
}

void pDrawPaddle(int x, int &oldY, float y, uint16_t c) {
  int ny = (int)y;
  if (ny == oldY) return;
  if (oldY >= 0) tft.fillRect(x, oldY, pPadW, pPadH, C_BG);
  tft.fillRect(x, ny, pPadW, pPadH, c);
  oldY = ny;
}

void pOver() {
  gState = GS_OVER;
  gDirty = true;
  gsave.pongPlayed++;
  if (pScoreMe > pScoreAi) { gsave.pongWins++; if (cfg.pet) petGain(10); }
  gameSave();
}

void pFrame() {
  uint32_t now = millis();
  float dt = min(0.05f, (now - pAt) / 1000.0f);
  pAt = now;
  float top = pFy(), bottom = pFy() + pFh() - pPadH;
  // игрок: кнопка на плате — едет сам, клик разворачивает; иначе догоняет цель
  float sp = pFh() * 1.2f;
  if (cfg.control == CTRL_BOARD) {
    pY += pDir * sp * dt;
    if (pY <= top) { pY = top; pDir = 1; }
    if (pY >= bottom) { pY = bottom; pDir = -1; }
  } else {
    float d = pTarget - pY;
    pY += constrain(d, -sp * dt, sp * dt);
  }
  pY = constrain(pY, top, bottom);
  // соперник следит за мячом, но медленнее мяча — его можно обыграть
  float want = pbY - pPadH / 2.0f;
  float ai = pFh() * (0.75f + 0.05f * pScoreMe);
  aiY += constrain(want - aiY, -ai * dt, ai * dt);
  aiY = constrain(aiY, top, bottom);

  if (now >= pServeAt) {
    pbX += pvX * dt;
    pbY += pvY * dt;
    if (pbY <= top) { pbY = top; pvY = fabsf(pvY); }
    if (pbY >= pFy() + pFh() - pBall) { pbY = pFy() + pFh() - pBall; pvY = -fabsf(pvY); }
    int lx = gfx + 4 + pPadW, rx = gfx + gfw - 4 - pPadW;
    // отскок от ракетки: чем дальше от центра, тем круче угол
    if (pvX < 0 && pbX <= lx && pbX >= lx - 6 && pbY + pBall >= pY && pbY <= pY + pPadH) {
      float k = ((pbY + pBall / 2.0f) - (pY + pPadH / 2.0f)) / (pPadH / 2.0f);
      pvX = fabsf(pvX) * 1.06f;
      pvY = pvX * 0.9f * k;
      pbX = lx;
    }
    if (pvX > 0 && pbX + pBall >= rx && pbX + pBall <= rx + 6 && pbY + pBall >= aiY && pbY <= aiY + pPadH) {
      float k = ((pbY + pBall / 2.0f) - (aiY + pPadH / 2.0f)) / (pPadH / 2.0f);
      pvX = -fabsf(pvX) * 1.04f;
      pvY = -pvX * 0.9f * k;
      pbX = rx - pBall;
    }
    if (pbX < gfx - pBall || pbX > gfx + gfw) {
      if (pbX < gfx) { pScoreAi++; pServe = 1; } else { pScoreMe++; pServe = -1; }
      if (pOldBx >= 0) tft.fillRect(pOldBx, pOldBy, pBall, pBall, C_BG);
      pOldBx = -1;
      pScoreLine();
      if (pScoreMe >= P_WIN || pScoreAi >= P_WIN) { pOver(); return; }
      pServeBall();
    }
  }
  int bx = (int)pbX, by = (int)pbY;
  if (bx != pOldBx || by != pOldBy) {
    if (pOldBx >= 0) tft.fillRect(pOldBx, pOldBy, pBall, pBall, C_BG);
    tft.fillRect(bx, by, pBall, pBall, C_WHITE);
    pOldBx = bx; pOldBy = by;
    if (abs(bx - (gfx + gfw / 2)) < pBall + 2) pNet();
  }
  pDrawPaddle(gfx + 4, pOldMe, pY, C_ACCENT);
  pDrawPaddle(gfx + gfw - 4 - pPadW, pOldAi, aiY, C_AMBER);
}

// ================================================================= меню игр и итог

void gameMenuDraw() {
  tft.fillRect(gfx, gfy, gfw, gfh, C_BG);
  char b[48];
  int y = gfy + (big ? 10 : 4);
  for (int i = 0; i < G_COUNT; i++) {
    bool sel = i == gGame;
    int h = big ? 70 : 40, x = gfx + (big ? 16 : 4), w = gfw - (big ? 32 : 8);
    uint16_t bg = sel ? C_PANEL2 : C_PANEL;
    tft.fillRect(x, y, w, h, bg);
    if (sel) tft.fillRect(x, y, 3, h, C_AMBER);
    // маленькая картинка игры
    int px = x + (big ? 14 : 6), py = y + (big ? 14 : 8), c = big ? 6 : 3;
    if (i == G_SNAKE) {
      for (int k = 0; k < 5; k++) tft.fillRect(px + k * c, py + 2 * c, c - 1, c - 1, k == 4 ? C_ACCENT : mix(C_ACCENT, bg, 150));
      tft.fillRect(px + 4 * c, py + c, c - 1, c - 1, mix(C_ACCENT, bg, 150));
      tft.fillRect(px + 6 * c, py, c - 1, c - 1, C_AMBER);
    } else {
      tft.fillRect(px, py, 2, c * 4, C_ACCENT);
      tft.fillRect(px + c * 6, py + c, 2, c * 4, C_AMBER);
      tft.fillRect(px + c * 3, py + c * 2, c - 2, c - 2, C_WHITE);
    }
    int tx = px + c * 8 + (big ? 6 : 2);
    txt(G_NAMES[i], tx, y + (big ? 12 : 5), sel ? C_WHITE : C_TEXT, bg, 0, big ? 4 : 2);
    if (i == G_SNAKE) snprintf(b, sizeof(b), "best %d", gsave.bestSnake);
    else snprintf(b, sizeof(b), "won %d of %d", gsave.pongWins, gsave.pongPlayed);
    txt(b, tx, y + (big ? 44 : 24), C_DIM, bg);
    y += h + (big ? 10 : 4);
  }
  if (big) {
    const char *how = cfg.control == CTRL_BOARD ? "Snake: click turns right, double click left. Pong: click flips paddle."
                                                 : "Arrows steer. Back returns here, hold OK pauses.";
    int w = gfw - 32;
    wrapText(how, gfx + 16, y + 2, w, C_DIM, 3);
  }
}

void gameOverDraw() {
  char b[48];
  int w = big ? 220 : 140, h = big ? 84 : 50;
  int x = gfx + (gfw - w) / 2, y = gfy + (gfh - h) / 2;
  tft.fillRect(x, y, w, h, C_PANEL);
  tft.drawRect(x, y, w, h, C_GRID);
  tft.fillRect(x, y, w, 2, gGame == G_PONG && pScoreMe > pScoreAi ? C_ACCENT : C_AMBER);
  if (gGame == G_SNAKE) snprintf(b, sizeof(b), "GAME OVER");
  else snprintf(b, sizeof(b), pScoreMe > pScoreAi ? "YOU WIN" : "BOX WINS");
  txtC(b, x + w / 2, y + (big ? 10 : 5), C_WHITE, C_PANEL, 0, big ? 4 : 2);
  if (gGame == G_SNAKE) snprintf(b, sizeof(b), "score %d   best %d", snScore, gsave.bestSnake);
  else snprintf(b, sizeof(b), "%d : %d", pScoreMe, pScoreAi);
  txtC(b, x + w / 2, y + (big ? 42 : 24), C_TEXT, C_PANEL);
  txtC("OK: again   back: games", x + w / 2, y + (big ? 62 : 36), C_DIM, C_PANEL);
}

void gameStart() {
  gState = GS_PLAY;
  gPause = false;
  gSeed ^= micros();
  if (gGame == G_SNAKE) snStart(); else pStart();
}

void gameEnter() {
  gameLoad();
  gameLayout();
  if (gState == GS_PLAY) gState = GS_MENU;   // вернулись на страницу — начинаем с меню
  gDirty = true;
}

// true — событие съела игра
bool gameEvent(uint8_t e, int x, int y) {
  if (e >= EV_PAGE) return false;
  if (gState == GS_MENU) {
    switch (e) {
      case EV_NEXT: case EV_PREV: case EV_UP: case EV_DOWN: gGame = (gGame + 1) % G_COUNT; gDirty = true; return true;
      case EV_OK: gameStart(); return true;
      case EV_PAUSE: enterPage(P_HOME); return true;
      case EV_TAP: {
        int h = big ? 70 : 40, top = gfy + (big ? 10 : 4);
        int i = (y - top) / (h + (big ? 10 : 4));
        if (i >= 0 && i < G_COUNT) { if (i == gGame) gameStart(); else { gGame = i; gDirty = true; } }
        return true;
      }
    }
    return false;                        // Back — в общее меню
  }
  if (gState == GS_OVER) {
    if (e == EV_OK || e == EV_NEXT || e == EV_TAP) { gameStart(); return true; }
    if (e == EV_BACK || e == EV_PAUSE) { gState = GS_MENU; gDirty = true; return true; }
    return true;
  }
  // игра идёт
  if (e == EV_PAUSE) { gPause = !gPause; return true; }
  if (e == EV_BACK) { gState = GS_MENU; gDirty = true; return true; }
  if (e == EV_RESET) return true;
  if (gGame == G_SNAKE) {
    if (cfg.control == CTRL_BOARD) {
      if (e == EV_NEXT) snTurn((snDir + 1) % 4);          // клик — направо
      else if (e == EV_OK) snTurn((snDir + 3) % 4);       // двойной — налево
    } else {
      if (e == EV_NEXT) snTurn(0);
      else if (e == EV_DOWN) snTurn(1);
      else if (e == EV_PREV) snTurn(2);
      else if (e == EV_UP) snTurn(3);
    }
    if (e == EV_TAP) {
      // касание: поворот в сторону пальца относительно головы
      int hx = gfx + snBodyX(0) * snCell, hy = gfy + gStrip + snBodyY(0) * snCell;
      if (snDir == 0 || snDir == 2) snTurn(y < hy ? 3 : 1);
      else snTurn(x < hx ? 2 : 0);
    }
  } else {
    float step = pFh() / 6.0f;
    if (cfg.control == CTRL_BOARD) { if (e == EV_NEXT || e == EV_OK) pDir = -pDir; }
    else if (e == EV_UP || e == EV_PREV) pTarget = max((float)pFy(), pTarget - step);
    else if (e == EV_DOWN || e == EV_NEXT) pTarget = min((float)(pFy() + pFh() - pPadH), pTarget + step);
    if (e == EV_TAP) { pTarget = constrain((float)(y - pPadH / 2), (float)pFy(), (float)(pFy() + pFh() - pPadH)); }
  }
  return true;
}

// подсказка внизу под то, что сейчас на экране
void gameFooter() {
  bool b = cfg.control == CTRL_BOARD;
  const char *h;
  if (gState == GS_MENU) h = b ? "click:pick|2x:play|hold:exit" : "up/dn:pick|OK:play|back:menu";
  else if (gState == GS_OVER) h = b ? "2x:again|hold:games" : "OK:again|back:games";
  else if (gGame == G_SNAKE) h = b ? "click:right|2x:left|hold:pause" : "arrows:turn|OK hold:pause|back:games";
  else h = b ? "click:flip paddle|hold:pause" : "up/dn:paddle|OK hold:pause|back:games";
  drawFooter(h);
}

void gameTick(uint32_t now) {
  static int lastFooter = -1;
  int fk = gState * 4 + gGame;
  if (fk != lastFooter || gDirty) { lastFooter = fk; gameFooter(); }
  if (gDirty) {
    gDirty = false;
    if (gState == GS_MENU) gameMenuDraw();
    else if (gState == GS_OVER) gameOverDraw();
  }
  if (gState != GS_PLAY || gPause) return;
  if (gGame == G_SNAKE) {
    uint32_t iv = max(60, 150 - snScore * 4);
    if (now >= snStepAt) { snStepAt = now + iv; snStep(); }
  } else if (now - pAt >= 16) pFrame();
}
int gameBest() { return gsave.bestSnake; }
