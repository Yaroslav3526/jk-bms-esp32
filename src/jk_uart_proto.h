#pragma once
// Протокол порту GPS (UART-TTL) JK BMS: кадри "4E 57", команда 0x06 "прочитати все".
// Розкладка за docs/protocol-design-uart-ttl-gps-port.md і компонентами jk_modbus/jk_bms
// проєкту syssi/esphome-jk-bms. Без залежностей від Arduino - тестується на комп'ютері.
#include <stddef.h>
#include <stdint.h>
#include "bms_data.h"

namespace JkUart {

constexpr size_t REQ_LEN = 22;
constexpr size_t MAX_FRAME = 512;

// Запит "прочитати все" від імені модуля GPS.
void buildReadAll(uint8_t out[REQ_LEN]);

// Збирає кадр із потоку байтів. push() повертає true, коли кадр повний і контрольна сума збігається.
class Assembler {
 public:
  bool push(uint8_t b);
  void reset() { len_ = 0; }
  const uint8_t* frame() const { return buf_; }
  size_t length() const { return frameLen_; }
  uint32_t crcErrors = 0;

 private:
  uint8_t buf_[MAX_FRAME];
  size_t len_ = 0;
  size_t frameLen_ = 0;
};

// Розбирає відповідь на "прочитати все" у BmsData (src = IFACE_UART). Поля, яких у протоколі немає
// (опори дротів, струм балансування, SOH, підігрів, передзаряд), обнуляються.
// Повертає false, якщо в кадрі немає напруги, струму або SOC.
bool decode(const uint8_t* f, size_t len, BmsData& d);

// Назви бітів тривог регістра 0x8B (англійською, для MQTT).
const char* alarmName(uint8_t bit);

}  // namespace JkUart
