// GPS по UART (NEO-6M/7M/8M и любые с NMEA). Разбираем GGA, RMC и GSV сами, без библиотек.
#pragma once

struct Sat { uint8_t prn, elev, snr; uint16_t az; };

struct GpsState {
  bool fix = false;
  uint8_t sats = 0, inView = 0;
  float lat = 0, lon = 0, alt = 0, hdop = 99, kmh = 0, course = 0;
  uint32_t epoch = 0, epochAt = 0;       // UTC из RMC и когда он пришёл
  uint32_t lastLine = 0, lastFix = 0, lines = 0, bad = 0;
  Sat sat[24];
  uint8_t satN = 0;
} gps;

Sat gsvTmp[24];
uint8_t gsvTmpN = 0;
char nmea[100];
uint8_t nmeaLen = 0;

uint32_t gpsUtc() { return gps.epoch ? gps.epoch + (millis() - gps.epochAt) / 1000 : 0; }
bool gpsHasFix() { return cfg.useGps && gps.fix && millis() - gps.lastFix < 5000; }

// дни от 1970-01-01 по григорианскому календарю
uint32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (uint32_t)(era * 146097 + (int)doe - 719468);
}

float nmeaCoord(const char *v, const char *hemi) {
  if (!*v) return 0;
  float raw = atof(v);
  int deg = (int)(raw / 100);
  float c = deg + (raw - deg * 100) / 60.0f;
  return (*hemi == 'S' || *hemi == 'W') ? -c : c;
}

void nmeaLine(char *s) {
  // контрольная сумма
  char *star = strchr(s, '*');
  if (!star || s[0] != '$') { gps.bad++; return; }
  uint8_t cs = 0;
  for (char *p = s + 1; p < star; p++) cs ^= (uint8_t)*p;
  if (strtol(star + 1, nullptr, 16) != cs) { gps.bad++; return; }
  *star = 0;

  const int MAXF = 21;
  char *f[MAXF];
  int n = 0;
  for (char *p = s; n < MAXF;) {
    f[n++] = p;
    char *c = strchr(p, ',');
    if (!c) break;
    *c = 0;
    p = c + 1;
  }
  if (strlen(f[0]) < 6) return;
  const char *type = f[0] + 3;
  gps.lines++;
  gps.lastLine = millis();
  gpsSeen = true;

  if (!strcmp(type, "GGA") && n >= 10) {
    int q = atoi(f[6]);
    gps.sats = atoi(f[7]);
    gps.hdop = *f[8] ? atof(f[8]) : 99;
    if (q > 0) {
      gps.lat = nmeaCoord(f[2], f[3]);
      gps.lon = nmeaCoord(f[4], f[5]);
      gps.alt = atof(f[9]);
      gps.fix = true;
      gps.lastFix = millis();
    } else gps.fix = false;
  } else if (!strcmp(type, "RMC") && n >= 10) {
    bool valid = *f[2] == 'A';
    if (valid) {
      gps.lat = nmeaCoord(f[3], f[4]);
      gps.lon = nmeaCoord(f[5], f[6]);
      gps.kmh = atof(f[7]) * 1.852f;
      gps.course = atof(f[8]);
    }
    if (strlen(f[1]) >= 6 && strlen(f[9]) == 6) {
      int hh = (f[1][0] - '0') * 10 + f[1][1] - '0', mi = (f[1][2] - '0') * 10 + f[1][3] - '0', ss = (f[1][4] - '0') * 10 + f[1][5] - '0';
      int dd = (f[9][0] - '0') * 10 + f[9][1] - '0', mo = (f[9][2] - '0') * 10 + f[9][3] - '0', yy = 2000 + (f[9][4] - '0') * 10 + f[9][5] - '0';
      if (yy >= 2024 && mo >= 1 && mo <= 12) {
        gps.epoch = daysFromCivil(yy, mo, dd) * 86400u + hh * 3600 + mi * 60 + ss;
        gps.epochAt = millis();
        if (!bootUtc) bootUtc = gps.epoch - millis() / 1000;
      }
    }
  } else if (!strcmp(type, "GSV") && n >= 4) {
    int total = atoi(f[1]), num = atoi(f[2]);
    if (num == 1) gsvTmpN = 0;
    gps.inView = atoi(f[3]);
    for (int i = 4; i + 3 < n + 1 && i + 3 <= n; i += 4) {
      if (gsvTmpN >= 24 || !*f[i]) break;
      Sat &st = gsvTmp[gsvTmpN++];
      st.prn = atoi(f[i]);
      st.elev = i + 1 < n ? atoi(f[i + 1]) : 0;
      st.az = i + 2 < n ? atoi(f[i + 2]) : 0;
      st.snr = i + 3 < n ? atoi(f[i + 3]) : 0;
    }
    if (num == total) {
      memcpy(gps.sat, gsvTmp, sizeof(Sat) * gsvTmpN);
      gps.satN = gsvTmpN;
    }
  }
}

void gpsInit() {
  if (!cfg.useGps) return;
  gpsSerialBegin();
}

void serviceGps() {
  if (!cfg.useGps) return;
  int budget = 256;
  while (GpsSerial.available() && budget--) {
    char c = GpsSerial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      nmea[nmeaLen] = 0;
      if (nmeaLen > 6) nmeaLine(nmea);
      nmeaLen = 0;
    } else if (nmeaLen < sizeof(nmea) - 1) nmea[nmeaLen++] = c;
    else nmeaLen = 0;
  }
  if (gps.fix && millis() - gps.lastFix > 5000) gps.fix = false;
}
