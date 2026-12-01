#include "stats_core.h"
#include <math.h>
#include <string.h>
#include <time.h>

namespace StatsCore {

uint32_t localDateOf(uint32_t ts) {
  time_t t = ts;
  struct tm tmv;
  localtime_r(&t, &tmv);
  return (uint32_t)(tmv.tm_year + 1900) * 10000 + (tmv.tm_mon + 1) * 100 + tmv.tm_mday;
}

uint32_t localDayStart(uint32_t ts) {
  time_t t = ts;
  struct tm tmv;
  localtime_r(&t, &tmv);
  tmv.tm_hour = tmv.tm_min = tmv.tm_sec = 0;
  tmv.tm_isdst = -1;
  return (uint32_t)mktime(&tmv);
}

void Tracker::init(uint8_t slot, const Params& p, const Calendar& cal, EventFn ev, DayFn day, void* ctx) {
  slot_ = slot;
  p_ = p;
  cal_ = cal;
  if (!cal_.dateOf) cal_.dateOf = localDateOf;
  if (!cal_.dayStart) cal_.dayStart = localDayStart;
  evFn_ = ev;
  dayFn_ = day;
  ctx_ = ctx;
}

void Tracker::startDay(uint32_t date, uint32_t at) {
  memset(&day_, 0, sizeof(day_));
  day_.date = date;
  day_.slot = slot_;
  day_.socMin = 255;
  disSec_ = chgSec_ = idleSec_ = coverSec_ = 0;
  whOutDay_ = whInDay_ = 0;
  if (state_ == ST_DIS) {  // розряд триває через північ - це період і нової доби
    day_.periods = 1;
    disStart_ = at;
  }
}

DayRec Tracker::todayRec() const {
  DayRec r = day_;
  r.whOut = (float)whOutDay_;
  r.whIn = (float)whInDay_;
  r.disSec = (uint32_t)(disSec_ + 0.5);
  r.chgSec = (uint32_t)(chgSec_ + 0.5);
  double cm = coverSec_ / 60.0 + 0.5;
  r.coverMin = cm > 1440 ? 1440 : (uint16_t)cm;
  return r;
}

void Tracker::closeDay(uint32_t boundary) {
  if (state_ == ST_DIS && boundary > disStart_ && boundary - disStart_ > day_.longestSec)
    day_.longestSec = boundary - disStart_;
  DayRec r = todayRec();
  if (dayFn_) dayFn_(ctx_, r);
}

void Tracker::tick(uint32_t ts) {
  uint32_t date = cal_.dateOf(ts);
  if (day_.date == 0) {
    startDay(date, ts);
    return;
  }
  if (date <= day_.date) return;  // та сама доба або годинник відкотився назад
  uint32_t boundary = cal_.dayStart(ts);
  closeDay(boundary);
  startDay(date, boundary);
}

void Tracker::emitEvent(uint32_t at, uint8_t st, float v, float a, uint8_t soc, uint32_t prevSec, uint8_t flags) {
  if (!evFn_) return;
  EventRec e{};
  e.ts = at;
  e.slot = slot_;
  e.state = st;
  e.soc = soc;
  e.flags = flags;
  float cv = v * 100.0f + 0.5f;
  e.cV = cv < 0 ? 0 : cv > 65535 ? 65535 : (uint16_t)cv;
  float da = a * 10.0f;
  da += da < 0 ? -0.5f : 0.5f;
  e.dA = da < -32767 ? -32767 : da > 32767 ? 32767 : (int16_t)da;
  e.prevSec = prevSec;
  evFn_(ctx_, e);
}

void Tracker::transition(uint32_t at, uint32_t now, float v, float a, uint8_t soc) {
  const uint8_t old = state_, neu = pending_;
  const uint32_t dayStart = cal_.dayStart(now);
  const uint32_t atDay = at < dayStart ? dayStart : at;  // для добових сум - не раніше півночі

  // Секунди очікування підтвердження вже пораховані за старим станом - переносимо їх у новий.
  double moved = now > atDay ? (double)(now - atDay) : 0;
  double& from = old == ST_DIS ? disSec_ : old == ST_CHG ? chgSec_ : idleSec_;
  double& to = neu == ST_DIS ? disSec_ : neu == ST_CHG ? chgSec_ : idleSec_;
  if (moved > from) moved = from;
  from -= moved;
  to += moved;

  if (old == ST_DIS && atDay > disStart_ && atDay - disStart_ > day_.longestSec) day_.longestSec = atDay - disStart_;
  if (neu == ST_DIS) {
    day_.periods++;
    disStart_ = atDay;
  }
  uint32_t prevSec = at > stateSince_ ? at - stateSince_ : 0;
  state_ = neu;
  stateSince_ = at;
  pending_ = ST_NONE;
  emitEvent(at, neu, v, a, soc, prevSec, 0);
}

void Tracker::feed(uint32_t ts, uint32_t ms, float volts, float amps, uint8_t soc) {
  tick(ts);

  if (havePrev_) {
    double dt = (uint32_t)(ms - prevMs_) / 1000.0;
    if (dt > 0 && dt <= p_.maxGapSec) {
      double w = volts * amps;
      // у смузі «Спокою» енергію не рахуємо: там переважно шум датчика струму. Поки триває заряд чи
      // розряд, рахуємо до порогу виходу (гістерезис), щоб не губити енергію на малій потужності.
      const bool active = fabs(w) >= p_.idleW || (state_ == ST_DIS && w < -p_.exitW) || (state_ == ST_CHG && w > p_.exitW);
      double wh = (p_.countIdleEnergy || active) ? w * dt / 3600.0 : 0;
      if (wh < 0) {
        whOutDay_ -= wh;
        whOutTotal_ -= wh;
      } else if (wh > 0) {
        whInDay_ += wh;
        whInTotal_ += wh;
      }
      coverSec_ += dt;
      if (state_ == ST_DIS) disSec_ += dt;
      else if (state_ == ST_CHG) chgSec_ += dt;
      else if (state_ == ST_IDLE) idleSec_ += dt;
    }
  }
  havePrev_ = true;
  prevMs_ = ms;

  if (soc < day_.socMin) day_.socMin = soc;
  if (soc > day_.socMax) day_.socMax = soc;

  const float w = volts * amps;
  // кандидат у новий стан з гістерезисом: увійти - за порогом idleW, вийти - лише нижче exitW
  uint8_t cand = w <= -p_.idleW ? ST_DIS : w >= p_.idleW ? ST_CHG : ST_IDLE;
  if (cand == ST_IDLE && ((state_ == ST_DIS && w < -p_.exitW) || (state_ == ST_CHG && w > p_.exitW))) cand = state_;
  if (state_ == ST_NONE) {
    state_ = cand;
    stateSince_ = ts;
    if (cand == ST_DIS) {
      day_.periods++;
      disStart_ = ts;
    }
    emitEvent(ts, cand, volts, amps, soc, 0, EV_INITIAL);
    return;
  }
  if (cand != state_) {
    if (pending_ != cand) {
      pending_ = cand;
      pendingSince_ = ts;
    } else if (ts - pendingSince_ >= p_.confirmSec) {
      transition(pendingSince_, ts, volts, amps, soc);
    }
  } else {
    pending_ = ST_NONE;  // повернулись у поточний стан до підтвердження
  }
}

uint32_t Tracker::longestNow(uint32_t ts) const {
  uint32_t l = day_.longestSec;
  if (state_ == ST_DIS && ts > disStart_ && ts - disStart_ > l) l = ts - disStart_;
  return l;
}

bool Tracker::absorb(const DayRec& d, double outTotal, double inTotal) {
  if (outTotal > 0) whOutTotal_ += outTotal;
  if (inTotal > 0) whInTotal_ += inTotal;
  if (d.date == 0 || d.date != day_.date) return false;
  whOutDay_ += d.whOut;
  whInDay_ += d.whIn;
  disSec_ += d.disSec;
  chgSec_ += d.chgSec;
  coverSec_ += d.coverMin * 60.0;
  day_.periods += d.periods;
  if (d.socMin < day_.socMin) day_.socMin = d.socMin;
  if (d.socMin <= 100 && d.socMax > day_.socMax) day_.socMax = d.socMax;
  if (d.longestSec > day_.longestSec) day_.longestSec = d.longestSec;
  return true;
}

void Tracker::save(Persist& p, uint32_t now) const {
  memset(&p, 0, sizeof(p));
  p.day = todayRec();
  p.whOutTotal = whOutTotal_;
  p.whInTotal = whInTotal_;
  p.disSecF = disSec_;
  p.chgSecF = chgSec_;
  p.coverSecF = coverSec_;
  p.stateSince = stateSince_;
  p.disStart = disStart_;
  p.savedAt = now;
  p.state = state_;
}

void Tracker::restore(const Persist& p, uint32_t now, uint32_t maxAgeSec) {
  whOutTotal_ = p.whOutTotal;
  whInTotal_ = p.whInTotal;
  if (p.state != ST_NONE && now >= p.savedAt && now - p.savedAt <= maxAgeSec) {
    state_ = p.state;
    stateSince_ = p.stateSince;
    disStart_ = p.disStart;
  }
  uint32_t today = cal_.dateOf(now);
  if (p.day.date == today) {
    day_ = p.day;
    disSec_ = p.disSecF;
    chgSec_ = p.chgSecF;
    coverSec_ = p.coverSecF;
    whOutDay_ = p.day.whOut;
    whInDay_ = p.day.whIn;
  } else {
    if (p.day.date != 0 && p.day.date < today && dayFn_) dayFn_(ctx_, p.day);  // пропущена північ
    startDay(today, cal_.dayStart(now));
  }
  havePrev_ = false;
  pending_ = ST_NONE;
}

}  // namespace StatsCore
