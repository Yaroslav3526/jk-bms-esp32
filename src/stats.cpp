#include "settings.h"
#include "stats.h"
#include <LittleFS.h>
#include <sys/time.h>
#include <time.h>
#include <algorithm>
#include <vector>
#include "config.h"
#include "jk_ble.h"
#include "stats_core.h"

using namespace StatsCore;

namespace {

constexpr uint32_t MAGIC_DAYS = 0x3144574A;    // "JWD1"
constexpr uint32_t MAGIC_EVENTS = 0x3145574A;  // "JWE1"
constexpr uint32_t MAGIC_STATE = 0x3153574A;   // "JWS1"
const char* F_DAYS = "/days.bin";
const char* F_EVENTS = "/events.bin";
const char* F_STATE = "/state.bin";
constexpr uint32_t RESTORE_MAX_AGE_S = 3600;   // старіший збережений стан заряд/розряд не відновлюється

// Кільцевий файл: заголовок + cap записів фіксованого розміру, нові перезаписують найстаріші.
struct RingHdr {
  uint32_t magic;
  uint16_t ver;
  uint16_t rec;
  uint32_t cap;
  uint32_t next;   // куди писати наступний запис
  uint32_t count;  // скільки записів є
  uint32_t rsv[3];
};
struct StateHdr {
  uint32_t magic;
  uint16_t ver;
  uint8_t count;
  uint8_t persistSize;
  uint32_t savedAt;
};

SemaphoreHandle_t mtx = nullptr;
bool fsOk = false;
Tracker trk[BMS_COUNT];
bool restored = false;
Persist saved[BMS_COUNT];
bool haveSaved[BMS_COUNT] = {};
uint32_t lastSample[BMS_COUNT] = {};
std::vector<EventRec> evQ;  // ще не записані у флеш
std::vector<DayRec> dayQ;
uint32_t lastFlush = 0;
bool flushNow = false;
bool browserTime = false;

void lock() { xSemaphoreTake(mtx, portMAX_DELAY); }
void unlock() { xSemaphoreGive(mtx); }

void onEvent(void*, const EventRec& e) {
  if (evQ.size() >= 200) evQ.erase(evQ.begin());
  evQ.push_back(e);
}
void onDay(void*, const DayRec& d) {
  dayQ.push_back(d);
  flushNow = true;  // підсумок доби пишемо одразу
}

bool ringOpen(File& f, const char* path, uint32_t magic, uint16_t rec, uint32_t cap, RingHdr& h, bool create) {
  if (LittleFS.exists(path)) {
    f = LittleFS.open(path, create ? "r+" : "r");
    if (f && f.read((uint8_t*)&h, sizeof(h)) == sizeof(h) && h.magic == magic && h.rec == rec && h.cap == cap &&
        h.next < cap && h.count <= cap)
      return true;
    if (f) f.close();
    if (!create) return false;
  } else if (!create) {
    return false;
  }
  f = LittleFS.open(path, "w+");  // нового формату або пошкоджений - починаємо заново
  if (!f) return false;
  memset(&h, 0, sizeof(h));
  h.magic = magic;
  h.ver = 1;
  h.rec = rec;
  h.cap = cap;
  return f.write((const uint8_t*)&h, sizeof(h)) == sizeof(h);
}

bool ringAppend(const char* path, uint32_t magic, uint16_t rec, uint32_t cap, const void* data, size_t n) {
  File f;
  RingHdr h;
  if (!ringOpen(f, path, magic, rec, cap, h, true)) return false;
  bool ok = true;
  for (size_t i = 0; i < n && ok; i++) {
    ok = f.seek(sizeof(h) + (size_t)h.next * rec) && f.write((const uint8_t*)data + i * rec, rec) == rec;
    if (!ok) break;
    h.next = (h.next + 1) % cap;
    if (h.count < cap) h.count++;
  }
  ok = ok && f.seek(0) && f.write((const uint8_t*)&h, sizeof(h)) == sizeof(h);
  f.close();
  return ok;
}

// Запис k-й від найстарішого (0 .. count-1).
bool ringRead(File& f, const RingHdr& h, uint32_t k, void* out) {
  uint32_t idx = (h.next + h.cap - h.count + k) % h.cap;
  return f.seek(sizeof(RingHdr) + (size_t)idx * h.rec) && f.read((uint8_t*)out, h.rec) == h.rec;
}

// Обсяг кільця змінився (нова прошивка, інша плата): переписати наявні записи у файл нового розміру,
// щоб історія не пропала. Якщо записів більше, ніж влазить, лишаються найновіші.
void ringMigrate(const char* path, uint32_t magic, uint16_t rec, uint32_t cap) {
  if (!LittleFS.exists(path)) return;
  File f = LittleFS.open(path, "r");
  RingHdr h;
  if (!f || f.read((uint8_t*)&h, sizeof(h)) != sizeof(h) || h.magic != magic || h.rec != rec || h.cap == cap ||
      h.cap == 0 || h.next >= h.cap || h.count > h.cap || rec > 64) {
    if (f) f.close();
    return;
  }
  const String tmp = String(path) + ".new";
  File o = LittleFS.open(tmp, "w");
  RingHdr nh = h;
  nh.cap = cap;
  nh.count = h.count < cap ? h.count : cap;
  nh.next = nh.count % cap;
  bool ok = o && o.write((const uint8_t*)&nh, sizeof(nh)) == sizeof(nh);
  uint8_t buf[64];
  for (uint32_t k = h.count - nh.count; ok && k < h.count; k++)
    ok = ringRead(f, h, k, buf) && o.write(buf, rec) == rec;
  f.close();
  if (o) o.close();
  if (ok && LittleFS.remove(path) && LittleFS.rename(tmp, path))
    Serial.printf("[stats] %s: %u -> %u records capacity, %u kept\n", path, (unsigned)h.cap, (unsigned)cap, (unsigned)nh.count);
  else
    LittleFS.remove(tmp);
}

void saveState(uint32_t now) {
  StateHdr sh{MAGIC_STATE, 1, (uint8_t)BMS_COUNT, (uint8_t)sizeof(Persist), now};
  File f = LittleFS.open(F_STATE, "w");
  if (!f) return;
  f.write((const uint8_t*)&sh, sizeof(sh));
  for (uint8_t b = 0; b < BMS_COUNT; b++) {
    Persist p;
    trk[b].save(p, now);
    f.write((const uint8_t*)&p, sizeof(p));
  }
  f.close();
}

void loadState() {
  File f = LittleFS.open(F_STATE, "r");
  if (!f) return;
  StateHdr sh;
  if (f.read((uint8_t*)&sh, sizeof(sh)) == sizeof(sh) && sh.magic == MAGIC_STATE && sh.count == BMS_COUNT &&
      sh.persistSize == sizeof(Persist)) {
    for (uint8_t b = 0; b < BMS_COUNT; b++)
      haveSaved[b] = f.read((uint8_t*)&saved[b], sizeof(Persist)) == sizeof(Persist);
  }
  f.close();
}

void flushLocked(uint32_t now) {
  lastFlush = millis();
  flushNow = false;
  if (!fsOk) return;
  if (!evQ.empty() && ringAppend(F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP, evQ.data(), evQ.size()))
    evQ.clear();
  if (!dayQ.empty() && ringAppend(F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP, dayQ.data(), dayQ.size()))
    dayQ.clear();
  if (restored) saveState(now);
}

// ---------------- Перенесення статистики (копія / відновлення) ----------------
constexpr uint32_t MAGIC_BACKUP = 0x42534B4A;  // "JKSB"
const char* F_IMPORTED = "/imported.txt";      // підписи вже відновлених копій - щоб енергія не задвоїлась
#pragma pack(push, 1)
struct BackupHdr {
  uint32_t magic;
  uint16_t ver;
  uint16_t hdrSize;
  char fw[12];
  char dev[20];
  char board[12];
  uint32_t created;     // коли зроблено копію (unix time) - разом з dev утворює підпис копії
  uint8_t slots;        // скільки батарей у копії
  uint8_t dayRec, evRec, slotRec;
  uint32_t nDays, nEvents;
};
struct BackupSlot {
  DayRec today;         // поточна (незакрита) доба
  double whOutTotal, whInTotal;
};
#pragma pack(pop)

volatile bool restorePending = false, restoreBusy = false, restoreOk = false;
bool sumSameDay = true;  // копія з іншої плати - та сама доба сумується; власна копія плати - лишається один запис
String restoreMsg;
uint32_t restoreSeq = 0;

// Порядок записів у кільцях - за часом: доби за (дата, батарея), переходи за (час, батарея, стан).
int cmpRec(const DayRec& a, const DayRec& b) {
  if (a.date != b.date) return a.date < b.date ? -1 : 1;
  return (int)a.slot - (int)b.slot;
}
int cmpRec(const EventRec& a, const EventRec& b) {
  if (a.ts != b.ts) return a.ts < b.ts ? -1 : 1;
  if (a.slot != b.slot) return (int)a.slot - (int)b.slot;
  return (int)a.state - (int)b.state;
}
// Та сама доба тієї ж батареї в обох джерелах (день, коли плату переставили) - суми додаються.
void combineRec(DayRec& a, const DayRec& b) {
  a.whOut += b.whOut;
  a.whIn += b.whIn;
  a.disSec = std::min<uint32_t>(a.disSec + b.disSec, 86400);
  a.chgSec = std::min<uint32_t>(a.chgSec + b.chgSec, 86400);
  a.coverMin = std::min<uint32_t>(a.coverMin + b.coverMin, 1440);
  a.periods += b.periods;
  if (b.socMin < a.socMin) a.socMin = b.socMin;
  if (b.socMin <= 100 && b.socMax > a.socMax) a.socMax = b.socMax;
  if (b.longestSec > a.longestSec) a.longestSec = b.longestSec;
}
void combineRec(EventRec&, const EventRec&) {}  // однаковий перехід - лишається один

// Злиття наявного кільця з записами копії (файл bf, зсув off, n записів) і extra (після них).
// out == nullptr - лише порахувати; інакше записати, пропустивши перші skip (найстаріші понад обсяг).
template <class T>
uint32_t mergeRun(const char* path, uint32_t magic, uint32_t cap, File& bf, uint32_t off, uint32_t n,
                  const std::vector<T>& extra, File* out, uint32_t skip) {
  File fa;
  RingHdr ha{};
  const bool haveFile = ringOpen(fa, path, magic, sizeof(T), cap, ha, false);
  uint32_t ka = 0, kb = 0, kx = 0, written = 0, total = 0;
  T a{}, b{};
  bool hasA = false, hasB = false;
  auto nextA = [&]() { hasA = haveFile && ka < ha.count && ringRead(fa, ha, ka++, &a); };
  auto nextB = [&]() {
    hasB = false;
    while (kb < n) {  // записи батарей, яких на цій платі немає, пропускаються
      if (!bf.seek(off + (size_t)kb++ * sizeof(T)) || bf.read((uint8_t*)&b, sizeof(T)) != sizeof(T)) { kb = n; break; }
      if (b.slot < BMS_COUNT) { hasB = true; return; }
    }
    if (kx < extra.size()) { b = extra[kx++]; hasB = true; }
  };
  auto emit = [&](const T& r) {
    if (out && total++ >= skip && out->write((const uint8_t*)&r, sizeof(T)) == sizeof(T)) written++;
    if (!out) total++;
    if ((total & 511) == 0) vTaskDelay(1);  // довге злиття не блокує інші задачі
  };
  nextA();
  nextB();
  while (hasA || hasB) {
    const int c = !hasB ? -1 : !hasA ? 1 : cmpRec(a, b);
    if (c < 0) { emit(a); nextA(); }
    else if (c > 0) { emit(b); nextB(); }
    else { if (sumSameDay) combineRec(a, b); emit(a); nextA(); nextB(); }
  }
  if (haveFile) fa.close();
  return out ? written : total;
}

uint32_t ringCount(const char* path, uint32_t magic, uint16_t rec, uint32_t cap) {
  File f;
  RingHdr h;
  if (!ringOpen(f, path, magic, rec, cap, h, false)) return 0;
  f.close();
  return h.count;
}

// 0 - готово (результат у path + ".mrg"), 1 - бракує місця, 2 - помилка запису
template <class T>
int mergeRing(const char* path, uint32_t magic, uint32_t cap, File& bf, uint32_t off, uint32_t n,
              const std::vector<T>& extra, uint32_t& kept) {
  const uint32_t total = mergeRun<T>(path, magic, cap, bf, off, n, extra, nullptr, 0);
  kept = total < cap ? total : cap;
  if (Stats::fsFree() < sizeof(RingHdr) + kept * sizeof(T) + 16384) return 1;  // новий файл пишеться поруч зі старим
  const String tmp = String(path) + ".mrg";
  File o = LittleFS.open(tmp, "w");
  if (!o) return 2;
  RingHdr h{};
  h.magic = magic;
  h.ver = 1;
  h.rec = sizeof(T);
  h.cap = cap;
  h.count = kept;
  h.next = kept % cap;
  bool ok = o.write((const uint8_t*)&h, sizeof(h)) == sizeof(h) &&
            mergeRun<T>(path, magic, cap, bf, off, n, extra, &o, total - kept) == kept;
  o.close();
  if (!ok) LittleFS.remove(tmp);
  return ok ? 0 : 2;  // результат - у path + ".mrg", підміняє swapIn()
}

bool swapIn(const char* path) {
  const String tmp = String(path) + ".mrg";
  return (!LittleFS.exists(path) || LittleFS.remove(path)) && LittleFS.rename(tmp, path);
}

bool alreadyImported(const String& sig) {
  File f = LittleFS.open(F_IMPORTED, "r");
  if (!f) return false;
  bool found = false;
  while (f.available() && !found) found = f.readStringUntil('\n') == sig;
  f.close();
  return found;
}

bool doRestore(String& msg) {
  File bf = LittleFS.open(Stats::RESTORE_TMP, "r");
  BackupHdr hd{};
  if (!bf || bf.read((uint8_t*)&hd, sizeof(hd)) != sizeof(hd) || hd.magic != MAGIC_BACKUP || hd.ver != 1 ||
      hd.hdrSize < sizeof(hd) || hd.dayRec != sizeof(DayRec) || hd.evRec != sizeof(EventRec) ||
      hd.slotRec != sizeof(BackupSlot) || hd.slots == 0 || hd.slots > 8) {
    msg = L("Це не файл копії статистики (*.jkstats) або він іншої версії.",
            "This is not a statistics backup (*.jkstats) or it is of another version.");
    return false;
  }
  const uint32_t offSlots = hd.hdrSize, offDays = offSlots + (uint32_t)hd.slots * sizeof(BackupSlot),
                 offEvents = offDays + hd.nDays * sizeof(DayRec);
  if ((uint32_t)bf.size() != offEvents + hd.nEvents * sizeof(EventRec)) {
    msg = L("Файл копії пошкоджений або завантажився не повністю.", "The backup file is damaged or incomplete.");
    return false;
  }
  char dev[21] = {};
  memcpy(dev, hd.dev, 20);
  const String sig = String(dev) + "@" + String(hd.created);
  if (alreadyImported(sig)) {
    msg = L("Цю копію вже відновлено - повторне відновлення задвоїло б лічильники енергії.",
            "This backup has already been restored - restoring it again would double the energy counters.");
    return false;
  }
  if (!restored) {
    msg = L("Годинник плати ще не встановлено - спробуйте за хвилину.", "The board clock is not set yet - try again in a minute.");
    return false;
  }
  // власна копія цієї ж плати (відновлення після очищення флешу): однакові записи не сумуються, а лічильники
  // енергії додаються, лише якщо зараз вони менші, ніж у копії, - тобто історію справді втрачено
  const bool own = Settings::deviceId() == String(dev);
  sumSameDay = !own;
  const uint32_t now = time(nullptr);
  lock();
  flushLocked(now);  // усе з пам'яті - у файли; далі під час злиття облік стоїть (ця ж задача), пишемо лише ми
  // поточні доби з копії: та сама дата, що тут, - додаються до поточної доби, інша - як закрита доба
  std::vector<BackupSlot> sl(hd.slots);
  std::vector<bool> addTotals(hd.slots, false);
  std::vector<DayRec> extra;
  for (uint8_t s = 0; s < hd.slots; s++) {
    bf.seek(offSlots + s * sizeof(BackupSlot));
    bf.read((uint8_t*)&sl[s], sizeof(BackupSlot));
    sl[s].today.slot = s;
    if (s >= BMS_COUNT) continue;
    addTotals[s] = !own || trk[s].whOutTotal() + trk[s].whInTotal() + 1 < sl[s].whOutTotal + sl[s].whInTotal;
    if (sl[s].today.date && sl[s].today.date != trk[s].todayRec().date) extra.push_back(sl[s].today);
  }
  const uint32_t daysBefore = ringCount(F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP),
                 evBefore = ringCount(F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP);
  unlock();  // злиття - без блокування: сторінки тим часом читають старі файли
  std::sort(extra.begin(), extra.end(), [](const DayRec& a, const DayRec& b) { return cmpRec(a, b) < 0; });
  uint32_t daysKept = 0, evKept = 0;
  std::vector<EventRec> none;
  int rc = mergeRing<DayRec>(F_DAYS, MAGIC_DAYS, STATS_DAYS_CAP, bf, offDays, hd.nDays, extra, daysKept);
  if (rc == 0) rc = mergeRing<EventRec>(F_EVENTS, MAGIC_EVENTS, STATS_EVENTS_CAP, bf, offEvents, hd.nEvents, none, evKept);
  bool ok = rc == 0;
  if (rc == 1) msg = L("Недостатньо місця у флеші для злиття статистики.", "Not enough flash space to merge the statistics.");
  else if (rc) msg = L("Помилка запису у флеш під час злиття.", "Flash write error while merging.");
  double outAdd = 0;
  lock();
  if (ok) {
    ok = swapIn(F_DAYS) && swapIn(F_EVENTS);
    if (!ok) msg = L("Помилка запису у флеш під час злиття.", "Flash write error while merging.");
  }
  LittleFS.remove(String(F_DAYS) + ".mrg");
  LittleFS.remove(String(F_EVENTS) + ".mrg");
  if (ok) {
    for (uint8_t s = 0; s < hd.slots && s < BMS_COUNT; s++) {
      if (!addTotals[s]) continue;
      trk[s].absorb(sl[s].today, sl[s].whOutTotal, sl[s].whInTotal);
      outAdd += sl[s].whOutTotal;
    }
    saveState(now);
    File f = LittleFS.open(F_IMPORTED, "a");
    if (f) { f.print(sig + "\n"); f.close(); }
    char board[13] = {};
    memcpy(board, hd.board, 12);
    const int dAdd = (int)daysKept - (int)daysBefore, eAdd = (int)evKept - (int)evBefore;
    char buf[240];
    snprintf(buf, sizeof(buf),
             L("Відновлено з %s (%s): додано записів діб %d, переходів %d; до лічильника «віддано» додано %.1f кВт·год. "
               "Тепер в історії діб %u, переходів %u.",
               "Restored from %s (%s): %d daily records and %d transitions added; %.1f kWh added to the discharged "
               "counter. History now holds %u days and %u transitions."),
             dev, board, dAdd > 0 ? dAdd : 0, eAdd > 0 ? eAdd : 0, outAdd / 1000.0, (unsigned)daysKept, (unsigned)evKept);
    msg = buf;
  }
  unlock();
  bf.close();
  return ok;
}

uint32_t dateStart(uint32_t date) {
  struct tm t {};
  t.tm_year = date / 10000 - 1900;
  t.tm_mon = date / 100 % 100 - 1;
  t.tm_mday = date % 100;
  t.tm_isdst = -1;
  return (uint32_t)mktime(&t);
}

const char* stName(uint8_t s) {
  return s == ST_DIS ? "dis" : s == ST_CHG ? "chg" : s == ST_IDLE ? "idle" : nullptr;
}

void dayToJson(const DayRec& d, JsonObject o) {
  o["d"] = d.date;
  o["out"] = serialized(String(d.whOut, 1));
  o["in"] = serialized(String(d.whIn, 1));
  o["dis"] = d.disSec;
  o["chg"] = d.chgSec;
  o["per"] = d.periods;
  o["lng"] = d.longestSec;
  if (d.socMin <= 100) {
    o["smin"] = d.socMin;
    o["smax"] = d.socMax;
  }
  o["cov"] = d.coverMin;
}

void eventToJson(const EventRec& e, JsonObject o) {
  o["ts"] = e.ts;
  o["st"] = stName(e.state);
  o["soc"] = e.soc;
  o["v"] = serialized(String(e.cV / 100.0f, 2));
  o["i"] = serialized(String(e.dA / 10.0f, 1));
  o["prev"] = e.prevSec;
  if (e.flags & EV_INITIAL) o["init"] = true;
}

// ---- CSV ----
String dec(double v, int digits) {
  String s(v, (unsigned int)digits);
  s.replace('.', ',');
  return s;
}
String hmm(uint32_t sec) {
  char b[12];
  snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)(sec / 3600), (unsigned long)(sec % 3600 / 60));
  return b;
}
String dayLine(const DayRec& d) {
  char date[16];
  snprintf(date, sizeof(date), "%04lu-%02lu-%02lu", (unsigned long)(d.date / 10000), (unsigned long)(d.date / 100 % 100),
           (unsigned long)(d.date % 100));
  String l = date;
  l += ';' + dec(d.whOut / 1000.0, 3) + ';' + dec(d.whIn / 1000.0, 3) + ';' + hmm(d.disSec) + ';' + hmm(d.chgSec) + ';' +
       String(d.periods) + ';' + hmm(d.longestSec) + ';';
  if (d.socMin <= 100) l += String(d.socMin) + ';' + String(d.socMax);
  else l += ';';
  l += ';' + String(d.coverMin) + "\r\n";
  return l;
}
const char* stCsv(uint8_t s) {  // назва стану для CSV - мовою інтерфейсу
  return s == ST_DIS ? L("Розряд", "Discharge") : s == ST_CHG ? L("Заряд", "Charge") : s == ST_IDLE ? L("Спокій", "Idle") : "";
}

String eventLine(const EventRec& e, uint8_t prev) {
  time_t t = e.ts;
  struct tm m;
  localtime_r(&t, &m);
  char ts[24];
  strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &m);
  String l = ts;
  l += ';';
  l += stCsv(e.state);
  l += ';';
  l += stCsv(prev);
  l += ';';
  l += (prev == ST_CHG && e.state != ST_CHG) ? L("так", "yes") : "";  // момент закінчення заряду
  l += ';' + String(e.soc) + ';' + dec(e.cV / 100.0, 2) + ';' + dec(e.dA / 10.0, 1) + ';' +
       ((e.flags & EV_INITIAL) ? String() : dec(e.prevSec / 60.0, 1)) + "\r\n";
  return l;
}

}  // namespace

namespace Stats {

void begin() {
  setenv("TZ", TZ_INFO, 1);
  tzset();
  mtx = xSemaphoreCreateMutex();
  Params p;
  p.idleW = STATS_IDLE_W;
  p.exitW = STATS_EXIT_W;
  p.confirmSec = STATS_CONFIRM_S;
  p.maxGapSec = STATS_MAX_GAP_S;
  for (uint8_t b = 0; b < BMS_COUNT; b++) trk[b].init(b, p, Calendar{}, onEvent, onDay, nullptr);
  evQ.reserve(32);
  fsOk = LittleFS.begin(true);  // розділ "spiffs"; при першому запуску форматується
  if (fsOk) {
    ringMigrate(F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP);
    ringMigrate(F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP);
    loadState();
  }
  else Serial.println("[stats] LittleFS not mounted - statistics kept in RAM only");
}

bool timeValid() { return time(nullptr) > 1700000000; }

bool setTimeFromBrowser(uint64_t ms) {
  if (timeValid() || ms < 1700000000000ULL) return false;
  struct timeval tv;
  tv.tv_sec = ms / 1000;
  tv.tv_usec = (ms % 1000) * 1000;
  settimeofday(&tv, nullptr);
  browserTime = true;
  Serial.println("[stats] clock set from the browser");
  return true;
}

void timeJson(JsonObject o) {
  bool v = timeValid();
  o["valid"] = v;
  if (!v) return;
  time_t t = time(nullptr);
  struct tm m;
  localtime_r(&t, &m);
  char b[20];
  strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &m);
  o["local"] = b;
  o["ts"] = (uint32_t)t;
  if (browserTime) o["browser"] = true;
}

void loop() {
  if (!timeValid()) return;
  const uint32_t ts = time(nullptr), nowMs = millis();
  lock();
  if (!restored) {
    for (uint8_t b = 0; b < BMS_COUNT; b++)
      if (haveSaved[b]) trk[b].restore(saved[b], ts, RESTORE_MAX_AGE_S);
    restored = true;
  }
  for (uint8_t b = 0; b < BMS_COUNT; b++) {
    uint32_t st = Jk::enabled(b) ? Jk::sampleTime(b) : 0;
    if (st && st != lastSample[b]) {
      lastSample[b] = st;
      BmsData d;
      Jk::snapshot(b, d);
      if (d.online) {
        uint32_t sampleTs = ts - (nowMs - d.lastUpdate) / 1000;
        trk[b].feed(sampleTs, d.lastUpdate, d.voltage, d.current, d.soc);
      } else {
        trk[b].gap();
      }
    } else if (!st || nowMs - lastSample[b] > STATS_MAX_GAP_S * 1000UL) {
      trk[b].gap();
    }
    trk[b].tick(ts);
  }
  if (flushNow || nowMs - lastFlush >= STATS_FLUSH_MS) flushLocked(ts);
  unlock();
  if (restorePending) {  // відновлення копії - тут, а не у веб-задачі: злиття може тривати кілька секунд
    restorePending = false;
    String m;
    restoreOk = fsOk && doRestore(m);
    restoreMsg = m;
    LittleFS.remove(RESTORE_TMP);
    restoreSeq++;
    restoreBusy = false;
  }
}

void flush() {
  if (!mtx) return;
  lock();
  if (restored && timeValid()) flushLocked(time(nullptr));
  unlock();
}

void todayJson(uint8_t b, JsonObject o) {
  if (b >= BMS_COUNT) return;
  lock();
  o["valid"] = restored;
  o["idle_w"] = STATS_IDLE_W;
  o["exit_w"] = STATS_EXIT_W;
  if (restored) {
    uint32_t ts = time(nullptr);
    DayRec r = trk[b].todayRec();
    o["date"] = r.date;
    if (stName(trk[b].state())) {
      o["state"] = stName(trk[b].state());
      o["since"] = trk[b].stateSince();
    }
    o["dis_s"] = r.disSec;
    o["chg_s"] = r.chgSec;
    o["out_wh"] = serialized(String(r.whOut, 1));
    o["in_wh"] = serialized(String(r.whIn, 1));
    o["periods"] = r.periods;
    o["longest_s"] = trk[b].longestNow(ts);
    if (r.socMin <= 100) {
      o["soc_min"] = r.socMin;
      o["soc_max"] = r.socMax;
    }
    o["cover_min"] = r.coverMin;
  }
  unlock();
}

void daysJson(uint8_t b, uint16_t limit, JsonArray arr) {
  lock();
  uint16_t n = 0;
  for (auto it = dayQ.rbegin(); it != dayQ.rend() && n < limit; ++it)
    if (it->slot == b) { dayToJson(*it, arr.add<JsonObject>()); n++; }
  File f;
  RingHdr h;
  if (fsOk && n < limit && ringOpen(f, F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP, h, false)) {
    DayRec d;
    for (uint32_t k = h.count; k-- > 0 && n < limit;)
      if (ringRead(f, h, k, &d) && d.slot == b) { dayToJson(d, arr.add<JsonObject>()); n++; }
    f.close();
  }
  unlock();
}

void eventsJson(uint8_t b, uint32_t date, JsonArray arr) {
  const uint32_t start = dateStart(date);
  // кінець доби - наступна місцева північ (через 26 год і назад до півночі: коректно і в дні переходу на літній час)
  const uint32_t end = localDayStart(start + 26 * 3600);
  std::vector<EventRec> list;
  bool haveCarry = false;
  EventRec carry{};
  lock();
  File f;
  RingHdr h;
  if (fsOk && ringOpen(f, F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP, h, false)) {
    EventRec e;
    // записи йдуть за часом: двійковий пошук першого запису після кінця доби - для старої дати не
    // читаємо весь файл (на ESP32-S3 у ньому до 100 000 переходів)
    uint32_t lo = 0, hi = h.count;
    while (lo < hi) {
      const uint32_t mid = lo + (hi - lo) / 2;
      if (ringRead(f, h, mid, &e) && e.ts < end) lo = mid + 1;
      else hi = mid;
    }
    uint32_t before = 0;  // скільки записів інших батарей переглянуто до початку доби в пошуках стану на 00:00
    for (uint32_t k = lo; k-- > 0;) {
      if (!ringRead(f, h, k, &e)) continue;
      if (e.slot != b) {
        if (e.ts < start && ++before > 5000) break;
        continue;
      }
      if (e.ts >= end) continue;
      if (e.ts >= start) { list.push_back(e); continue; }
      carry = e;  // останній перехід до початку доби - стан, у якому доба почалась
      haveCarry = true;
      break;
    }
    f.close();
  }
  std::reverse(list.begin(), list.end());
  for (auto& e : evQ) {
    if (e.slot != b || e.ts >= end) continue;
    if (e.ts >= start) list.push_back(e);
    else { carry = e; haveCarry = true; }
  }
  unlock();
  if (haveCarry) {
    JsonObject o = arr.add<JsonObject>();
    eventToJson(carry, o);
    o["carry"] = true;  // стан на початок доби
  }
  for (auto& e : list) eventToJson(e, arr.add<JsonObject>());
}

void storageJson(JsonObject o) {
  o["fs"] = fsOk;
  if (!fsOk) return;
  o["used"] = (uint32_t)LittleFS.usedBytes();
  o["total"] = (uint32_t)LittleFS.totalBytes();
  lock();
  File f;
  RingHdr h;
  if (ringOpen(f, F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP, h, false)) { o["days"] = h.count; f.close(); }
  if (ringOpen(f, F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP, h, false)) { o["events"] = h.count; f.close(); }
  o["pending"] = (uint32_t)(evQ.size() + dayQ.size());
  unlock();
}

bool live(uint8_t b, Live& out) {
  if (b >= BMS_COUNT) return false;
  lock();
  out.valid = restored;
  if (restored) {
    out.state = trk[b].state();
    out.whOutToday = trk[b].whOutToday();
    out.whInToday = trk[b].whInToday();
    out.disSecToday = trk[b].disSecToday();
    out.whOutTotal = trk[b].whOutTotal();
    out.whInTotal = trk[b].whInTotal();
  }
  unlock();
  return out.valid;
}

size_t csvChunk(CsvCursor& c, uint8_t* buf, size_t maxLen) {
  size_t n = 0;
  auto put = [&](const String& line) -> bool {
    size_t L = line.length();
    if (n + L <= maxLen) {
      memcpy(buf + n, line.c_str(), L);
      n += L;
      return true;
    }
    // не вміщається - частину зараз, решту наступного разу
    size_t part = maxLen - n;
    memcpy(buf + n, line.c_str(), part);
    n += part;
    c.carryLen = (uint16_t)min(L - part, sizeof(c.carry));
    memcpy(c.carry, line.c_str() + part, c.carryLen);
    c.carryPos = 0;
    return false;
  };
  if (c.carryLen) {
    size_t left = c.carryLen - c.carryPos, k = left < maxLen ? left : maxLen;
    memcpy(buf, c.carry + c.carryPos, k);
    n = k;
    c.carryPos += k;
    if (c.carryPos < c.carryLen) return n;
    c.carryLen = c.carryPos = 0;
  }
  if (c.phase == 0) {
    String head = "\xEF\xBB\xBF";  // BOM, щоб Excel прочитав кирилицю
    head += c.events ? L("Дата і час;Стан;Попередній стан;Кінець заряду;SOC, %;Напруга, В;Струм, А;Попередній стан тривав, хв\r\n",
                         "Date and time;State;Previous state;End of charge;SOC, %;Voltage, V;Current, A;Previous state lasted, min\r\n")
                     : L("Дата;Віддано, кВт·год;Прийнято, кВт·год;Від батареї, год:хв;Заряд, год:хв;"
                         "Періодів розряду;Найдовший розряд, год:хв;SOC мін, %;SOC макс, %;Дані, хв\r\n",
                         "Date;Discharged, kWh;Charged, kWh;On battery, h:mm;Charging, h:mm;"
                         "Discharge periods;Longest discharge, h:mm;SOC min, %;SOC max, %;Data, min\r\n");
    c.phase = 1;
    c.k = 0;
    if (!put(head)) return n;
  }
  lock();
  if (c.phase == 1) {
    File f;
    RingHdr h;
    bool open = fsOk && (c.events ? ringOpen(f, F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP, h, false)
                                  : ringOpen(f, F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP, h, false));
    if (!open) {
      c.phase = 2;
    } else {
      bool room = true;
      while (room && c.k < h.count) {
        if (c.events) {
          EventRec e;
          if (ringRead(f, h, c.k, &e) && e.slot == c.b) {
            room = put(eventLine(e, (e.flags & EV_INITIAL) ? (uint8_t)ST_NONE : c.prev));
            c.prev = e.state;
          }
        } else {
          DayRec d;
          if (ringRead(f, h, c.k, &d) && d.slot == c.b) room = put(dayLine(d));
        }
        c.k++;
        if (n >= maxLen) room = false;
      }
      f.close();
      if (c.k >= h.count) {
        c.phase = 2;
        c.k = 0;
      }
    }
  }
  if (c.phase == 2 && n < maxLen) {
    bool room = true;
    if (c.events) {
      while (room && c.k < evQ.size()) {
        if (evQ[c.k].slot == c.b) {
          room = put(eventLine(evQ[c.k], (evQ[c.k].flags & EV_INITIAL) ? (uint8_t)ST_NONE : c.prev));
          c.prev = evQ[c.k].state;
        }
        c.k++;
      }
      if (c.k >= evQ.size()) c.phase = 3;
    } else {
      while (room && c.k < dayQ.size()) {
        if (dayQ[c.k].slot == c.b) room = put(dayLine(dayQ[c.k]));
        c.k++;
      }
      if (c.k >= dayQ.size()) c.phase = 3;
    }
  }
  unlock();
  return n;
}

const char* RESTORE_TMP = "/restore.tmp";

uint32_t fsFree() { return fsOk ? (uint32_t)(LittleFS.totalBytes() - LittleFS.usedBytes()) : 0; }

void requestRestore() {
  restoreBusy = true;
  restoreMsg = "";
  restorePending = true;
}

bool restoreBusyNow() { return restoreBusy; }

void restoreStatusJson(JsonObject o) {
  o["busy"] = (bool)restoreBusy;
  o["seq"] = restoreSeq;
  if (!restoreBusy && restoreSeq) {
    o["ok"] = (bool)restoreOk;
    o["msg"] = restoreMsg;
  }
}

size_t backupChunk(BackupCursor& c, uint8_t* buf, size_t maxLen) {
  size_t n = 0;
  if (c.phase == 0 && c.headLen == 0) {  // заголовок і батареї - знімок на момент початку
    BackupHdr hd{};
    hd.magic = MAGIC_BACKUP;
    hd.ver = 1;
    hd.hdrSize = sizeof(hd);
    strncpy(hd.fw, FW_VERSION, sizeof(hd.fw));
    strncpy(hd.dev, Settings::deviceId().c_str(), sizeof(hd.dev));
    strncpy(hd.board, BOARD_NAME, sizeof(hd.board));
    hd.created = time(nullptr);
    hd.slots = BMS_COUNT;
    hd.dayRec = sizeof(DayRec);
    hd.evRec = sizeof(EventRec);
    hd.slotRec = sizeof(BackupSlot);
    lock();
    File f;
    RingHdr h;
    if (fsOk && ringOpen(f, F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP, h, false)) {
      c.dNext = h.next; c.dCount = h.count; c.dCap = h.cap; f.close();
    }
    if (fsOk && ringOpen(f, F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP, h, false)) {
      c.eNext = h.next; c.eCount = h.count; c.eCap = h.cap; f.close();
    }
    hd.nDays = c.dCount;
    hd.nEvents = c.eCount;
    memcpy(c.head, &hd, sizeof(hd));
    c.headLen = sizeof(hd);
    for (uint8_t b = 0; b < BMS_COUNT && c.headLen + sizeof(BackupSlot) <= sizeof(c.head); b++) {
      BackupSlot s{};
      if (restored) {
        s.today = trk[b].todayRec();
        s.today.longestSec = trk[b].longestNow(hd.created);
        s.whOutTotal = trk[b].whOutTotal();
        s.whInTotal = trk[b].whInTotal();
      }
      memcpy(c.head + c.headLen, &s, sizeof(s));
      c.headLen += sizeof(s);
    }
    unlock();
  }
  // c.head - заголовок, а далі буфер перенесення запису, що не вмістився в частину відповіді
  // (повернути 0 означало б кінець файлу)
  while (n < maxLen) {
    if (c.headPos < c.headLen) {
      const size_t k = std::min<size_t>(c.headLen - c.headPos, maxLen - n);
      memcpy(buf + n, c.head + c.headPos, k);
      c.headPos += k;
      n += k;
      continue;
    }
    if (c.phase == 0) { c.phase = 1; c.k = 0; }
    if (c.phase > 2) break;
    const bool days = c.phase == 1;
    const uint16_t rec = days ? sizeof(DayRec) : sizeof(EventRec);
    const uint32_t count = days ? c.dCount : c.eCount, cap = days ? c.dCap : c.eCap, next = days ? c.dNext : c.eNext;
    if (c.k >= count) { c.phase++; c.k = 0; continue; }
    lock();
    File f = LittleFS.open(days ? F_DAYS : F_EVENTS, "r");
    while (c.k < count && n < maxLen) {
      const uint32_t idx = (next + cap - count + c.k) % cap;
      uint8_t* dst = maxLen - n >= rec ? buf + n : c.head;  // не вміщається - у буфер перенесення
      if (!f || !f.seek(sizeof(RingHdr) + (size_t)idx * rec) || f.read(dst, rec) != rec) memset(dst, 0, rec);
      c.k++;
      if (dst == c.head) { c.headLen = rec; c.headPos = 0; break; }
      n += rec;
    }
    if (f) f.close();
    unlock();
  }
  return n;
}

}  // namespace Stats
