// nRF24L01(+) как анализатор 2400..2525 МГц: RPD на каждом канале + разбор, что именно видно.
#pragma once

RF24 radio(PIN_NRF_CE, PIN_NRF_CSN);

const int SAMPLES   = 4;                // замеров RPD на канал за проход
const int SWEEPS    = 2;                // проходов на кадр
const int HITS_MAX  = SAMPLES * SWEEPS;
const int SETTLE_US = 170;              // 130 мкс вход в RX + 40 мкс на RPD (даташит)
const int GAP_US    = 35;

uint32_t nrfRetryAt = 0;

uint8_t  hits[CH_N];
float    level[CH_N];                   // сглаженный уровень 0..1
float    peak[CH_N];                    // пик с медленным спадом
float    slowAvg[CH_N];                 // долгое среднее
uint32_t busyHits[CH_N];                // всё время с последнего сброса
uint32_t busySamples = 0;
uint32_t sweepCount  = 0;
uint32_t statsFrom   = 0;
uint32_t snapHits[CH_N], snapSamples = 0, snapAt = 0;

const int WH = 84;                      // строк водопада
uint8_t wf[WH][CH_N];
uint8_t wfMax[CH_N];
int wfHead = 0, wfSpeed = 1, wfAcc = 0;

void pollInput();
void subFast();

bool nrfInit() {
  if (!cfg.useNrf) return false;
  if (!radio.begin()) return false;
  if (!radio.isChipConnected()) return false;
  nrfPlus = radio.isPVariant();
  radio.setAutoAck(false);
  radio.disableCRC();
  radio.setRetries(0, 0);
  radio.setDataRate(RF24_1MBPS);
  radio.setPALevel(RF24_PA_MIN);
  radio.startListening();
  return true;
}

// Один проход по всем каналам. CE дёргаем сами: так быстрее, чем start/stopListening.
// RPD = 1, если на канале больше -64 дБм. Несколько замеров дают долю занятости.
void sweepOnce() {
  for (int ch = 0; ch < CH_N; ch++) {
    radio.ce(LOW);
    radio.setChannel(ch);
    radio.ce(HIGH);
    delayMicroseconds(SETTLE_US);
    uint8_t h = 0;
    for (int s = 0; s < SAMPLES; s++) {
      if (s) delayMicroseconds(GAP_US);
      if (radio.testRPD()) h++;
    }
    hits[ch] += h;
    if ((ch & 15) == 0) { pollInput(); subFast(); }
  }
  sweepCount++;
}

// ---------------------------------------------------------------- что это за сигналы

enum { SG_WIFI, SG_WIDE, SG_OVEN, SG_CARRIER, SG_NARROW, SG_BLEADV, SG_HOP, SG_COUNT };
const char *const SG_KEYS[SG_COUNT] = { "wifi", "wide", "oven", "carrier", "narrow", "bleadv", "hop" };

struct Sig { uint8_t type, lo, hi, ch; float lvl; };
const int SIG_MAX = 8;
Sig sigs[SIG_MAX];
int sigN = 0;
uint32_t hopHits = 0, hopAt = 0;
float hopRate = 0;                      // коротких всплесков в секунду вне постоянных сигналов
uint32_t jamSince = 0, jamAlertAt = 0;
uint32_t sigSeen[SG_COUNT][16];         // когда последний раз видели тип в полосе 8 МГц

void sigName(const Sig &s, char *b, int n) {
  switch (s.type) {
    case SG_WIFI: snprintf(b, n, "Wi-Fi ch%d", s.ch); break;
    case SG_WIDE: snprintf(b, n, "wideband %d-%d", 2400 + s.lo, 2400 + s.hi); break;
    case SG_OVEN: snprintf(b, n, "microwave?"); break;
    case SG_CARRIER: snprintf(b, n, "carrier %d", 2400 + s.ch); break;
    case SG_NARROW: snprintf(b, n, "narrow %d", 2400 + s.ch); break;
    case SG_BLEADV: snprintf(b, n, "BLE adv"); break;
    case SG_HOP: snprintf(b, n, "hopping %.0f/s", hopRate); break;
  }
}

uint16_t sigColor(uint8_t t) {
  switch (t) {
    case SG_WIFI: return C_WIFI;
    case SG_BLEADV: return C_BLE;
    case SG_CARRIER: case SG_WIDE: case SG_OVEN: return C_WARN;
    case SG_HOP: return C_AMBER;
  }
  return C_ACCENT;
}

void addSig(uint8_t type, int lo, int hi, int ch, float lvl) {
  if (sigN >= SIG_MAX) {
    int weak = 0;
    for (int i = 1; i < sigN; i++) if (sigs[i].lvl < sigs[weak].lvl) weak = i;
    if (sigs[weak].lvl >= lvl) return;
    sigs[weak] = { type, (uint8_t)lo, (uint8_t)hi, (uint8_t)ch, lvl };
    return;
  }
  sigs[sigN++] = { type, (uint8_t)lo, (uint8_t)hi, (uint8_t)ch, lvl };
}

void analyzeSpectrum() {
  uint32_t now = millis();
  sigN = 0;
  const float thr = 0.07f;
  int ch = 0;
  while (ch < CH_N) {
    if (level[ch] <= thr) { ch++; continue; }
    int lo = ch, hi = ch, gap = 0;
    for (int k = ch + 1; k < CH_N; k++) {
      if (level[k] > thr) { hi = k; gap = 0; }
      else if (++gap > 2) break;
    }
    ch = hi + 1;
    int w = hi - lo + 1, c = (lo + hi) / 2;
    float m = meanOf(level, lo, hi);
    int top = lo;
    for (int k = lo; k <= hi; k++) if (level[k] > level[top]) top = k;
    if (w >= 22) {
      // соседние сети сливаются в один кусок: ищем в нём колокола по 20 МГц
      bool used[CH_N] = {false};
      int found = 0;
      for (int it = 0; it < 5; it++) {
        int bm = -1;
        float bv = 0;
        for (int k = lo + 4; k <= hi - 4; k++) {
          if (used[k]) continue;
          float v = meanOf(level, k - 8, k + 8);
          if (v > bv) { bv = v; bm = k; }
        }
        if (bm < 0 || bv < 0.1f) break;
        float edge = (meanOf(level, bm - 14, bm - 11) + meanOf(level, bm + 11, bm + 14)) / 2;
        if (edge > bv * 0.8f && found) break;          // дальше ровная полка, не колокол
        int nw = nearestWifi(bm);
        if (nw) { addSig(SG_WIFI, max(lo, bm - 10), min(hi, bm + 10), nw, bv); found++; }
        for (int k = max(0, bm - 10); k <= min(CH_N - 1, bm + 10); k++) used[k] = true;
      }
      int rest = 0;
      for (int k = lo; k <= hi; k++) if (!used[k] && level[k] > thr) rest++;
      if (!found) {
        if (w < 45 && lo >= 30 && hi <= 80 && slowAvg[c] < 0.5f * level[c]) addSig(SG_OVEN, lo, hi, c, m);
        else addSig(SG_WIDE, lo, hi, c, m);
      } else if (rest > 30) addSig(SG_WIDE, lo, hi, c, m * 0.5f);
    }
    else if (w >= 12 && nearestWifi(c)) addSig(SG_WIFI, lo, hi, nearestWifi(c), m);
    else if (w <= 4 && (abs(top - 2) <= 1 || abs(top - 26) <= 1 || abs(top - 80) <= 1) && level[top] < 0.4f) addSig(SG_BLEADV, lo, hi, top, m);
    // ровный сигнал выше 2495 МГц, где Wi-Fi нет: видеопередатчик или несущая
    else if (slowAvg[top] > 0.25f && (w <= 4 || !nearestWifi(c))) addSig(SG_CARRIER, lo, hi, top, level[top]);
    else addSig(SG_NARROW, lo, hi, top, m);
  }

  float dt = (now - hopAt) / 1000.0f;
  if (dt >= 1) {
    hopRate = hopHits / dt;
    hopHits = 0;
    hopAt = now;
  }
  if (hopRate > 25) addSig(SG_HOP, 0, 79, 40, min(1.0f, hopRate / 200));

  // сортировка по силе
  for (int i = 1; i < sigN; i++) {
    Sig v = sigs[i];
    int j = i - 1;
    while (j >= 0 && sigs[j].lvl < v.lvl) { sigs[j + 1] = sigs[j]; j--; }
    sigs[j + 1] = v;
  }

  // новое — в журнал, но не чаще раза в минуту на тип и полосу
  for (int i = 0; i < sigN; i++) {
    const Sig &s = sigs[i];
    uint32_t &seen = sigSeen[s.type][s.ch / 8];
    bool fresh = !seen || now - seen > 60000;
    seen = now;
    if (!fresh || now < 8000 || s.type == SG_NARROW || s.type == SG_BLEADV) continue;
    char nm[28], d[96];
    sigName(s, nm, sizeof(nm));
    snprintf(d, sizeof(d), "\"s\":\"%s\",\"lo\":%d,\"hi\":%d,\"ch\":%d,\"lvl\":%.2f", SG_KEYS[s.type], 2400 + s.lo, 2400 + s.hi, s.ch, s.lvl);
    logEvent(LT_SIG, d, nm);
  }

  // вся полоса забита дольше 3 с — так выглядит глушилка или очень плотный эфир
  float band = meanOf(level, 0, 83);
  if (band > 0.6f) {
    if (!jamSince) jamSince = now;
    if (now - jamSince > 3000 && now - jamAlertAt > 60000) {
      jamAlertAt = now;
      alert("jam", "2.4 GHz band saturated");
    }
  } else jamSince = 0;
}

void spectrumSnapshot() {
  if (!cfg.logSpectrum || !snapSamples) return;
  static char d[CH_N * 2 + 40];
  int n = snprintf(d, sizeof(d), "\"from\":2400,\"step\":1,\"duty\":\"");
  for (int ch = 0; ch < CH_N; ch++) {
    int v = min(255, (int)(snapHits[ch] * 255 / snapSamples));
    n += snprintf(d + n, sizeof(d) - n, "%02x", v);
  }
  snprintf(d + n, sizeof(d) - n, "\"");
  logEvent(LT_SPEC, d, "spectrum snapshot");
  memset(snapHits, 0, sizeof(snapHits));
  snapSamples = 0;
}

void processFrame() {
  for (int ch = 0; ch < CH_N; ch++) {
    float v = hits[ch] / (float)HITS_MAX;
    // короткий всплеск там, где обычно тихо — признак скачков по частоте
    if (hits[ch] && slowAvg[ch] < 0.03f && level[ch] < 0.1f) hopHits++;
    level[ch] += (v - level[ch]) * (v > level[ch] ? 0.6f : 0.25f);
    if (v > peak[ch]) peak[ch] = v;
    else peak[ch] *= 0.985f;
    slowAvg[ch] += (v - slowAvg[ch]) * 0.02f;
    busyHits[ch] += hits[ch];
    snapHits[ch] += hits[ch];
    // корень, чтобы слабые всплески было видно в водопаде
    uint8_t w = (uint8_t)(sqrtf(v) * 255.0f);
    if (w > wfMax[ch]) wfMax[ch] = w;
  }
  busySamples += HITS_MAX;
  snapSamples += HITS_MAX;

  if (++wfAcc >= wfSpeed) {
    wfAcc = 0;
    wfHead = (wfHead + WH - 1) % WH;
    memcpy(wf[wfHead], wfMax, CH_N);
    memset(wfMax, 0, CH_N);
  }

  if (streamCsv) {
    static char line[CH_N * 2 + 16];
    int n = snprintf(line, sizeof(line), "%lu", (unsigned long)millis());
    for (int ch = 0; ch < CH_N; ch++) {
      line[n++] = ',';
      line[n++] = '0' + hits[ch];
    }
    line[n++] = '\n';
    Serial.write((const uint8_t *)line, n);
  }

  memset(hits, 0, CH_N);
  frames++;
}

void resetStats() {
  memset(busyHits, 0, sizeof(busyHits));
  busySamples = 0;
  for (int ch = 0; ch < CH_N; ch++) { peak[ch] = 0; slowAvg[ch] = 0; }
  memset(wf, 0, sizeof(wf));
  memset(wfMax, 0, sizeof(wfMax));
  statsFrom = millis();
}

// занятость за всё время с последнего сброса
void dutyOf(float *duty) {
  for (int ch = 0; ch < CH_N; ch++) duty[ch] = busySamples ? busyHits[ch] / (float)busySamples : 0;
}

// лучший канал из 1/6/11: занятость в его полосе + штраф за соседние сети
float wifiChannelScore(const float *duty, int c);   // в wifi.h, там список сетей

int cleanestChannel(const float *duty) {
  int best = 1;
  float cv = 1e9;
  for (int ch = 1; ch < CH_N - 1; ch++) {
    float v = duty[ch - 1] + duty[ch] * 2 + duty[ch + 1];
    if (v < cv) { cv = v; best = ch; }
  }
  return best;
}

// тише всего среди каналов Zigbee 11..26 (по 2 МГц)
int bestZigbee(const float *duty) {
  int best = 11;
  float bv = 1e9;
  for (int c = 11; c <= 26; c++) {
    int m = zigbeeCenter(c);
    float v = meanOf(duty, m - 1, m + 1);
    if (v < bv) { bv = v; best = c; }
  }
  return best;
}
