// Счётчик кадров 802.11 (только ESP32): ESP слушает эфир в режиме монитора и ничего не передаёт.
// Видно, сколько маяков, запросов, данных и деаутентификаций летает на каждом канале.
#pragma once

enum { PK_BEACON, PK_PROBE, PK_RESP, PK_DATA, PK_DEAUTH, PK_OTHER, PK_COUNT };
const char *const PK_NAMES[PK_COUNT] = { "beacon", "probe", "resp", "data", "deauth", "other" };

struct PktChan { uint32_t n[PK_COUNT]; int8_t rssiMax; };
volatile PktChan pktCh[14];
volatile uint32_t pktSecN[3];            // за текущую секунду: служебные, данные, деаут
uint16_t pktHist[3][60];                 // кадров в секунду за последнюю минуту
int pktHistHead = 0;
uint32_t pktTotal[PK_COUNT];
bool pktOn = false, pktLock = false;
int pktChan = 1;
uint32_t pktHopAt = 0, pktSecAt = 0, pktStartedAt = 0, deauthAlertAt = 0;
int deauthStreak = 0;

// кто передаёт и кто ищет сети: только счёт, сами адреса не храним
const int UNIQ_N = 256;
uint32_t uniqTx[UNIQ_N], uniqProbe[UNIQ_N];
volatile uint16_t uniqTxN = 0, uniqProbeN = 0;

bool uniqAdd(uint32_t *set, volatile uint16_t &count, const uint8_t *mac) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 6; i++) h = (h ^ mac[i]) * 16777619u;
  if (!h) h = 1;
  for (int i = 0; i < 16; i++) {
    uint32_t &s = set[(h + i) & (UNIQ_N - 1)];
    if (s == h) return false;
    if (!s) { s = h; count++; return true; }
  }
  return false;
}

void pktCount(const uint8_t *p, int len, int ch, int rssi) {
  if (len < 24 || ch < 1 || ch > 14) return;
  uint8_t fc = p[0];
  int type = (fc >> 2) & 3, sub = fc >> 4;
  int k = PK_OTHER;
  if (type == 0) {
    if (sub == 8) k = PK_BEACON;
    else if (sub == 4) k = PK_PROBE;
    else if (sub == 5) k = PK_RESP;
    else if (sub == 12 || sub == 10) k = PK_DEAUTH;
  } else if (type == 2) k = PK_DATA;
  volatile PktChan &c = pktCh[ch - 1];
  c.n[k]++;
  if (rssi > c.rssiMax) c.rssiMax = rssi;
  pktSecN[k == PK_DATA ? 1 : k == PK_DEAUTH ? 2 : 0]++;
  uniqAdd(uniqTx, uniqTxN, p + 10);
  if (k == PK_PROBE) uniqAdd(uniqProbe, uniqProbeN, p + 10);
}

#if HAS_PROMISC
void pktCb(void *buf, wifi_promiscuous_pkt_type_t) {
  const wifi_promiscuous_pkt_t *pk = (const wifi_promiscuous_pkt_t *)buf;
  pktCount(pk->payload, pk->rx_ctrl.sig_len, pk->rx_ctrl.channel, pk->rx_ctrl.rssi);
}
#endif

void pktReset() {
  memset((void *)pktCh, 0, sizeof(pktCh));
  for (int i = 0; i < 14; i++) pktCh[i].rssiMax = -127;
  memset(pktHist, 0, sizeof(pktHist));
  memset(pktTotal, 0, sizeof(pktTotal));
  memset(uniqTx, 0, sizeof(uniqTx));
  memset(uniqProbe, 0, sizeof(uniqProbe));
  uniqTxN = uniqProbeN = 0;
  pktStartedAt = millis();
}

int webChannel();                        // канал своей точки доступа или домашней сети, 0 если нет

void pktSetChannel(int ch) {
  pktChan = ch;
#if HAS_PROMISC
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
#endif
}

void pktStart() {
#if HAS_PROMISC
  if (pktOn) return;
  wifiHold = true;
  WiFi.scanDelete();
  esp_wifi_scan_stop();
  wifiScanning = false;
  if (!pktStartedAt) pktReset();
  wifi_promiscuous_filter_t f = { WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA };
  esp_wifi_set_promiscuous_filter(&f);
  esp_wifi_set_promiscuous_rx_cb(&pktCb);
  esp_wifi_set_promiscuous(true);
  int wc = webChannel();
  if (wc) { pktLock = true; pktSetChannel(wc); }   // иначе телефон отвалится от сайта
  else pktSetChannel(pktChan);
  pktOn = true;
  pktSecAt = pktHopAt = millis();
#endif
}

void pktStop() {
#if HAS_PROMISC
  if (!pktOn) return;
  esp_wifi_set_promiscuous(false);
  pktOn = false;
  wifiHold = false;
#endif
}

void servicePkt() {
  if (!pktOn) return;
  uint32_t now = millis();
  if (!pktLock && now - pktHopAt >= 250) {
    pktHopAt = now;
    pktSetChannel(pktChan % 13 + 1);
  }
  if (now - pktSecAt >= 1000) {
    pktSecAt = now;
    uint32_t s[3] = { pktSecN[0], pktSecN[1], pktSecN[2] };
    pktSecN[0] = pktSecN[1] = pktSecN[2] = 0;
    pktHistHead = (pktHistHead + 1) % 60;
    for (int i = 0; i < 3; i++) pktHist[i][pktHistHead] = min(s[i], (uint32_t)65535);
    for (int k = 0; k < PK_COUNT; k++) {
      uint32_t t = 0;
      for (int c = 0; c < 14; c++) t += pktCh[c].n[k];
      pktTotal[k] = t;
    }
    // десятки деаутентификаций в секунду подряд — кого-то выбивают из сети
    deauthStreak = s[2] >= 15 ? deauthStreak + 1 : 0;
    if (deauthStreak >= 2 && now - deauthAlertAt > 30000) {
      deauthAlertAt = now;
      int worst = 0;
      for (int c = 1; c < 14; c++) if (pktCh[c].n[PK_DEAUTH] > pktCh[worst].n[PK_DEAUTH]) worst = c;
      char t[40];
      snprintf(t, sizeof(t), "deauth flood ch%d %lu/s", worst + 1, (unsigned long)s[2]);
      alert("deauth", t);
    }
  }
}
