#pragma once
#include <Arduino.h>
struct BmsData { bool online = false; uint32_t lastUpdate = 0; float voltage = 0, current = 0; uint8_t soc = 0; };
namespace Jk {
inline bool enabled(uint8_t) { return false; }
inline uint32_t sampleTime(uint8_t) { return 0; }
inline void snapshot(uint8_t, BmsData&) {}
}
