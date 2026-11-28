// Питомец. Растёт от того, что прибор сам услышал в эфире: новые сети, BLE, посылки, километры с GPS.
// Только слушает: ничего не передаёт и ни к кому не подключается.
#pragma once

enum { MOOD_SLEEP, MOOD_SLEEPY, MOOD_BORED, MOOD_CALM, MOOD_CURIOUS, MOOD_HAPPY, MOOD_EXCITED, MOOD_ALERT, MOOD_COUNT };
const char *const MOOD_NAMES[MOOD_COUNT] = { "asleep", "sleepy", "bored", "calm", "curious", "happy", "excited", "worried" };

struct PetSave {
  uint32_t magic;
  uint32_t xp;
  uint32_t nets, bles, bursts, alerts, sigs;
  float km;
  uint32_t ageSec;                       // сколько всего прожил (время работы прибора)
  char name[12];
};
const uint32_t PET_MAGIC = 0x9E7B0001u;
PetSave pet;

int petMood = MOOD_CALM, petMoodWas = -1;
uint32_t petMoodAt = 0, petSavedAt = 0, petTickAt = 0, petLevelUpAt = 0;
uint32_t petLastNews = 0;
uint16_t petNews[30];                    // новостей по секундам за полминуты
int petNewsHead = 0;
char petSay[64] = "";
float petLat = 0, petLon = 0;
bool petHasPos = false;

int petLevel(uint32_t xp) { int l = 1; while (xp >= (uint32_t)(l * l * 20)) l++; return l; }
uint32_t petLevelXp(int l) { return (uint32_t)((l - 1) * (l - 1) * 20); }

void petLoad() {
  memset(&pet, 0, sizeof(pet));
  pet.magic = PET_MAGIC;
  strcpy(pet.name, "BIT");
  if (!fsOk) return;
  File f = LittleFS.open("/pet.bin", "r");
  if (!f) return;
  PetSave s;
  if (f.read((uint8_t *)&s, sizeof(s)) == sizeof(s) && s.magic == PET_MAGIC) { pet = s; pet.name[11] = 0; }
  f.close();
}

void petSave() {
  if (!fsOk) return;
  File f = LittleFS.open("/pet.bin", "w");
  if (f) { f.write((const uint8_t *)&pet, sizeof(pet)); f.close(); }
  petSavedAt = millis();
}

void petGain(uint32_t xp) {
  int before = petLevel(pet.xp);
  pet.xp += xp;
  if (petLevel(pet.xp) > before) { petLevelUpAt = millis(); petSave(); }
}

// зовётся из журнала на каждую запись
void petFeed(uint8_t type) {
  uint32_t now = millis();
  switch (type) {
    case 1: pet.nets++; petGain(2); break;          // LT_WIFI
    case 2: pet.bles++; petGain(1); break;          // LT_BLE
    case 3: pet.alerts++; petGain(3); break;        // LT_ALERT: заметил что-то подозрительное
    case 4: pet.sigs++; petGain(1); break;          // LT_SIG
    case 5: pet.bursts++; petGain(2); break;        // LT_SUB
    default: return;
  }
  petLastNews = now;
  petNews[petNewsHead]++;
}

float petDistKm(float la1, float lo1, float la2, float lo2) {
  const float r = 6371.0f, d2r = 0.0174533f;
  float dla = (la2 - la1) * d2r, dlo = (lo2 - lo1) * d2r;
  float a = sinf(dla / 2) * sinf(dla / 2) + cosf(la1 * d2r) * cosf(la2 * d2r) * sinf(dlo / 2) * sinf(dlo / 2);
  return 2 * r * asinf(min(1.0f, sqrtf(a)));
}

int petNewsSum(int sec) {
  int s = 0;
  for (int i = 0; i < sec && i < 30; i++) s += petNews[(petNewsHead - i + 30) % 30];
  return s;
}

int netCountNow();
int bleCountNow();

void petPickLine() {
  char b[64];
  int nn = netCountNow(), bn = bleCountNow();
  switch (petMood) {
    case MOOD_SLEEP: snprintf(b, sizeof(b), "zzz... wake me when the air gets busy"); break;
    case MOOD_SLEEPY: snprintf(b, sizeof(b), "nothing new for a while. take me for a walk?"); break;
    case MOOD_BORED: snprintf(b, sizeof(b), "same %d networks again. let's go somewhere", nn); break;
    case MOOD_CALM: snprintf(b, sizeof(b), "%d networks and %d gadgets around. all quiet", nn, bn); break;
    case MOOD_CURIOUS: snprintf(b, sizeof(b), "listening... %d new things in half a minute", petNewsSum(30)); break;
    case MOOD_HAPPY: snprintf(b, sizeof(b), "ooh, something new! that's %lu networks in total", (unsigned long)pet.nets); break;
    case MOOD_EXCITED: snprintf(b, sizeof(b), "so much going on! %d new right now", petNewsSum(10)); break;
    case MOOD_ALERT: snprintf(b, sizeof(b), "hm: %s", alertNow.text); break;
  }
  if (millis() - petLevelUpAt < 8000) snprintf(b, sizeof(b), "level %d! i've heard %lu things so far", petLevel(pet.xp),
                                                (unsigned long)(pet.nets + pet.bles + pet.bursts + pet.sigs));
  strncpy(petSay, b, sizeof(petSay) - 1);
}

void petTick() {
  uint32_t now = millis();
  if (now - petTickAt < 1000) return;
  petTickAt = now;
  pet.ageSec++;
  petNewsHead = (petNewsHead + 1) % 30;
  petNews[petNewsHead] = 0;

  // километры по GPS: шаги меньше 15 м — дрожание, не считаем
  if (gpsHasFix()) {
    if (!petHasPos) { petLat = gps.lat; petLon = gps.lon; petHasPos = true; }
    float d = petDistKm(petLat, petLon, gps.lat, gps.lon);
    if (d > 0.015f && d < 5) {
      int before = (int)pet.km;
      pet.km += d;
      petLat = gps.lat; petLon = gps.lon;
      if ((int)pet.km > before) petGain(10);
    }
  }

  int m;
  uint32_t quiet = now - petLastNews;
  if (paused) m = MOOD_SLEEP;
  else if (alertNow.count && now < alertNow.until + 20000) m = MOOD_ALERT;
  else if (petNewsSum(10) >= 4) m = MOOD_EXCITED;
  else if (petLastNews && quiet < 30000) m = MOOD_HAPPY;
  else if (petLastNews && quiet > 600000) m = MOOD_SLEEPY;
  else if (petLastNews && quiet > 180000) m = MOOD_BORED;
  else m = (now / 20000) % 3 == 0 ? MOOD_CURIOUS : MOOD_CALM;
  if (m != petMood || now - petMoodAt > 15000 || petMoodWas < 0) {
    if (m != petMood) petMoodWas = petMood;
    petMood = m;
    petMoodAt = now;
    petPickLine();
  }
  if (now - petSavedAt > 120000) petSave();
}
