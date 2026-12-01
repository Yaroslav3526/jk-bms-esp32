// JK BMS (BLE) -> веб-інтерфейс + MQTT / Home Assistant
// ESP32-C3, PlatformIO + Arduino

#include <Arduino.h>
#include "config.h"
#include "jk_ble.h"
#include "mqtt.h"
#include "net.h"
#include "settings.h"
#include "stats.h"
#include "web.h"

static uint32_t btnDownAt = 0;

static void handleButton() {
  if (digitalRead(PIN_BOOT_BUTTON) == LOW) {
    if (!btnDownAt) btnDownAt = millis();
    if (millis() - btnDownAt > 5000) {
      Serial.println("[sys] BOOT held 5 s: clearing Wi-Fi settings");
      Settings::clearWifi();
      Stats::flush();
      delay(200);
      ESP.restart();
    }
  } else {
    btnDownAt = 0;
  }
}

// Індикація: точка доступу - часте блимання, не всі BMS на зв'язку - повільне, все гаразд - короткий спалах раз на 3 с.
static void handleLed() {
#if PIN_STATUS_LED >= 0
  uint32_t t = millis();
  bool on;
  if (Net::apActive()) on = (t / 150) % 2;
  else if (!Jk::allConnected()) on = (t / 700) % 2;
  else on = (t % 3000) < 40;
  digitalWrite(PIN_STATUS_LED, (on ^ STATUS_LED_ACTIVE_LOW) ? HIGH : LOW);
#endif
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n[sys] JK BMS monitor %s, ID %s\n", FW_VERSION, Settings::deviceId().c_str());

  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
#if PIN_STATUS_LED >= 0
  pinMode(PIN_STATUS_LED, OUTPUT);
#endif

  Settings::begin();
  Stats::begin();
  Net::begin();
  Jk::begin();
  Web::begin();
  Mqtt::begin();
}

void loop() {
  Net::loop();
  Mqtt::loop();
  Stats::loop();
  Web::loop();
  handleButton();
  handleLed();
  delay(5);
}
