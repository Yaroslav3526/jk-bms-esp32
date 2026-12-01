// Тест обліку: три стани (заряд / спокій / розряд) за потужністю - вхід за 20 Вт, вихід нижче 10 Вт
// (гістерезис), момент закінчення заряду, енергія, межа доби, відновлення після перезавантаження.
#include "stats_core.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>
using namespace StatsCore;
int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
std::vector<EventRec> evs;
std::vector<DayRec> days;
void onEv(void*, const EventRec& e) { evs.push_back(e); }
void onDay(void*, const DayRec& d) { days.push_back(d); }
static const char* st(uint8_t s) { return s == ST_DIS ? "DIS" : s == ST_CHG ? "CHG" : s == ST_IDLE ? "IDLE" : "-"; }
static void hm(uint32_t ts, char* b) { time_t t = ts; struct tm m; localtime_r(&t, &m); strftime(b, 32, "%m-%d %H:%M:%S", &m); }

uint32_t now, ms;
// secs секунд з потужністю watts при напрузі 52 В (струм = watts / 52)
void run(Tracker& t, uint32_t secs, float watts, uint8_t soc) {
  for (uint32_t k = 0; k < secs; k++) { t.feed(now, ms, 52.0f, watts / 52.0f, soc); now++; ms += 1000; }
}

int main() {
  setenv("TZ", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1);
  tzset();
  struct tm s{};
  s.tm_year = 2026 - 1900; s.tm_mon = 9; s.tm_mday = 18; s.tm_hour = 12; s.tm_isdst = -1;
  const uint32_t T0 = mktime(&s);
  now = T0; ms = 1000;
  Tracker t;
  Params p;  // idleW = 20, exitW = 10, confirm 30 с
  t.init(0, p, Calendar{}, onEv, onDay, nullptr);

  run(t, 3600, 520, 80);     // 12:00-13:00 заряд 520 Вт
  run(t, 600, 30, 98);       // кінець заряду: потужність спадає, але ще > 20 Вт - заряд триває
  run(t, 25, 5, 99);         // короткий провал нижче 10 Вт (25 с < 30 с) - не кінець заряду
  run(t, 300, 15, 99);       // 15 Вт: нижче порогу входу, але вище порогу виходу - заряд триває (гістерезис)
  const uint32_t chargeEnd = now;
  run(t, 1200, 10, 100);     // <= 10 Вт - спокій; кінець заряду має бути рівно chargeEnd
  const uint32_t disFrom = now;
  run(t, 7200, -1040, 60);   // розряд 1040 Вт, 2 год
  run(t, 20, 5, 60);         // короткий провал у спокій - не перехід
  run(t, 1800, -1040, 50);
  // мала потужність біля межі 20 Вт (паралельні батареї ділять навантаження): -15...-25 Вт
  // 10 хвилин - без гістерезису це було б кілька переходів «розряд / спокій», з ним - жодного
  for (int k = 0; k < 10; k++) { run(t, 40, -15, 50); run(t, 20, -25, 50); }

  for (auto& e : evs) {
    char b[32]; hm(e.ts, b);
    printf("  %s %-4s soc=%3u %.2fV %6.1fA prev=%us%s\n", b, st(e.state), e.soc, e.cV / 100.0, e.dA / 10.0, e.prevSec,
           (e.flags & EV_INITIAL) ? " (start)" : "");
  }
  CHECK(evs.size() == 3);
  if (evs.size() == 3) {
    CHECK(evs[0].state == ST_CHG && (evs[0].flags & EV_INITIAL) && evs[0].ts == T0);
    CHECK(evs[1].state == ST_IDLE && evs[1].ts == chargeEnd);            // момент закінчення заряду
    CHECK(evs[1].prevSec == chargeEnd - T0);                             // скільки тривав заряд
    CHECK(evs[1].soc == 100);
    CHECK(evs[2].state == ST_DIS && evs[2].ts == disFrom && evs[2].prevSec == disFrom - chargeEnd);
  }
  DayRec r = t.todayRec();
  printf("dis=%u chg=%u out=%.1f in=%.1f periods=%u\n", r.disSec, r.chgSec, r.whOut, r.whIn, r.periods);
  CHECK(std::fabs(r.chgSec - (3600.0 + 600 + 25 + 300)) <= 2);
  CHECK(std::fabs(r.disSec - (7200.0 + 20 + 1800 + 600)) <= 2);
  // енергія: у спокої (<= 10 Вт після заряду, 5 Вт-провали) не рахується; 15 Вт під час заряду і
  // -15...-25 Вт під час розряду рахуються (стан ще триває)
  CHECK(std::fabs(r.whIn - (520.0 * 3600 + 30 * 600 + 15 * 300) / 3600.0) < 0.5);
  CHECK(std::fabs(r.whOut - (1040.0 * (7200 + 1800) + 10 * (15.0 * 40 + 25.0 * 20)) / 3600.0) < 0.5);
  CHECK(r.periods == 1);

  // заряд, що одразу переходить у розряд, - теж кінець заряду
  run(t, 600, 300, 55);
  const uint32_t end2 = now;
  run(t, 300, -500, 55);
  CHECK(evs.size() == 5 && evs[3].state == ST_CHG && evs[4].state == ST_DIS && evs[4].ts == end2);

  // збереження / відновлення
  Persist ps;
  t.save(ps, now);
  Tracker t2;
  t2.init(0, p, Calendar{}, onEv, onDay, nullptr);
  t2.restore(ps, now + 60, 3600);
  CHECK(t2.state() == ST_DIS && t2.disSecToday() == t.disSecToday());
  now += 60; ms += 60000;

  // спокій через північ: доба закривається, стан зберігається
  run(t2, 3600, 0, 50);
  struct tm m; time_t tt = now; localtime_r(&tt, &m);
  uint32_t toMidnight = (24 - m.tm_hour) * 3600 - m.tm_min * 60 - m.tm_sec;
  run(t2, toMidnight + 600, 0, 50);
  CHECK(days.size() == 1 && days[0].date == 20261018);
  CHECK(t2.todayRec().date == 20261019 && t2.state() == ST_IDLE && t2.todayRec().periods == 0);
  if (!days.empty())
    printf("day %u: out=%.1f in=%.1f dis=%u chg=%u periods=%u cover=%u\n", days[0].date, days[0].whOut, days[0].whIn,
           days[0].disSec, days[0].chgSec, days[0].periods, days[0].coverMin);

  // перенесення з іншої плати: та сама доба сумується, лічильники за весь час додаються
  {
    const double o0 = t2.whOutTotal(), i0 = t2.whInTotal();
    DayRec r = t2.todayRec(), d{};
    d.date = r.date; d.slot = 0; d.socMin = 20; d.socMax = 90;
    d.whOut = 1000; d.whIn = 500; d.disSec = 3600; d.chgSec = 1800; d.periods = 2; d.coverMin = 120; d.longestSec = 3000;
    CHECK(t2.absorb(d, 5000, 4000));
    DayRec a = t2.todayRec();
    CHECK(fabs(t2.whOutTotal() - o0 - 5000) < 0.01 && fabs(t2.whInTotal() - i0 - 4000) < 0.01);
    CHECK(fabs(a.whOut - r.whOut - 1000) < 0.1 && fabs(a.whIn - r.whIn - 500) < 0.1);
    CHECK(a.disSec == r.disSec + 3600 && a.chgSec == r.chgSec + 1800 && a.periods == r.periods + 2);
    CHECK(a.coverMin == (r.coverMin + 120 > 1440 ? 1440 : r.coverMin + 120));
    CHECK(a.socMin == 20 && a.socMax == 90 && a.longestSec >= 3000);
    DayRec old = d; old.date = d.date - 1;  // інша доба - лише лічильники за весь час
    CHECK(!t2.absorb(old, 100, 0));
    CHECK(fabs(t2.whOutTotal() - o0 - 5100) < 0.01 && t2.todayRec().whOut == a.whOut);
  }

  printf(fails ? "%d FAILED\n" : "all stats tests passed\n", fails);
  return fails != 0;
}
