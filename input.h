// Ввод. Все источники (кнопка на плате, 4 кнопки, джойстик, тач, сайт) кладут одни и те же события.
#pragma once

enum {
  EV_NONE, EV_NEXT, EV_PREV, EV_OK, EV_BACK, EV_UP, EV_DOWN, EV_PAUSE, EV_RESET, EV_TAP,
  EV_PAGE = 32               // EV_PAGE + номер страницы: прямой переход
};

const int EVQ = 16;
uint8_t evQ[EVQ];
int16_t evX[EVQ], evY[EVQ];
volatile uint8_t evHead = 0, evTail = 0;
uint32_t lastInputAt = 0;
bool inWizard = false;

void pushEv(uint8_t e, int x = 0, int y = 0) {
  uint8_t n = (evHead + 1) % EVQ;
  if (n == evTail) return;
  evQ[evHead] = e; evX[evHead] = x; evY[evHead] = y;
  evHead = n;
  lastInputAt = millis();
}

uint8_t popEv(int &x, int &y) {
  if (evHead == evTail) return EV_NONE;
  uint8_t e = evQ[evTail];
  x = evX[evTail]; y = evY[evTail];
  evTail = (evTail + 1) % EVQ;
  return e;
}

// ---------------------------------------------------------------- кнопка с кликами и удержанием

struct Btn {
  bool down = false, held = false, held3 = false;
  uint8_t clicks = 0;
  uint32_t changedAt = 0, downAt = 0, upAt = 0, repeatAt = 0;
};

// multi: ждать второй клик (только для одиночной кнопки на плате)
// возвращает 1 клик, 2 двойной, 3 удержание 0.7 с, 4 удержание 3 с, 5 повтор при удержании
int btnUpdate(Btn &b, bool pressed, bool multi) {
  uint32_t now = millis();
  int ev = 0;
  if (pressed != b.down && now - b.changedAt >= 25) {
    b.down = pressed;
    b.changedAt = now;
    if (pressed) {
      b.downAt = now;
      b.repeatAt = now + 450;
      b.held = b.held3 = false;
    } else if (!b.held) {
      if (!multi) return 1;
      b.clicks++;
      b.upAt = now;
      if (b.clicks >= 2) { b.clicks = 0; return 2; }
    }
  }
  if (b.down) {
    if (!b.held && now - b.downAt >= 700) { b.held = true; b.clicks = 0; ev = 3; }
    else if (!b.held3 && now - b.downAt >= 3000) { b.held3 = true; ev = 4; }
  } else if (multi && b.clicks == 1 && now - b.upAt >= 300) {
    b.clicks = 0;
    ev = 1;
  }
  return ev;
}

Btn bBoard, bUp, bDown, bOk, bBack, bJoy;

// ---------------------------------------------------------------- джойстик

int joyCx = ADC_MAX / 2, joyCy = ADC_MAX / 2;
int joyDir = 0;                 // 0 нет, 1 влево, 2 вправо, 3 вверх, 4 вниз
uint32_t joyAt = 0, joyRepeat = 0;

void joyInit() {
  if (PIN_JOY_X < 0) return;
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  long sx = 0, sy = 0;
  for (int i = 0; i < 8; i++) { sx += analogRead(PIN_JOY_X); sy += analogRead(PIN_JOY_Y); delay(2); }
  joyCx = sx / 8;
  joyCy = sy / 8;
}

void joyPoll() {
  if (PIN_JOY_X < 0) return;
  uint32_t now = millis();
  if (now - joyAt < 15) return;
  joyAt = now;
  int dx = analogRead(PIN_JOY_X) - joyCx, dy = analogRead(PIN_JOY_Y) - joyCy;
  int th = ADC_MAX * 30 / 100;
  int d = 0;
  if (abs(dx) > th && abs(dx) > abs(dy)) d = dx < 0 ? 1 : 2;
  else if (abs(dy) > th) d = dy < 0 ? 3 : 4;
  static const uint8_t evOf[5] = { EV_NONE, EV_PREV, EV_NEXT, EV_UP, EV_DOWN };
  if (d != joyDir) {
    joyDir = d;
    if (d) { pushEv(evOf[d]); joyRepeat = now + 450; }
  } else if (d >= 3 && now >= joyRepeat) {
    pushEv(evOf[d]);             // вверх-вниз листают с повтором
    joyRepeat = now + 120;
  }
  int r = btnUpdate(bJoy, digitalRead(PIN_JOY_SW) == LOW, false);
  if (r == 1) pushEv(EV_OK);
  else if (r == 3) pushEv(EV_BACK);
  else if (r == 4) pushEv(EV_PAUSE);
}

// ---------------------------------------------------------------- тач

#ifdef TOUCH_CS
  #define HAS_TOUCH 1
#else
  #define HAS_TOUCH 0
#endif

struct {
  bool down = false;
  int x0 = 0, y0 = 0, x = 0, y = 0;
  uint32_t at = 0, poll = 0;
  bool longSent = false;
} tch;

bool touchRead(int &x, int &y);   // в ui, там tft

void touchPoll() {
#if HAS_TOUCH
  if (!cfg.touchOk) return;
  uint32_t now = millis();
  if (now - tch.poll < 25) return;
  tch.poll = now;
  int x, y;
  bool p = touchRead(x, y);
  if (p) {
    if (!tch.down) { tch.down = true; tch.x0 = x; tch.y0 = y; tch.at = now; tch.longSent = false; }
    tch.x = x; tch.y = y;
    if (!tch.longSent && now - tch.at > 900 && abs(x - tch.x0) < 20 && abs(y - tch.y0) < 20) {
      tch.longSent = true;
      pushEv(EV_BACK);
    }
  } else if (tch.down) {
    tch.down = false;
    if (tch.longSent) return;
    int dx = tch.x - tch.x0, dy = tch.y - tch.y0;
    if (abs(dx) > 50 && abs(dx) > abs(dy) * 2) pushEv(dx < 0 ? EV_NEXT : EV_PREV);
    else if (abs(dy) > 40 && abs(dy) > abs(dx) * 2) pushEv(dy < 0 ? EV_DOWN : EV_UP);
    else pushEv(EV_TAP, tch.x0, tch.y0);
  }
#endif
}

// ---------------------------------------------------------------- опрос

void inputInit() {
  boardButtonInit();
  if (PIN_BTN_UP >= 0) {
    pinMode(PIN_BTN_UP, INPUT_PULLUP);
    pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
    pinMode(PIN_BTN_OK, INPUT_PULLUP);
    pinMode(PIN_BTN_BACK, INPUT_PULLUP);
  }
  if (cfg.control == CTRL_JOY) joyInit();
}

// зовётся и из цикла развёртки, чтобы короткие нажатия не терялись
void pollInput() {
  // кнопка на плате работает всегда: клик дальше, двойной — действие, держать — пауза
  switch (btnUpdate(bBoard, boardButtonDown(), true)) {
    case 1: pushEv(EV_NEXT); break;
    case 2: pushEv(EV_OK); break;
    case 3: pushEv(EV_PAUSE); break;
    case 4: pushEv(EV_RESET); break;
  }
  if ((cfg.control == CTRL_BUTTONS || inWizard) && PIN_BTN_UP >= 0) {
    // вверх/вниз: коротко листают, долго — соседняя страница
    int r = btnUpdate(bUp, digitalRead(PIN_BTN_UP) == LOW, false);
    if (r == 1) pushEv(EV_UP); else if (r == 3) pushEv(EV_PREV);
    r = btnUpdate(bDown, digitalRead(PIN_BTN_DOWN) == LOW, false);
    if (r == 1) pushEv(EV_DOWN); else if (r == 3) pushEv(EV_NEXT);
    r = btnUpdate(bOk, digitalRead(PIN_BTN_OK) == LOW, false);
    if (r == 1) pushEv(EV_OK); else if (r == 3) pushEv(EV_PAUSE);
    r = btnUpdate(bBack, digitalRead(PIN_BTN_BACK) == LOW, false);
    if (r == 1) pushEv(EV_BACK); else if (r == 4) pushEv(EV_RESET);
  }
  if (cfg.control == CTRL_JOY) joyPoll();
  touchPoll();
}
