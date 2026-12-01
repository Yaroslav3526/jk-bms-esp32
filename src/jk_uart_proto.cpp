#include "jk_uart_proto.h"
#include <string.h>

namespace JkUart {

namespace {

const char* const ALARMS[16] = {
    "Low capacity",         "MOSFET overtemperature",      "Charge overvoltage",        "Discharge undervoltage",
    "Battery overtemperature", "Charge overcurrent",       "Discharge overcurrent",     "Cell pressure difference",
    "Battery box overtemperature", "Battery undertemperature", "Cell overvoltage",     "Cell undervoltage",
    "309_A protection",     "309_B protection",            "",                          ""};

uint16_t sum16(const uint8_t* d, size_t n) {
  uint16_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return s;
}

inline uint16_t be16(const uint8_t* p) { return (uint16_t)p[0] << 8 | p[1]; }
inline uint32_t be32(const uint8_t* p) {
  return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// Температура: 0..100 - як є, понад 100 - від'ємна (101 = -1 °C).
float temp(uint16_t v) { return v > 100 ? 100.0f - (float)v : (float)v; }

// Довжина значення регістра (без байта id). 0 - невідомий регістр.
size_t valueLen(uint8_t id, const uint8_t* p, size_t left) {
  switch (id) {
    case 0x79: return left >= 2 ? (size_t)1 + p[1] : 0;  // байт довжини + 3 байти на комірку
    case 0x85: case 0x86: case 0x9D: case 0xA9: case 0xAB: case 0xAC: case 0xAE: case 0xAF:
    case 0xB1: case 0xB3: case 0xB8: case 0xC0:
      return 1;
    case 0x89: case 0xAA: case 0xB5: case 0xB6: case 0xB9: return 4;
    case 0xB4: return 8;
    case 0xB2: return 10;
    case 0xB7: return 15;
    case 0xBA: return 24;
    default:
      if ((id >= 0x80 && id <= 0x84) || id == 0x87 || (id >= 0x8A && id <= 0x8C) || (id >= 0x8E && id <= 0x9C) ||
          (id >= 0x9E && id <= 0xA8) || id == 0xAD || id == 0xB0)
        return 2;
      return 0;
  }
}

void copyAscii(char* dst, size_t dstSize, const uint8_t* src, size_t n) {
  size_t k = 0;
  for (size_t i = 0; i < n && k + 1 < dstSize && src[i]; i++) dst[k++] = (src[i] >= 32 && src[i] < 127) ? (char)src[i] : '?';
  dst[k] = 0;
}

// "H6.X__S6.1.3S__" -> hw "6.X", sw "6.1.3S"
void parseVersion(const uint8_t* p, size_t n, BmsData& d) {
  char s[16];
  copyAscii(s, sizeof(s), p, n < 15 ? n : 15);
  d.hwVer[0] = d.swVer[0] = 0;
  const char* c = s;
  if (*c == 'H') {
    c++;
    size_t k = 0;
    while (*c && *c != '_' && k + 1 < sizeof(d.hwVer)) d.hwVer[k++] = *c++;
    d.hwVer[k] = 0;
    while (*c == '_') c++;
    if (*c == 'S') c++;
  }
  size_t k = 0;
  while (*c && *c != '_' && k + 1 < sizeof(d.swVer)) d.swVer[k++] = *c++;
  d.swVer[k] = 0;
}

}  // namespace

void buildReadAll(uint8_t f[REQ_LEN]) {
  memset(f, 0, REQ_LEN);
  f[0] = 0x4E;  // початок кадру
  f[1] = 0x57;
  f[2] = 0x00;  // довжина = REQ_LEN - 2
  f[3] = 0x14;
  // 4..7 - номер терміналу BMS (0)
  f[8] = 0x06;   // команда: прочитати все
  f[9] = 0x02;   // джерело: модуль GPS
  f[10] = 0x00;  // тип кадру: запит
  f[11] = 0x00;  // регістр: усі
  // 12 - значення, 13..16 - номер запису
  f[17] = 0x68;  // кінець кадру
  uint16_t crc = sum16(f, 18);
  f[20] = crc >> 8;
  f[21] = crc & 0xFF;
}

bool Assembler::push(uint8_t b) {
  if (len_ == 0 && b != 0x4E) return false;
  if (len_ == 1 && b != 0x57) {
    len_ = 0;
    if (b == 0x4E) buf_[len_++] = b;
    return false;
  }
  buf_[len_++] = b;
  if (len_ < 4) return false;
  size_t declared = be16(buf_ + 2);  // довжина кадру без перших двох байтів
  size_t total = declared + 2;
  if (declared < 20 || total > MAX_FRAME) {
    len_ = 0;
    return false;
  }
  if (len_ < total) return false;
  len_ = 0;
  // контрольна сума - 16-бітна сума всіх байтів до неї, у двох останніх байтах кадру
  if (sum16(buf_, declared) != be16(buf_ + declared)) {
    crcErrors++;
    return false;
  }
  frameLen_ = total;
  return true;
}

bool decode(const uint8_t* f, size_t len, BmsData& d) {
  if (len < 20 || f[0] != 0x4E || f[1] != 0x57 || f[8] != 0x06) return false;
  // 11 байтів заголовка; у кінці: номер запису (4), 0x68, контрольна сума (4)
  const uint8_t* p = f + 11;
  const uint8_t* end = f + len - 9;

  bool hasV = false, hasI = false, hasSoc = false;
  uint16_t rawCurrent = 0;
  uint8_t protoVer = 0;
  uint32_t capSetting = 0;

  d.src = IFACE_UART;
  d.proto = PROTO_AUTO;
  d.cellCount = 0;
  for (auto& r : d.cellR) r = 0;
  d.balanceCurrent = 0;
  d.balanceAction = 0;
  d.soh = 0;
  d.heating = d.precharge = false;

  while (p < end) {
    uint8_t id = *p;
    size_t vl = valueLen(id, p, (size_t)(end - p));
    if (vl == 0 || p + 1 + vl > end) break;  // невідомий регістр або обрізаний кадр - далі не читаємо
    const uint8_t* v = p + 1;
    switch (id) {
      case 0x79: {
        uint8_t n = v[0] / 3;
        if (n > BMS_MAX_CELLS) n = BMS_MAX_CELLS;
        for (uint8_t k = 0; k < BMS_MAX_CELLS; k++) d.cellV[k] = 0;
        for (uint8_t k = 0; k < n; k++) {
          uint8_t num = v[1 + 3 * k];  // номер комірки з 1
          float mv = be16(v + 2 + 3 * k) * 0.001f;
          uint8_t idx = (num >= 1 && num <= BMS_MAX_CELLS) ? num - 1 : k;
          d.cellV[idx] = mv;
          if (idx + 1 > d.cellCount) d.cellCount = idx + 1;
        }
        break;
      }
      case 0x80: d.tMos = temp(be16(v)); break;
      case 0x81: d.t1 = temp(be16(v)); break;  // температура в боксі
      case 0x82: d.t2 = temp(be16(v)); break;  // температура батареї
      case 0x83: d.voltage = be16(v) * 0.01f; hasV = true; break;
      case 0x84: rawCurrent = be16(v); hasI = true; break;
      case 0x85: d.soc = v[0] > 100 ? 100 : v[0]; hasSoc = true; break;
      case 0x87: d.cycles = be16(v); break;
      case 0x89: d.cycleCapacity = (float)be32(v); break;
      case 0x8B: d.errors = be16(v); break;
      case 0x8C: {
        uint16_t st = be16(v);
        d.chargeOn = st & 0x01;
        d.dischargeOn = st & 0x02;
        d.balancing = st & 0x04;  // увімкнений балансир (через UART активність балансування не передається)
        break;
      }
      case 0xAA: capSetting = be32(v); break;
      case 0xB5:
        d.mfgDate[0] = '2';
        d.mfgDate[1] = '0';
        copyAscii(d.mfgDate + 2, sizeof(d.mfgDate) - 2, v, 4);
        break;
      case 0xB6: d.runtime = be32(v) * 60; break;  // хвилини
      case 0xB7: parseVersion(v, 15, d); break;
      case 0xC0: protoVer = v[0]; break;
      default: break;
    }
    p += 1 + vl;
  }

  if (hasI) {
    if (protoVer == 0x01) {
      // старший біт 1 - заряд, 0 - розряд; одиниця 10 мА
      float a = (rawCurrent & 0x7FFF) * 0.01f;
      d.current = (rawCurrent & 0x8000) ? a : -a;
    } else {
      // старий формат: 10000 - нуль, більше - розряд, менше - заряд
      d.current = (10000.0f - (float)rawCurrent) * 0.01f;
    }
  }
  d.power = d.voltage * d.current;
  d.capNominal = (float)capSetting;
  d.capRemain = capSetting * d.soc / 100.0f;

  // статистика комірок
  float sum = 0, vmax = -1, vmin = 100;
  uint8_t used = 0, imax = 0, imin = 0;
  for (uint8_t k = 0; k < d.cellCount; k++) {
    float v = d.cellV[k];
    if (v <= 0) continue;
    sum += v;
    used++;
    if (v > vmax) { vmax = v; imax = k + 1; }
    if (v < vmin) { vmin = v; imin = k + 1; }
  }
  d.cellAvg = used ? sum / used : 0;
  d.cellMax = used ? vmax : 0;
  d.cellMin = used ? vmin : 0;
  d.cellDelta = used ? vmax - vmin : 0;
  d.cellMaxIdx = imax;
  d.cellMinIdx = imin;

  strcpy(d.model, "JK BMS");
  d.infoValid = d.swVer[0] != 0;
  return hasV && hasI && hasSoc;
}

const char* alarmName(uint8_t bit) { return bit < 16 ? ALARMS[bit] : ""; }

}  // namespace JkUart
