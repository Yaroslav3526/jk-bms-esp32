#include "mqtt.h"
#include <PubSubClient.h>
#include <WiFi.h>
#include "jk_ble.h"
#include "settings.h"
#include "stats.h"
#include "stats_core.h"

// Топіки:  <base>/status              online/offline - сам пристрій (LWT, retained)
//          <base>/batN/<key>          N = 1, 2 ...; напр. jkbms/a1b2c3/bat1/voltage = 53.214
//          <base>/batN/cell_01 ... cell_NN, cell_01_r ...
//          <base>/batN/json           повний набір даних батареї одним JSON (як /api/data?b=N-1)
//          <base>/batN/bms_online     ON/OFF - чи є свіжі дані від цієї BMS (retained)
// Discovery: кожна батарея - окремий пристрій у Home Assistant.
//          <prefix>/<component>/<device_id>/<key>/config  (retained)
//          device_id: батарея 1 - jkbms_a1b2c3 (як у прошивці 1.0), батарея 2 - jkbms_a1b2c3_b2 ...

namespace {

#define G(expr) [](const BmsData& d) -> float { return (expr); }
#define B(expr) [](const BmsData& d) -> bool { return (expr); }

struct NumDef {
  const char* key;
  const char* name;
  const char* unit;
  const char* dc;     // device_class
  const char* sc;     // state_class
  const char* icon;
  int8_t prec;
  bool diag;
  float (*get)(const BmsData&);
  bool bleOnly;  // через UART (порт GPS) цього параметра немає (не вказано - false)
};

struct BinDef {
  const char* key;
  const char* name;
  const char* dc;
  const char* icon;
  bool (*get)(const BmsData&);
  bool bleOnly;
};

const NumDef NUMS[] = {
    {"voltage", "Voltage", "V", "voltage", "measurement", nullptr, 2, false, G(d.voltage), false},
    {"current", "Current", "A", "current", "measurement", nullptr, 2, false, G(d.current), false},
    {"power", "Power", "W", "power", "measurement", nullptr, 1, false, G(d.power), false},
    {"soc", "State of charge", "%", "battery", "measurement", nullptr, 0, false, G(d.soc), false},
    {"soh", "State of health", "%", nullptr, "measurement", "mdi:heart-pulse", 0, false, G(d.soh), true},
    {"capacity_remaining", "Capacity remaining", "Ah", nullptr, "measurement", "mdi:battery-50", 2, false, G(d.capRemain), false},
    {"capacity_nominal", "Nominal capacity", "Ah", nullptr, "measurement", "mdi:battery", 1, false, G(d.capNominal), false},
    {"cycles", "Charging cycles", nullptr, nullptr, "total_increasing", "mdi:battery-sync", 0, false, G(d.cycles), false},
    {"cycle_capacity", "Total cycle capacity", "Ah", nullptr, "total_increasing", "mdi:counter", 1, false, G(d.cycleCapacity), false},
    {"cell_avg", "Average cell voltage", "V", "voltage", "measurement", nullptr, 3, false, G(d.cellAvg), false},
    {"cell_delta", "Delta cell voltage", "V", "voltage", "measurement", nullptr, 3, false, G(d.cellDelta), false},
    {"cell_max", "Max cell voltage", "V", "voltage", "measurement", nullptr, 3, false, G(d.cellMax), false},
    {"cell_min", "Min cell voltage", "V", "voltage", "measurement", nullptr, 3, false, G(d.cellMin), false},
    {"cell_max_index", "Max voltage cell", nullptr, nullptr, "measurement", "mdi:numeric", 0, false, G(d.cellMaxIdx), false},
    {"cell_min_index", "Min voltage cell", nullptr, nullptr, "measurement", "mdi:numeric", 0, false, G(d.cellMinIdx), false},
    {"temp_mos", "MOSFET temperature", "°C", "temperature", "measurement", nullptr, 1, false, G(d.tMos), false},
    {"temp_1", "Temperature 1", "°C", "temperature", "measurement", nullptr, 1, false, G(d.t1), false},
    {"temp_2", "Temperature 2", "°C", "temperature", "measurement", nullptr, 1, false, G(d.t2), false},
    {"balance_current", "Balancing current", "A", "current", "measurement", nullptr, 3, false, G(d.balanceCurrent), true},
    {"runtime", "Total runtime", "s", "duration", "total_increasing", nullptr, 0, true, G(d.runtime), false},
};

const BinDef BINS[] = {
    {"charging", "Charging switch", nullptr, "mdi:battery-charging", B(d.chargeOn), false},
    {"discharging", "Discharging switch", nullptr, "mdi:battery-minus", B(d.dischargeOn), false},
    {"balancing", "Balancing", nullptr, "mdi:scale-balance", B(d.balancing), false},
    {"heating", "Heating", "heat", nullptr, B(d.heating), true},
    {"precharging", "Precharging", nullptr, "mdi:battery-clock", B(d.precharge), true},
};

WiFiClient net;
PubSubClient mqtt(net);
Config cfg;
volatile bool reconf = true;
volatile bool rediscover = false;
uint32_t lastTry = 0, lastPub = 0;
String devId, base, availTopic;

struct SlotState {
  bool discDone = false;
  uint8_t discCells = 0;
  bool known = false;       // попередній стан enabled уже відомий
  bool wasEnabled = false;
  bool removePending = false;
};
SlotState st[BMS_COUNT];

// Для читання з веб-задачі (без доступу до String, які змінюються в loop)
const char* volatile uiState = "";
volatile bool uiEnabled = false, uiConnected = false;
char uiBase[96] = "";

String slotDevId(uint8_t b) { return b == 0 ? devId : devId + "_b" + String(b + 1); }
String topic(uint8_t b, const String& key) { return base + "/bat" + String(b + 1) + "/" + key; }

void pub(uint8_t b, const String& key, const String& val, bool retain = false) {
  mqtt.publish(topic(b, key).c_str(), val.c_str(), retain);
}

void onMessage(char* t, byte* payload, unsigned int len) {
  // Home Assistant перезапустився -> повторно відправляємо discovery
  String s((const char*)payload, len);
  if (String(t) == cfg.haPrefix + "/status" && s == "online") rediscover = true;
}

void discEntity(uint8_t b, const char* comp, const String& key, const char* name, const char* unit, const char* dc,
                const char* sc, const char* icon, int prec, bool diag, bool enabled, bool needBms,
                const BmsData& d) {
  String id = slotDevId(b);
  JsonDocument doc;
  doc["name"] = name;
  doc["unique_id"] = id + "_" + key;
  doc["state_topic"] = topic(b, key);
  if (unit) doc["unit_of_measurement"] = unit;
  if (dc) doc["device_class"] = dc;
  if (sc) doc["state_class"] = sc;
  if (icon) doc["icon"] = icon;
  if (prec >= 0) doc["suggested_display_precision"] = prec;
  if (diag) doc["entity_category"] = "diagnostic";
  if (!enabled) doc["enabled_by_default"] = false;
  if (strcmp(comp, "binary_sensor") == 0) {
    doc["payload_on"] = "ON";
    doc["payload_off"] = "OFF";
  }
  JsonArray av = doc["availability"].to<JsonArray>();
  av.add<JsonObject>()["topic"] = availTopic;
  if (needBms) {
    JsonObject a = av.add<JsonObject>();
    a["topic"] = topic(b, "bms_online");
    a["payload_available"] = "ON";
    a["payload_not_available"] = "OFF";
    doc["availability_mode"] = "all";
  }
  JsonObject dev = doc["device"].to<JsonObject>();
  dev["identifiers"].add(id);
  dev["name"] = cfg.bms[b].name;
  dev["manufacturer"] = "Jikong";
  dev["model"] = d.infoValid && d.model[0] ? d.model : "JK BMS";
  if (d.infoValid) {
    dev["sw_version"] = d.swVer;
    dev["hw_version"] = d.hwVer;
  }
  if (d.infoValid && d.serial[0]) dev["serial_number"] = d.serial;
  dev["configuration_url"] = String("http://") + WiFi.localIP().toString() + "/#b" + String(b + 1);

  String out;
  serializeJson(doc, out);
  String t = cfg.haPrefix + "/" + comp + "/" + id + "/" + key + "/config";
  if (!mqtt.publish(t.c_str(), out.c_str(), true)) log_w("discovery publish failed: %s", t.c_str());
}

void discRemove(uint8_t b, const char* comp, const String& key) {
  String t = cfg.haPrefix + "/" + comp + "/" + slotDevId(b) + "/" + key + "/config";
  mqtt.publish(t.c_str(), "", true);
}

// Статистика (рахується на платі, доступна і коли BMS тимчасово не на зв'язку).
struct StatDef {
  const char* key;
  const char* name;
  const char* unit;
  const char* dc;
  const char* sc;
  const char* icon;
  int8_t prec;
};
const StatDef STATS[] = {
    {"energy_out_today", "Energy discharged today", "kWh", "energy", "total_increasing", nullptr, 3},
    {"energy_in_today", "Energy charged today", "kWh", "energy", "total_increasing", nullptr, 3},
    {"battery_time_today", "Time on battery today", "min", "duration", "total_increasing", "mdi:timer-outline", 0},
    {"energy_out_total", "Energy discharged", "kWh", "energy", "total_increasing", nullptr, 2},
    {"energy_in_total", "Energy charged", "kWh", "energy", "total_increasing", nullptr, 2},
    {"flow", "Battery flow", nullptr, nullptr, nullptr, "mdi:swap-vertical", -1},
};

void publishDiscovery(uint8_t b, const BmsData& d) {
  const bool uart = d.src == IFACE_UART;
  discEntity(b, "binary_sensor", "bms_online", "BMS connection", nullptr, "connectivity", nullptr, nullptr, -1, true,
             true, false, d);
  for (const auto& n : NUMS) {
    if (uart && n.bleOnly) discRemove(b, "sensor", n.key);
    else discEntity(b, "sensor", n.key, n.name, n.unit, n.dc, n.sc, n.icon, n.prec, n.diag, true, true, d);
  }
  for (const auto& x : BINS) {
    if (uart && x.bleOnly) discRemove(b, "binary_sensor", x.key);
    else discEntity(b, "binary_sensor", x.key, x.name, nullptr, x.dc, nullptr, x.icon, -1, false, true, true, d);
  }
  for (const auto& x : STATS)
    discEntity(b, "sensor", x.key, x.name, x.unit, x.dc, x.sc, x.icon, x.prec, false, true, false, d);
  discEntity(b, "sensor", "errors", "Errors", nullptr, nullptr, nullptr, "mdi:alert-circle-outline", -1, false, true,
             true, d);
  discEntity(b, "sensor", "errors_bitmask", "Errors bitmask", nullptr, nullptr, nullptr, "mdi:alert-circle-outline",
             -1, true, true, true, d);
  mqtt.loop();

  char key[16], name[32];
  for (uint8_t i = 0; i < d.cellCount; i++) {
    snprintf(key, sizeof(key), "cell_%02u", i + 1);
    snprintf(name, sizeof(name), "Cell %02u voltage", i + 1);
    discEntity(b, "sensor", key, name, "V", "voltage", "measurement", nullptr, 3, false, true, true, d);
    snprintf(key, sizeof(key), "cell_%02u_r", i + 1);
    if (uart) {
      discRemove(b, "sensor", key);
    } else {
      snprintf(name, sizeof(name), "Cell %02u wire resistance", i + 1);
      discEntity(b, "sensor", key, name, "Ω", nullptr, "measurement", "mdi:omega", 3, true, false, true, d);
    }
    mqtt.loop();
  }
  // Кількість комірок зменшилась - прибираємо зайві сутності
  for (uint8_t i = d.cellCount; i < st[b].discCells; i++) {
    snprintf(key, sizeof(key), "cell_%02u", i + 1);
    discRemove(b, "sensor", key);
    snprintf(key, sizeof(key), "cell_%02u_r", i + 1);
    discRemove(b, "sensor", key);
  }
  st[b].discCells = d.cellCount;
  st[b].discDone = true;
  log_i("HA discovery published: battery %u, %u cells", b + 1, d.cellCount);
}

// Батарею вимкнули в налаштуваннях - прибираємо її пристрій з Home Assistant.
void removeDiscovery(uint8_t b) {
  discRemove(b, "binary_sensor", "bms_online");
  for (const auto& n : NUMS) discRemove(b, "sensor", n.key);
  for (const auto& x : BINS) discRemove(b, "binary_sensor", x.key);
  for (const auto& x : STATS) discRemove(b, "sensor", x.key);
  discRemove(b, "sensor", "errors");
  discRemove(b, "sensor", "errors_bitmask");
  char key[16];
  for (uint8_t i = 0; i < BMS_MAX_CELLS; i++) {
    snprintf(key, sizeof(key), "cell_%02u", i + 1);
    discRemove(b, "sensor", key);
    snprintf(key, sizeof(key), "cell_%02u_r", i + 1);
    discRemove(b, "sensor", key);
    mqtt.loop();
  }
  pub(b, "bms_online", "", true);  // прибрати retained-стан
  st[b].discDone = false;
  st[b].discCells = 0;
  log_i("HA discovery removed: battery %u", b + 1);
}

void publishStats(uint8_t b) {
  Stats::Live s;
  if (!Stats::live(b, s)) return;
  pub(b, "energy_out_today", String(s.whOutToday / 1000.0f, 3));
  pub(b, "energy_in_today", String(s.whInToday / 1000.0f, 3));
  pub(b, "battery_time_today", String(s.disSecToday / 60));
  pub(b, "energy_out_total", String(s.whOutTotal / 1000.0, 3));
  pub(b, "energy_in_total", String(s.whInTotal / 1000.0, 3));
  pub(b, "flow", s.state == StatsCore::ST_DIS    ? "discharge"
                 : s.state == StatsCore::ST_CHG  ? "charge"
                 : s.state == StatsCore::ST_IDLE ? "idle"
                                                 : "unknown");
}

void publishState(uint8_t b, const BmsData& d) {
  pub(b, "bms_online", d.online ? "ON" : "OFF", true);
  publishStats(b);
  if (!d.online) return;

  const bool uart = d.src == IFACE_UART;
  for (const auto& n : NUMS)
    if (!(uart && n.bleOnly)) pub(b, n.key, String(n.get(d), (unsigned int)n.prec));
  for (const auto& x : BINS)
    if (!(uart && x.bleOnly)) pub(b, x.key, x.get(d) ? "ON" : "OFF");

  String err;
  for (uint8_t bit = 0; bit < 32; bit++) {
    const char* e = Jk::errorName(d.src, bit);
    if ((d.errors & (1UL << bit)) && e[0]) {
      if (err.length()) err += ", ";
      err += e;
    }
  }
  pub(b, "errors", err.length() ? err : String("OK"));
  pub(b, "errors_bitmask", String(d.errors));

  char key[16];
  for (uint8_t i = 0; i < d.cellCount; i++) {
    snprintf(key, sizeof(key), "cell_%02u", i + 1);
    pub(b, key, String(d.cellV[i], 3));
    if (!uart) {
      snprintf(key, sizeof(key), "cell_%02u_r", i + 1);
      pub(b, key, String(d.cellR[i], 3));
    }
  }
  mqtt.loop();

  JsonDocument doc;
  Jk::dataJson(b, doc);
  String out;
  serializeJson(doc, out);
  pub(b, "json", out);
}

void applyConfig() {
  cfg = Settings::get();
  if (mqtt.connected()) {
    mqtt.publish(availTopic.c_str(), "offline", true);
    mqtt.disconnect();
  }
  devId = Settings::deviceId();
  base = cfg.mqttBase;
  base.trim();
  while (base.endsWith("/")) base.remove(base.length() - 1);
  if (base.isEmpty()) base = String("jkbms/") + Settings::shortId();
  cfg.haPrefix.trim();
  if (cfg.haPrefix.isEmpty()) cfg.haPrefix = "homeassistant";
  availTopic = base + "/status";
  strlcpy(uiBase, base.c_str(), sizeof(uiBase));
  uiEnabled = cfg.mqttEnabled;
  mqtt.setServer(cfg.mqttHost.c_str(), cfg.mqttPort);  // PubSubClient зберігає вказівник - cfg глобальний
  for (auto& x : st) x.discDone = false;
  lastTry = 0;
}

// Стежимо за увімкненням/вимкненням батарей (налаштування BMS змінюються без перепідключення MQTT).
void trackSlots() {
  if (rediscover) {
    rediscover = false;
    Config c = Settings::get();
    for (uint8_t b = 0; b < BMS_COUNT; b++) cfg.bms[b] = c.bms[b];  // нові назви батарей
    for (auto& x : st) x.discDone = false;
  }
  for (uint8_t b = 0; b < BMS_COUNT; b++) {
    bool en = Jk::enabled(b);
    if (st[b].known && st[b].wasEnabled && !en) st[b].removePending = true;
    if (en) st[b].removePending = false;
    st[b].known = true;
    st[b].wasEnabled = en;
  }
}

const char* stateText() {
  if (!cfg.mqttEnabled) return L("вимкнено", "disabled");
  if (cfg.mqttHost.isEmpty()) return L("не вказано сервер", "no server set");
  if (WiFi.status() != WL_CONNECTED) return L("немає Wi-Fi", "no Wi-Fi");
  switch (mqtt.state()) {
    case MQTT_CONNECTED: return L("підключено", "connected");
    case MQTT_CONNECTION_TIMEOUT: return L("тайм-аут", "timeout");
    case MQTT_CONNECTION_LOST: return L("з'єднання втрачено", "connection lost");
    case MQTT_CONNECT_FAILED: return L("сервер недоступний", "server unreachable");
    case MQTT_DISCONNECTED: return L("відключено", "disconnected");
    case MQTT_CONNECT_BAD_CREDENTIALS:
    case MQTT_CONNECT_UNAUTHORIZED: return L("невірний логін або пароль", "wrong username or password");
    default: return L("помилка підключення", "connection error");
  }
}

}  // namespace

namespace Mqtt {

void begin() {
  mqtt.setBufferSize(2048);
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);
  mqtt.setCallback(onMessage);
}

void reconfigure() { reconf = true; }
void refreshBatteries() { rediscover = true; }

void loop() {
  if (reconf) {
    reconf = false;
    applyConfig();
  }
  trackSlots();
  uiState = stateText();
  uiConnected = mqtt.connected();
  if (!cfg.mqttEnabled || cfg.mqttHost.isEmpty() || WiFi.status() != WL_CONNECTED) return;

  if (!mqtt.connected()) {
    if (lastTry && millis() - lastTry < 5000) return;
    lastTry = millis();
    bool ok = cfg.mqttUser.length()
                  ? mqtt.connect(devId.c_str(), cfg.mqttUser.c_str(), cfg.mqttPass.c_str(), availTopic.c_str(), 0, true, "offline")
                  : mqtt.connect(devId.c_str(), availTopic.c_str(), 0, true, "offline");
    if (!ok) {
      log_w("MQTT connect failed, rc=%d", mqtt.state());
      return;
    }
    mqtt.publish(availTopic.c_str(), "online", true);
    if (cfg.haDiscovery) mqtt.subscribe((cfg.haPrefix + "/status").c_str());
    for (auto& x : st) x.discDone = false;
    lastPub = 0;
  }
  mqtt.loop();

  for (uint8_t b = 0; b < BMS_COUNT; b++) {
    if (st[b].removePending) {
      if (cfg.haDiscovery) removeDiscovery(b);
      st[b].removePending = false;
    }
    if (!cfg.haDiscovery || !Jk::enabled(b)) continue;
    BmsData d;
    Jk::snapshot(b, d);
    if (d.hasData && (!st[b].discDone || st[b].discCells != d.cellCount)) publishDiscovery(b, d);
  }

  if (!lastPub || millis() - lastPub >= (uint32_t)cfg.mqttInterval * 1000UL) {
    lastPub = millis();
    for (uint8_t b = 0; b < BMS_COUNT; b++) {
      if (!Jk::enabled(b)) continue;
      BmsData d;
      Jk::snapshot(b, d);
      publishState(b, d);
    }
  }
}

void statusJson(JsonObject o) {
  o["enabled"] = (bool)uiEnabled;
  o["connected"] = (bool)uiConnected;
  o["state"] = (const char*)uiState;
  o["base"] = (const char*)uiBase;
}

}  // namespace Mqtt
