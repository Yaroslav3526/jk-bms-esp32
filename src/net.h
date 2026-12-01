#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Wi-Fi: клієнт (STA) + відкрита точка доступу з captive portal для першого налаштування.
namespace Net {
void begin();
void loop();
bool apActive();
bool staConnected();
void startScan();
void scanJson(JsonDocument& doc);
void statusJson(JsonObject o);
}
