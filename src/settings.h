#pragma once
#include <Arduino.h>
#include <functional>
#include "config.h"

struct BmsCfg {
  bool enabled = false;     // батарея 1 увімкнена завжди
  String name;              // показується у вкладках і як назва пристрою в Home Assistant
  String mac;               // порожньо = автопошук (знайдена адреса потім запам'ятовується)
  uint8_t addrType = 0;     // 0 public, 1 random
  uint8_t proto = 0;        // PROTO_AUTO / PROTO_JK02_24S / PROTO_JK02_32S
  uint8_t iface = 0;        // IFACE_BLE / IFACE_UART (порт GPS)
  uint8_t rxPin = UART_DEFAULT_RX;  // для UART: RX плати <- TX BMS
  uint8_t txPin = UART_DEFAULT_TX;  //           TX плати -> RX BMS
};

struct Config {
  String hostname;

  String wifiSsid;
  String wifiPass;
  uint8_t wifiTx = WIFI_TX_DEFAULT;  // потужність передавача, 0.25 дБм (значення wifi_power_t)

  BmsCfg bms[BMS_COUNT];

  bool mqttEnabled = false;
  String mqttHost;
  uint16_t mqttPort = 1883;
  String mqttUser;
  String mqttPass;
  String mqttBase;          // базовий топік, напр. jkbms/a1b2c3
  uint16_t mqttInterval = 5;
  bool haDiscovery = true;
  String haPrefix;          // homeassistant

  uint8_t lang = DEFAULT_LANG;  // LANG_UK / LANG_EN: вебсторінки, повідомлення плати, CSV
};

enum : uint8_t { LANG_UK = 0, LANG_EN = 1 };

namespace Settings {
void begin();
Config get();                                         // копія під м'ютексом
void update(const std::function<void(Config&)>& fn);  // змінити і зберегти в NVS
void clearWifi();
void factoryReset();
String deviceId();   // jkbms_a1b2c3 (з MAC чипа)
String shortId();    // a1b2c3
String apSsid();     // JK-BMS-Setup-b2c3
uint8_t lang();      // поточна мова без копіювання всієї конфігурації (LANG_UK / LANG_EN)
String defaultName(uint8_t i);  // «Батарея 2» / «Battery 2» - за поточною мовою
}

// Текст поточною мовою: L("Підключено", "Connected").
inline const char* L(const char* uk, const char* en) { return Settings::lang() == LANG_EN ? en : uk; }
