// Режим монитора: кадры выдумывает sim.cpp.
#pragma once
#include "sim_core.h"

typedef int wifi_promiscuous_pkt_type_t;
struct wifi_pkt_rx_ctrl_t { int rssi; int channel; int sig_len; };
struct wifi_promiscuous_pkt_t { wifi_pkt_rx_ctrl_t rx_ctrl; uint8_t payload[64]; };
struct wifi_promiscuous_filter_t { uint32_t filter_mask; };
#define WIFI_PROMIS_FILTER_MASK_MGMT 1
#define WIFI_PROMIS_FILTER_MASK_DATA 2
#define WIFI_SECOND_CHAN_NONE 0
typedef void (*wifi_promiscuous_cb_t)(void *, wifi_promiscuous_pkt_type_t);

inline bool simPromisc = false;
inline int simPromiscCh = 1;
inline wifi_promiscuous_cb_t simPromiscCb = nullptr;

inline int esp_wifi_set_promiscuous(bool on) { simPromisc = on; return 0; }
inline int esp_wifi_set_promiscuous_rx_cb(wifi_promiscuous_cb_t cb) { simPromiscCb = cb; return 0; }
inline int esp_wifi_set_promiscuous_filter(const wifi_promiscuous_filter_t *) { return 0; }
inline int esp_wifi_set_channel(int ch, int) { simPromiscCh = ch; return 0; }
inline int esp_wifi_scan_stop() { return 0; }
