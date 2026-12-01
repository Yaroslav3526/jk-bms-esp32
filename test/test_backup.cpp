// Копія статистики й відновлення на іншій платі: справжній stats.cpp з файловою системою в пам'яті.
#include "stats.cpp"  // з build_backup/ (див. run.sh), поруч із заглушками settings.h і jk_ble.h

uint32_t g_millis = 1000;
SerialStub Serial;
int g_lockDepth = 0, g_yields = 0;
LittleFSStub LittleFS;
String Settings::g_dev;

int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

const uint32_t NOW = time(nullptr);
uint32_t dateBack(int k) { return localDateOf(NOW - k * 86400u); }

// нова «плата»: порожній флеш, свій ідентифікатор
void board(const char* dev) {
  LittleFS.files.clear();
  for (auto& t : trk) t = Tracker();
  restored = false;
  for (auto& h : haveSaved) h = false;
  evQ.clear();
  dayQ.clear();
  restoreSeq = 0;
  Settings::g_dev = dev;
  Stats::begin();
  Stats::loop();  // годинник уже валідний - облік стартує
  CHECK(restored);
}

void addDays(int from, int to, uint8_t slots, float out) {  // доби from..to днів тому (від старіших)
  std::vector<DayRec> v;
  for (int k = to; k >= from; k--)
    for (uint8_t s = 0; s < slots; s++) {
      DayRec d{};
      d.date = dateBack(k); d.slot = s; d.socMin = 30; d.socMax = 90;
      d.whOut = out; d.whIn = out / 2; d.disSec = 3600; d.chgSec = 1800; d.periods = 1; d.coverMin = 600; d.longestSec = 3000;
      v.push_back(d);
    }
  ringAppend(F_DAYS, MAGIC_DAYS, sizeof(DayRec), STATS_DAYS_CAP, v.data(), v.size());
}
void addEvents(uint32_t t0, int n) {
  std::vector<EventRec> v;
  for (int i = 0; i < n; i++) {
    EventRec e{};
    e.ts = t0 + i * 60; e.slot = i % 2; e.state = 1 + i % 3; e.soc = 50; e.cV = 5200; e.prevSec = 60;
    v.push_back(e);
  }
  ringAppend(F_EVENTS, MAGIC_EVENTS, sizeof(EventRec), STATS_EVENTS_CAP, v.data(), v.size());
}
// розряд ~1 кВт протягом secs секунд, щоб у поточної доби й лічильників були значення
void discharge(uint8_t b, uint32_t secs) {
  uint32_t ts = NOW - secs;
  for (uint32_t i = 0; i < secs; i++, ts++) { trk[b].feed(ts, g_millis, 52.0f, -20.0f, 60); g_millis += 1000; }
}

std::vector<uint8_t> backup(size_t chunk) {
  Stats::flush();
  Stats::BackupCursor c;
  std::vector<uint8_t> out;
  std::vector<uint8_t> buf(chunk);
  for (int guard = 0; guard < 1000000; guard++) {
    size_t n = Stats::backupChunk(c, buf.data(), chunk);
    if (!n) break;
    CHECK(n <= chunk);
    out.insert(out.end(), buf.begin(), buf.begin() + n);
  }
  CHECK(g_lockDepth == 0);
  return out;
}

bool restore(const std::vector<uint8_t>& bytes, std::string& msg) {
  File f = LittleFS.open(Stats::RESTORE_TMP, "w");
  f.write(bytes.data(), bytes.size());
  f.close();
  Stats::requestRestore();
  CHECK(Stats::restoreBusyNow());
  Stats::loop();
  CHECK(!Stats::restoreBusyNow() && g_lockDepth == 0);
  CHECK(!LittleFS.exists(Stats::RESTORE_TMP) && !LittleFS.exists("/days.bin.mrg") && !LittleFS.exists("/events.bin.mrg"));
  msg = restoreMsg;
  printf("  -> %s %s\n", restoreOk ? "OK" : "ERR", restoreMsg.c_str());
  return restoreOk;
}

template <class T> std::vector<T> ring(const char* path, uint32_t magic, uint32_t cap) {
  std::vector<T> v;
  File f;
  RingHdr h;
  if (!ringOpen(f, path, magic, sizeof(T), cap, h, false)) return v;
  T r;
  for (uint32_t k = 0; k < h.count; k++) if (ringRead(f, h, k, &r)) v.push_back(r);
  f.close();
  return v;
}
std::vector<DayRec> days() { return ring<DayRec>(F_DAYS, MAGIC_DAYS, STATS_DAYS_CAP); }
std::vector<EventRec> events() { return ring<EventRec>(F_EVENTS, MAGIC_EVENTS, STATS_EVENTS_CAP); }
bool sortedDays(const std::vector<DayRec>& v) {
  for (size_t i = 1; i < v.size(); i++) if (cmpRec(v[i - 1], v[i]) >= 0) return false;
  return true;
}
bool sortedEvents(const std::vector<EventRec>& v) {
  for (size_t i = 1; i < v.size(); i++) if (cmpRec(v[i - 1], v[i]) >= 0) return false;
  return true;
}
const DayRec* find(const std::vector<DayRec>& v, uint32_t date, uint8_t slot) {
  for (auto& d : v) if (d.date == date && d.slot == slot) return &d;
  return nullptr;
}
BackupHdr& hdrOf(std::vector<uint8_t>& b) { return *(BackupHdr*)b.data(); }
BackupSlot& slotOf(std::vector<uint8_t>& b, int s) { return *(BackupSlot*)(b.data() + sizeof(BackupHdr) + s * sizeof(BackupSlot)); }

int main() {
  printf("caps: days %u, events %u\n", (unsigned)STATS_DAYS_CAP, (unsigned)STATS_EVENTS_CAP);

  // ---- плата A (як ESP32-C3): 100 діб × 2 батареї, 1400 переходів, поточна доба ----
  board("jkbms_aaaaaa");
  addDays(2, 101, 2, 1000);
  const uint32_t evA0 = NOW - 30 * 86400;
  addEvents(evA0, 1400);
  discharge(0, 600);
  discharge(1, 300);
  const double aOut0 = trk[0].whOutTotal(), aOut1 = trk[1].whOutTotal();
  const DayRec aToday0 = trk[0].todayRec();
  CHECK(aOut0 > 100 && aToday0.whOut > 100);

  const size_t nEvA = 1400 + evQ.size();  // плюс переходи, які щойно записав облік (початкові стани)
  std::vector<uint8_t> bA = backup(37), bA2 = backup(4096), bA3 = backup(sizeof(DayRec) * 3 + 5);
  const size_t expect = sizeof(BackupHdr) + BMS_COUNT * sizeof(BackupSlot) + 200 * sizeof(DayRec) + nEvA * sizeof(EventRec);
  CHECK(bA.size() == expect && bA2.size() == expect && bA3.size() == expect);
  hdrOf(bA2).created = hdrOf(bA3).created = hdrOf(bA).created;
  CHECK(bA == bA2 && bA == bA3);  // однаковий результат за будь-якого розміру частин
  CHECK(hdrOf(bA).nDays == 200 && hdrOf(bA).nEvents == nEvA && !strcmp(hdrOf(bA).board, BOARD_NAME));
  CHECK(fabs(slotOf(bA, 0).whOutTotal - aOut0) < 0.01 && slotOf(bA, 0).today.date == dateBack(0));

  // ---- сценарій 1: копію зроблено вчора (поточна доба копії - вчорашня), відновлення на плату B ----
  printf("scenario 1: backup from yesterday onto another board\n");
  std::vector<uint8_t> b1 = bA;
  slotOf(b1, 0).today.date = slotOf(b1, 1).today.date = dateBack(1);
  hdrOf(b1).created -= 86400;
  board("jkbms_bbbbbb");
  addDays(1, 10, 1, 200);                 // B вже має 10 діб батареї 1, вчорашня - спільна з копією
  addEvents(NOW - 5 * 86400, 200);        // і 200 новіших переходів
  discharge(0, 120);
  const size_t nEvB = 200 + evQ.size();
  const double bOut0 = trk[0].whOutTotal();
  const DayRec bToday0 = trk[0].todayRec();
  std::string m;
  CHECK(restore(b1, m));
  auto d1 = days();
  auto e1 = events();
  // A: 200 записів (дні 2..101) + 2 вчорашні з копії; B: 10 записів, вчорашній батареї 1 збігається
  CHECK(d1.size() == 200 + 2 + 10 - 10 && sortedDays(d1));  // усі 10 діб B збігаються з днями копії
  const DayRec* y0 = find(d1, dateBack(1), 0);
  CHECK(y0 && fabs(y0->whOut - (200 + aToday0.whOut)) < 0.5);  // спільна доба - сума обох плат
  const DayRec* y1 = find(d1, dateBack(1), 1);
  CHECK(y1 && y1->periods >= 1);
  const DayRec* o5 = find(d1, dateBack(5), 0);
  CHECK(o5 && fabs(o5->whOut - 1200) < 0.5);  // день 5: A 1000 + B 200
  CHECK(e1.size() == std::min<size_t>(STATS_EVENTS_CAP, nEvA + nEvB) && sortedEvents(e1));
  if (nEvA + nEvB > STATS_EVENTS_CAP) CHECK(e1.front().ts == evA0 + (nEvA + nEvB - STATS_EVENTS_CAP) * 60);
  CHECK(fabs(trk[0].whOutTotal() - (bOut0 + aOut0)) < 0.01 && fabs(trk[1].whOutTotal() - aOut1) < 0.01);
  CHECK(fabs(trk[0].todayRec().whOut - bToday0.whOut) < 0.01);  // поточна доба B не чіпається
  CHECK(LittleFS.exists("/imported.txt"));
  // повторно та сама копія - відмова, нічого не змінюється
  CHECK(!restore(b1, m) && m.find("already") != std::string::npos);
  CHECK(days().size() == d1.size() && fabs(trk[0].whOutTotal() - (bOut0 + aOut0)) < 0.01);
  // стан після перезавантаження: лічильники збережені у state.bin
  {
    loadState();
    CHECK(haveSaved[0] && fabs(saved[0].whOutTotal - (bOut0 + aOut0)) < 0.01);
  }

  // ---- сценарій 2: копія тієї ж доби - сумується в поточну добу ----
  printf("scenario 2: same-day backup onto another board\n");
  board("jkbms_cccccc");
  discharge(0, 200);
  const size_t nEvC = nEvA + evQ.size();
  const DayRec cToday0 = trk[0].todayRec();
  const double cOut0 = trk[0].whOutTotal();
  CHECK(restore(bA, m));
  CHECK(days().size() == 200 && events().size() == nEvC && sortedEvents(events()));
  CHECK(fabs(trk[0].todayRec().whOut - (cToday0.whOut + aToday0.whOut)) < 0.5);
  CHECK(trk[0].todayRec().disSec >= cToday0.disSec + aToday0.disSec - 1);
  CHECK(fabs(trk[0].whOutTotal() - (cOut0 + aOut0)) < 0.01);

  // ---- сценарій 3: власна копія на ту саму плату без втрати даних - нічого не задвоюється ----
  printf("scenario 3: own backup restored onto the same board\n");
  std::vector<uint8_t> bC = backup(1024);
  const double cTot = trk[0].whOutTotal();
  const float cTodayOut = trk[0].todayRec().whOut;
  CHECK(restore(bC, m));
  CHECK(days().size() == 200 && events().size() == nEvC);
  auto d3 = days();
  const DayRec* c5 = find(d3, dateBack(5), 0);
  CHECK(c5 && fabs(c5->whOut - 1000) < 0.5);  // не 2000
  CHECK(fabs(trk[0].whOutTotal() - cTot) < 0.01 && fabs(trk[0].todayRec().whOut - cTodayOut) < 0.01);

  // ---- сценарій 4: власна копія після очищення флешу - історія і лічильники повертаються ----
  printf("scenario 4: own backup after the flash was erased\n");
  board("jkbms_cccccc");
  CHECK(days().empty());
  CHECK(restore(bC, m));
  CHECK(days().size() == 200 && events().size() == nEvC);
  CHECK(fabs(trk[0].whOutTotal() - cTot) < 0.01);

  // ---- пошкоджені файли ----
  printf("damaged files\n");
  board("jkbms_dddddd");
  std::vector<uint8_t> cut(bA.begin(), bA.end() - 7);
  CHECK(!restore(cut, m) && m.find("incomplete") != std::string::npos);
  std::vector<uint8_t> junk(500, 0x41);
  CHECK(!restore(junk, m) && m.find("not a statistics backup") != std::string::npos);
  CHECK(days().empty() && events().empty());

  // ---- бракує місця: злиття не починається, старі файли цілі ----
  printf("not enough space\n");
  board("jkbms_eeeeee");
  addDays(1, 3, 2, 100);
  LittleFS.total = LittleFS.usedBytes() + bA.size() + 20000;
  CHECK(!restore(bA, m) && m.find("space") != std::string::npos);
  CHECK(days().size() == 6);
  LittleFS.total = 4 * 1024 * 1024;

  printf("yields during merge: %d\n", g_yields);
  printf(fails ? "%d FAILED\n" : "all backup tests passed\n", fails);
  return fails != 0;
}
