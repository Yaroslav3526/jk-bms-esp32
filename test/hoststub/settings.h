#pragma once
#include <Arduino.h>
#include "config.h"
struct Config { String hostname = "jkbms"; };
namespace Settings {
extern String g_dev;
inline String deviceId() { return g_dev; }
inline Config& get() { static Config c; return c; }
}
inline const char* L(const char*, const char* en) { return en; }
