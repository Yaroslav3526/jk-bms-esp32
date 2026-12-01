#include "settings.h"
#include <Preferences.h>
#include "config.h"

namespace {
const char* NS = "jkbms";
Preferences prefs;
SemaphoreHandle_t mtx = nullptr;
Config cfg;
volatile uint8_t curLang = DEFAULT_LANG;

// Ключі NVS батареї i. Для першої батареї - старі імена ключів (сумісність з прошивкою 1.0).
String key(const char* base, uint8_t i) { return i == 0 ? String(base) : String(base) + String(i); }

// Назва батареї, яку користувач не змінював («Батарея 2» чи «Battery 2»), підлаштовується під мову.
void localizeNames() {
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    String& n = cfg.bms[i].name;
    n.trim();
    const String num = String(i + 1);
    if (n.isEmpty() || n == String("Батарея ") + num || n == String("Battery ") + num) n = Settings::defaultName(i);
  }
}

void loadLocked() {
  prefs.begin(NS, false);
  cfg.hostname     = prefs.getString("host", DEFAULT_HOSTNAME);
  cfg.wifiSsid     = prefs.getString("wssid", "");
  cfg.wifiPass     = prefs.getString("wpass", "");
  cfg.wifiTx       = prefs.getUChar("wtx", WIFI_TX_DEFAULT);
  // мова: збережена; інакше пристрій, оновлений зі старої прошивки (у NVS уже щось є), - українська
  if (prefs.isKey("lang")) cfg.lang = prefs.getUChar("lang", DEFAULT_LANG) ? LANG_EN : LANG_UK;
  else cfg.lang = (prefs.isKey("host") || prefs.isKey("wssid") || prefs.isKey("bmac")) ? LANG_UK : DEFAULT_LANG;
  curLang = cfg.lang;
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    BmsCfg& b = cfg.bms[i];
    b.enabled  = i == 0 ? true : prefs.getBool(key("ben", i).c_str(), false);
    b.name     = prefs.getString(key("bname", i).c_str(), "");
    b.mac      = prefs.getString(key("bmac", i).c_str(), "");
    b.addrType = prefs.getUChar(key("btype", i).c_str(), 0);
    b.proto    = prefs.getUChar(key("bproto", i).c_str(), 0);
    b.iface    = prefs.getUChar(key("bif", i).c_str(), 0);
    b.rxPin    = prefs.getUChar(key("brx", i).c_str(), UART_DEFAULT_RX);
    b.txPin    = prefs.getUChar(key("btx", i).c_str(), UART_DEFAULT_TX);
  }
  localizeNames();
  cfg.mqttEnabled  = prefs.getBool("men", false);
  cfg.mqttHost     = prefs.getString("mhost", "");
  cfg.mqttPort     = prefs.getUShort("mport", 1883);
  cfg.mqttUser     = prefs.getString("muser", "");
  cfg.mqttPass     = prefs.getString("mpass", "");
  cfg.mqttBase     = prefs.getString("mbase", String("jkbms/") + Settings::shortId());
  cfg.mqttInterval = prefs.getUShort("mint", 5);
  cfg.haDiscovery  = prefs.getBool("ha", true);
  cfg.haPrefix     = prefs.getString("hapfx", "homeassistant");
  prefs.end();
  if (cfg.hostname.isEmpty()) cfg.hostname = DEFAULT_HOSTNAME;
  if (cfg.mqttInterval < 1) cfg.mqttInterval = 1;
}

void saveLocked() {
  prefs.begin(NS, false);
  prefs.putString("host", cfg.hostname);
  prefs.putString("wssid", cfg.wifiSsid);
  prefs.putString("wpass", cfg.wifiPass);
  prefs.putUChar("wtx", cfg.wifiTx);
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    const BmsCfg& b = cfg.bms[i];
    if (i > 0) prefs.putBool(key("ben", i).c_str(), b.enabled);
    prefs.putString(key("bname", i).c_str(), b.name);
    prefs.putString(key("bmac", i).c_str(), b.mac);
    prefs.putUChar(key("btype", i).c_str(), b.addrType);
    prefs.putUChar(key("bproto", i).c_str(), b.proto);
    prefs.putUChar(key("bif", i).c_str(), b.iface);
    prefs.putUChar(key("brx", i).c_str(), b.rxPin);
    prefs.putUChar(key("btx", i).c_str(), b.txPin);
  }
  prefs.putBool("men", cfg.mqttEnabled);
  prefs.putString("mhost", cfg.mqttHost);
  prefs.putUShort("mport", cfg.mqttPort);
  prefs.putString("muser", cfg.mqttUser);
  prefs.putString("mpass", cfg.mqttPass);
  prefs.putString("mbase", cfg.mqttBase);
  prefs.putUShort("mint", cfg.mqttInterval);
  prefs.putBool("ha", cfg.haDiscovery);
  prefs.putString("hapfx", cfg.haPrefix);
  prefs.putUChar("lang", cfg.lang);
  prefs.end();
}
}  // namespace

namespace Settings {

void begin() {
  mtx = xSemaphoreCreateMutex();
  xSemaphoreTake(mtx, portMAX_DELAY);
  loadLocked();
  xSemaphoreGive(mtx);
}

Config get() {
  xSemaphoreTake(mtx, portMAX_DELAY);
  Config c = cfg;
  xSemaphoreGive(mtx);
  return c;
}

void update(const std::function<void(Config&)>& fn) {
  xSemaphoreTake(mtx, portMAX_DELAY);
  fn(cfg);
  curLang = cfg.lang;
  localizeNames();
  saveLocked();
  xSemaphoreGive(mtx);
}

void clearWifi() {
  update([](Config& c) { c.wifiSsid = ""; c.wifiPass = ""; });
}

void factoryReset() {
  xSemaphoreTake(mtx, portMAX_DELAY);
  prefs.begin(NS, false);
  prefs.clear();
  prefs.putUChar("lang", curLang);  // мову інтерфейсу скидання не змінює
  prefs.end();
  loadLocked();
  xSemaphoreGive(mtx);
}

String shortId() {
  uint64_t m = ESP.getEfuseMac();
  char buf[7];
  snprintf(buf, sizeof(buf), "%02x%02x%02x", (uint8_t)(m >> 24), (uint8_t)(m >> 32), (uint8_t)(m >> 40));
  return String(buf);
}

String deviceId() { return String("jkbms_") + shortId(); }

uint8_t lang() { return curLang; }

String defaultName(uint8_t i) { return String(L("Батарея ", "Battery ")) + String(i + 1); }

String apSsid() {
  String id = shortId();
  id.toUpperCase();
  return String(AP_SSID_PREFIX) + id.substring(2);
}

}  // namespace Settings
