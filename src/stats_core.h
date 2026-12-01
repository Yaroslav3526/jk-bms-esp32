#pragma once
// Облік однієї батареї: стан заряд/розряд за напрямком струму, енергія й час за добу.
// Без залежностей від Arduino і файлової системи - тестується на комп'ютері.
#include <stddef.h>
#include <stdint.h>

namespace StatsCore {

enum : uint8_t { ST_NONE = 0, ST_CHG = 1, ST_DIS = 2, ST_IDLE = 3 };
enum : uint8_t { EV_INITIAL = 0x01 };  // перший відомий стан після запуску обліку

#pragma pack(push, 1)
// Перехід заряд/розряд (16 байт у файлі).
struct EventRec {
  uint32_t ts;        // момент початку нового стану (unix time)
  uint8_t slot;       // номер батареї з 0
  uint8_t state;      // ST_CHG / ST_DIS / ST_IDLE
  uint8_t soc;
  uint8_t flags;      // EV_INITIAL
  uint16_t cV;        // напруга, 0.01 В
  int16_t dA;         // струм, 0.1 А
  uint32_t prevSec;   // скільки тривав попередній стан
};

// Підсумок доби (32 байти у файлі).
struct DayRec {
  uint32_t date;      // YYYYMMDD за місцевим часом
  uint8_t slot;
  uint8_t socMin, socMax;
  uint8_t flags;
  float whOut;        // віддано з батареї, Вт·год
  float whIn;         // прийнято батареєю, Вт·год
  uint32_t disSec;    // час у стані «Розряд» (робота від батареї)
  uint32_t chgSec;    // час у стані «Заряд»
  uint16_t periods;   // скільки періодів розряду почалося (або тривало) за добу
  uint16_t coverMin;  // скільки хвилин доби були дані від BMS
  uint32_t longestSec;  // найдовший період розряду в межах доби
};
#pragma pack(pop)
static_assert(sizeof(EventRec) == 16, "EventRec");
static_assert(sizeof(DayRec) == 32, "DayRec");

struct Params {
  // Гістерезис: «Заряд» / «Розряд» починається, коли |потужність| перевищує idleW, а закінчується, лише коли
  // вона опуститься до exitW і нижче. Потужність, що коливається біля 20 Вт, не перемикає стан туди-сюди.
  float idleW = 20.0f;            // поріг входу: >= +idleW - «Заряд», <= -idleW - «Розряд», інакше «Спокій»
  float exitW = 10.0f;            // поріг виходу: стан тримається, поки |потужність| > exitW у тому ж напрямку
  bool countIdleEnergy = false;   // рахувати енергію і в межах «Спокою» (за замовчуванням ні - шум датчика струму)
  uint32_t confirmSec = 30;
  uint32_t maxGapSec = 60;
};

// Місцева дата YYYYMMDD і початок доби (через localtime_r/mktime з часовим поясом TZ).
uint32_t localDateOf(uint32_t ts);
uint32_t localDayStart(uint32_t ts);

// Функції календаря; nullptr - localDateOf/localDayStart.
struct Calendar {
  uint32_t (*dateOf)(uint32_t ts);     // -> YYYYMMDD
  uint32_t (*dayStart)(uint32_t ts);   // -> unix time місцевої півночі цієї доби
};

// Стан, який зберігається у флеші, щоб облік пережив перезавантаження.
#pragma pack(push, 1)
struct Persist {
  DayRec day;
  double whOutTotal, whInTotal;
  double disSecF, chgSecF, coverSecF;  // точні накопичувачі поточної доби
  uint32_t stateSince, disStart, savedAt;
  uint8_t state;
  uint8_t pad[3];
};
#pragma pack(pop)

class Tracker {
 public:
  using EventFn = void (*)(void* ctx, const EventRec&);
  using DayFn = void (*)(void* ctx, const DayRec&);

  void init(uint8_t slot, const Params& p, const Calendar& cal, EventFn ev, DayFn day, void* ctx);

  // Новий кадр від BMS. ts - unix time (с), ms - millis() для точного dt.
  void feed(uint32_t ts, uint32_t ms, float volts, float amps, uint8_t soc);
  // Викликати періодично: закриває добу, навіть якщо BMS мовчить.
  void tick(uint32_t ts);
  // Дані перервались (BMS відключилась) - наступний кадр не інтегрується.
  void gap() { havePrev_ = false; pending_ = ST_NONE; }

  void save(Persist& p, uint32_t now) const;
  // Відновлення після перезавантаження. Поточна доба продовжується, якщо збігається дата;
  // інакше збережена доба закривається. Стан відновлюється, якщо збереження не старше maxAgeSec.
  void restore(const Persist& p, uint32_t now, uint32_t maxAgeSec);
  // Перенесення статистики з іншої плати: додати її лічильники енергії за весь час, а якщо її поточна
  // доба - та сама, що тут, то й суми цієї доби. Повертає true, якщо доба d врахована в поточній.
  bool absorb(const DayRec& d, double whOutTotal, double whInTotal);

  // Поточні значення (для сторінки і MQTT).
  uint8_t state() const { return state_; }
  uint32_t stateSince() const { return stateSince_; }
  DayRec todayRec() const;  // поточна доба з актуальними сумами
  float whOutToday() const { return (float)whOutDay_; }
  float whInToday() const { return (float)whInDay_; }
  uint8_t pending() const { return pending_; }
  uint32_t disSecToday() const { return (uint32_t)(disSec_ + 0.5); }
  uint32_t chgSecToday() const { return (uint32_t)(chgSec_ + 0.5); }
  uint32_t longestNow(uint32_t ts) const;  // з урахуванням поточного періоду розряду
  double whOutTotal() const { return whOutTotal_; }
  double whInTotal() const { return whInTotal_; }

 private:
  void startDay(uint32_t date, uint32_t at);
  void closeDay(uint32_t boundary);
  void transition(uint32_t at, uint32_t now, float v, float a, uint8_t soc);
  void emitEvent(uint32_t at, uint8_t st, float v, float a, uint8_t soc, uint32_t prevSec, uint8_t flags);

  uint8_t slot_ = 0;
  Params p_;
  Calendar cal_{};
  EventFn evFn_ = nullptr;
  DayFn dayFn_ = nullptr;
  void* ctx_ = nullptr;

  DayRec day_{};
  double disSec_ = 0, chgSec_ = 0, idleSec_ = 0, coverSec_ = 0;
  double whOutDay_ = 0, whInDay_ = 0;
  double whOutTotal_ = 0, whInTotal_ = 0;
  uint8_t state_ = ST_NONE;
  uint32_t stateSince_ = 0;
  uint32_t disStart_ = 0;
  uint8_t pending_ = ST_NONE;
  uint32_t pendingSince_ = 0;
  bool havePrev_ = false;
  uint32_t prevMs_ = 0;
};

}  // namespace StatsCore
