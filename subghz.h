// CC1101: спектр 315/433/868/915 МГц и запись коротких посылок (пульты, датчики, шлагбаумы).
// Только приём. Посылка — это длительности импульсов с выхода GDO0 в режиме OOK.
#pragma once

#if defined(BOARD_ESPRESSIF) && !defined(BB_SIM)
  #define BB_ISR IRAM_ATTR
#else
  #define BB_ISR
#endif

struct SubBand { const char *name; float from, to, listen; };
const SubBand SUB_BANDS[SUB_COUNT] = {
  { "315", 310.0f, 320.0f, 315.00f },
  { "433", 430.0f, 440.0f, 433.92f },
  { "868", 863.0f, 870.0f, 868.35f },
  { "915", 902.0f, 928.0f, 915.00f },
};

const int SUB_N = 96;                    // точек на полосу
const int SUB_WH = 40;
float subLevel[SUB_N];                   // дБм
float subPeak[SUB_N];
uint8_t subWf[SUB_WH][SUB_N];
int subWfHead = 0, subPos = 0;
uint32_t subSweeps = 0;
bool subListen = false;                  // false — развёртка, true — стоим на одной частоте и ловим посылки
float subFreq = 433.92f;
float subRssi = -120, subFloor = -100;
uint32_t subRssiAt = 0;

struct Burst {
  uint32_t at;
  float mhz;
  int8_t rssi;
  uint16_t ms, n;
  uint16_t shortUs, longUs;
  char guess[18];
  uint16_t p[64];
};
const int BURSTS = 6;
Burst bursts[BURSTS];
int burstHead = 0, burstCount = 0;
uint32_t burstTotal = 0;

// импульсы с GDO0: длительности в мкс, уровни чередуются
const int PULSE_N = 512;
volatile uint16_t pulses[PULSE_N];
volatile uint16_t pulseHead = 0;
volatile uint32_t pulseLast = 0;

void BB_ISR subIsr() {
  uint32_t t = micros();
  uint32_t d = t - pulseLast;
  if (d < 60) return;                    // дребезг шумом
  pulseLast = t;
  pulses[pulseHead] = d > 65535 ? 65535 : d;
  pulseHead = (pulseHead + 1) % PULSE_N;
}

struct {
  bool on = false;
  uint32_t start = 0, lastAbove = 0;
  uint16_t idx = 0;
  int8_t peak = -127;
} sb;

#if HAS_CC1101
CC1101 *cc = nullptr;

bool ccInit() {
  if (!cfg.useCc || PIN_CC_CS < 0) return false;
  if (!cc) cc = new CC1101(new Module(PIN_CC_CS, PIN_CC_GDO0, RADIOLIB_NC, RADIOLIB_NC));
  const SubBand &b = SUB_BANDS[cfg.subBand];
  subFreq = b.listen;
  if (cc->begin(b.listen, 4.8, 5.0, 135.0, 0, 16) != RADIOLIB_ERR_NONE) return false;
  cc->setOOK(true);
  cc->receiveDirectAsync();
  pinMode(PIN_CC_GDO0, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_CC_GDO0), subIsr, CHANGE);
  for (int i = 0; i < SUB_N; i++) { subLevel[i] = -110; subPeak[i] = -110; }
  return true;
}

void ccTune(float mhz) {
  cc->setFrequency(mhz);
  cc->receiveDirectAsync();
}

float subPointMhz(int i) {
  const SubBand &b = SUB_BANDS[cfg.subBand];
  return b.from + (b.to - b.from) * i / (SUB_N - 1);
}

void subSetBand(int band) {
  cfg.subBand = band;
  subFreq = SUB_BANDS[band].listen;
  subPos = 0;
  memset(subWf, 0, sizeof(subWf));
  for (int i = 0; i < SUB_N; i++) { subLevel[i] = -110; subPeak[i] = -110; }
  if (ccOk) ccTune(subListen ? subFreq : subPointMhz(0));
}

void subSetListen(bool on, float mhz) {
  subListen = on;
  subFreq = mhz;
  sb.on = false;
  if (ccOk) ccTune(on ? subFreq : subPointMhz(subPos));
}

// развёртка кусками, чтобы не держать цикл
void subSweepStep(int points) {
  for (int k = 0; k < points; k++) {
    ccTune(subPointMhz(subPos));
    delayMicroseconds(450);
    float r = cc->getRSSI();
    subLevel[subPos] += (r - subLevel[subPos]) * (r > subLevel[subPos] ? 0.7f : 0.3f);
    if (r > subPeak[subPos]) subPeak[subPos] = r;
    else subPeak[subPos] -= 0.15f;
    int w = constrain((int)((r + 110) * 255 / 70), 0, 255);
    if (w > subWf[subWfHead][subPos]) subWf[subWfHead][subPos] = w;
    if (++subPos >= SUB_N) {
      subPos = 0;
      subSweeps++;
      subWfHead = (subWfHead + SUB_WH - 1) % SUB_WH;
      memset(subWf[subWfHead], 0, SUB_N);
    }
  }
}

void guessBurst(Burst &b) {
  // два кластера длительностей: короткий и длинный. Паузы между повторами (в разы длиннее) не считаем
  int n = min((int)b.n, 64);
  uint16_t s[64];
  memcpy(s, b.p, n * 2);
  for (int i = 1; i < n; i++) { uint16_t v = s[i]; int j = i - 1; while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; } s[j + 1] = v; }
  uint32_t cut = n ? (uint32_t)s[n / 2] * 7 / 2 : 0;
  uint32_t mn = 65535, mx = 0;
  for (int i = 0; i < n; i++) if (b.p[i] <= cut) { mn = min(mn, (uint32_t)b.p[i]); mx = max(mx, (uint32_t)b.p[i]); }
  uint32_t mid = (mn + mx) / 2, sa = 0, la = 0, sn = 0, ln = 0;
  for (int i = 0; i < n; i++) {
    if (b.p[i] > cut) continue;
    if (b.p[i] < mid) { sa += b.p[i]; sn++; } else { la += b.p[i]; ln++; }
  }
  b.shortUs = sn ? sa / sn : 0;
  b.longUs = ln ? la / ln : 0;
  float ratio = b.shortUs ? b.longUs / (float)b.shortUs : 0;
  if (b.n < 16) strcpy(b.guess, "short burst");
  else if (ratio > 2.4f && ratio < 3.6f && b.shortUs > 150 && b.shortUs < 700) snprintf(b.guess, sizeof(b.guess), "PWM 1:3 %db", (int)(b.n / 2));
  else if (ratio > 1.7f && ratio < 2.3f) snprintf(b.guess, sizeof(b.guess), "Manchester?");
  else if (ratio < 1.3f) snprintf(b.guess, sizeof(b.guess), "carrier/NRZ");
  else snprintf(b.guess, sizeof(b.guess), "OOK %.1f:1", ratio);
}

void subFinishBurst() {
  uint16_t end = pulseHead;
  int n = (end - sb.idx + PULSE_N) % PULSE_N;
  uint32_t ms = millis() - sb.start;
  if (n < 8 || ms < 5) return;
  Burst &b = bursts[burstHead];
  b.at = millis();
  b.mhz = subFreq;
  b.rssi = sb.peak;
  b.ms = min(ms, (uint32_t)65535);
  b.n = n;
  for (int i = 0; i < 64; i++) b.p[i] = i < n ? pulses[(sb.idx + i) % PULSE_N] : 0;
  guessBurst(b);
  burstHead = (burstHead + 1) % BURSTS;
  if (burstCount < BURSTS) burstCount++;
  burstTotal++;

  static char d[480];
  int k = snprintf(d, sizeof(d), "\"mhz\":%.3f,\"rssi\":%d,\"ms\":%u,\"n\":%u,\"short\":%u,\"long\":%u,\"guess\":\"%s\",\"p\":[",
                   b.mhz, b.rssi, b.ms, b.n, b.shortUs, b.longUs, b.guess);
  for (int i = 0; i < min((int)b.n, 64) && k < (int)sizeof(d) - 8; i++) k += snprintf(d + k, sizeof(d) - k, i ? ",%u" : "%u", b.p[i]);
  snprintf(d + k, sizeof(d) - k, "]");
  char t[48];
  snprintf(t, sizeof(t), "%.2f MHz %ddBm %ums %s", b.mhz, b.rssi, b.ms, b.guess);
  logEvent(LT_SUB, d, t);
}

// зовётся часто, в том числе из развёртки nRF
void subFast() {
  if (!ccOk || !subListen) return;
  uint32_t now = millis();
  if (now - subRssiAt < 3) return;
  subRssiAt = now;
  float r = cc->getRSSI();
  subRssi = r;
  float thr = max(subFloor + 12, -85.0f);
  if (r > thr) {
    if (!sb.on) { sb.on = true; sb.start = now; sb.idx = (pulseHead - 4 + PULSE_N) % PULSE_N; sb.peak = -127; }
    sb.lastAbove = now;
    if (r > sb.peak) sb.peak = (int8_t)r;
  } else {
    subFloor += (r - subFloor) * 0.01f;
    if (sb.on && now - sb.lastAbove > 25) { sb.on = false; subFinishBurst(); }
  }
  if (sb.on && now - sb.start > 3000) { sb.on = false; subFinishBurst(); }   // постоянная несущая
}

void serviceSub() {
  if (!ccOk) return;
  if (subListen) subFast();
  else subSweepStep(page == P_SUB ? 24 : 4);
}

int subPeakIndex() {
  int k = 0;
  for (int i = 1; i < SUB_N; i++) if (subPeak[i] > subPeak[k]) k = i;
  return k;
}
#else
bool ccInit() { return false; }
void subFast() {}
void serviceSub() {}
void subSetBand(int) {}
void subSetListen(bool, float) {}
float subPointMhz(int) { return 0; }
int subPeakIndex() { return 0; }
#endif
