#include "web.h"
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <Update.h>
#include <WiFi.h>
#include <memory>
#include "bms_data.h"
#include "config.h"
#include "jk_ble.h"
#include "mqtt.h"
#include "net.h"
#include "settings.h"
#include "stats.h"
#include "web_i18n.h"
#include "web_icons.h"
#include "web_ui.h"

namespace {
AsyncWebServer server(80);
volatile uint32_t rebootAt = 0;
bool otaOk = false;
const char* otaMsg = nullptr;
File restoreFile;                  // завантаження копії статистики
const char* restoreErr = nullptr;
bool restoreGot = false;            // файл отримано повністю

void scheduleReboot(uint32_t ms) { rebootAt = millis() + ms; if (!rebootAt) rebootAt = 1; }

void sendStatic(AsyncWebServerRequest* r, const char* type, const char* body) {
  AsyncWebServerResponse* res = r->beginResponse(200, type, (const uint8_t*)body, strlen(body));
  res->addHeader("Cache-Control", "no-cache");
  r->send(res);
}

void sendJson(AsyncWebServerRequest* r, JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  AsyncWebServerResponse* res = r->beginResponse(code, "application/json", out);
  res->addHeader("Cache-Control", "no-store");
  r->send(res);
}

void sendOk(AsyncWebServerRequest* r, const char* msg = nullptr) {
  JsonDocument doc;
  doc["ok"] = true;
  if (msg) doc["msg"] = msg;
  sendJson(r, doc);
}

void sendErr(AsyncWebServerRequest* r, const char* msg) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["msg"] = msg;
  sendJson(r, doc, 400);
}

bool has(AsyncWebServerRequest* r, const char* n) { return r->hasParam(n, true); }

// Номер батареї з ?b=N (GET) або поля b (POST), 0 .. BMS_COUNT-1
uint8_t battery(AsyncWebServerRequest* r, bool post = false) {
  if (!r->hasParam("b", post)) return 0;
  long b = r->getParam("b", post)->value().toInt();
  return (b >= 0 && b < BMS_COUNT) ? (uint8_t)b : 0;
}
String arg(AsyncWebServerRequest* r, const char* n) {
  return r->hasParam(n, true) ? r->getParam(n, true)->value() : String();
}

bool validMac(String& m) {
  m.trim();
  m.toLowerCase();
  if (m.isEmpty()) return true;  // автопошук
  if (m.length() != 17) return false;
  for (int i = 0; i < 17; i++) {
    char c = m[i];
    if (i % 3 == 2) { if (c != ':') return false; }
    else if (!isxdigit((unsigned char)c)) return false;
  }
  return true;
}

bool validHost(const String& h) {
  if (h.isEmpty() || h.length() > 31) return false;
  for (char c : h)
    if (!(isalnum((unsigned char)c) || c == '-')) return false;
  return true;
}

// Captive portal: у режимі точки доступу будь-який чужий хост -> сторінка налаштувань
bool captiveRedirect(AsyncWebServerRequest* r) {
  if (!Net::apActive()) return false;
  String h = r->host();
  h.toLowerCase();
  String name = Settings::get().hostname;
  if (h == "192.168.4.1" || h == WiFi.localIP().toString() || h == name || h == name + ".local") return false;
  r->redirect("http://192.168.4.1/settings");
  return true;
}

void handleStatus(AsyncWebServerRequest* r) {
  JsonDocument doc;
  doc["fw"] = FW_VERSION;
  doc["id"] = Settings::deviceId();
  doc["uptime"] = millis() / 1000;
  doc["heap"] = ESP.getFreeHeap();
  doc["heap_min"] = ESP.getMinFreeHeap();     // найменше вільної пам'яті з моменту запуску
  doc["heap_block"] = ESP.getMaxAllocHeap();  // найбільший неперервний блок (важливо для TLS)
  doc["board"] = BOARD_NAME;
  if (ESP.getPsramSize()) {
    doc["psram"] = ESP.getPsramSize();
    doc["psram_free"] = ESP.getFreePsram();
  }
  Net::statusJson(doc["wifi"].to<JsonObject>());
  Jk::statusJson(doc["ble"].to<JsonArray>());
  Mqtt::statusJson(doc["mqtt"].to<JsonObject>());
  Stats::timeJson(doc["time"].to<JsonObject>());
  Stats::storageJson(doc["storage"].to<JsonObject>());
  sendJson(r, doc);
}

// Піни, які можна віддати під UART - список для плати в include/config.h (UART_PIN_LIST).
const uint8_t UART_PINS[] = {UART_PIN_LIST};
bool uartPinOk(int p) {
  for (uint8_t x : UART_PINS)
    if (x == p && p != PIN_STATUS_LED && p != PIN_BOOT_BUTTON) return true;
  return false;
}

void handleConfig(AsyncWebServerRequest* r) {
  Config c = Settings::get();
  JsonDocument doc;
  doc["host"] = c.hostname;
  doc["ap_ssid"] = Settings::apSsid();
  doc["wifi_ssid"] = c.wifiSsid;
  doc["wifi_has_pass"] = c.wifiPass.length() > 0;
  doc["wifi_tx"] = c.wifiTx;
  doc["lang"] = c.lang == LANG_EN ? "en" : "uk";
  JsonArray bms = doc["bms"].to<JsonArray>();
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    JsonObject o = bms.add<JsonObject>();
    o["en"] = c.bms[i].enabled;
    o["name"] = c.bms[i].name;
    o["mac"] = c.bms[i].mac;
    o["type"] = c.bms[i].addrType;
    o["proto"] = c.bms[i].proto;
    o["iface"] = c.bms[i].iface;
    o["rx"] = c.bms[i].rxPin;
    o["tx"] = c.bms[i].txPin;
  }
  JsonArray pins = doc["uart_pins"].to<JsonArray>();
  for (uint8_t p : UART_PINS)
    if (uartPinOk(p)) pins.add(p);
  doc["uart_max"] = Jk::uartAvailable(2) ? 2 : 1;
  doc["mqtt_en"] = c.mqttEnabled;
  doc["mqtt_host"] = c.mqttHost;
  doc["mqtt_port"] = c.mqttPort;
  doc["mqtt_user"] = c.mqttUser;
  doc["mqtt_has_pass"] = c.mqttPass.length() > 0;
  doc["mqtt_base"] = c.mqttBase;
  doc["mqtt_int"] = c.mqttInterval;
  doc["ha"] = c.haDiscovery;
  doc["ha_prefix"] = c.haPrefix;
  sendJson(r, doc);
}

void handleSaveWifi(AsyncWebServerRequest* r) {
  String ssid = arg(r, "ssid");
  if (ssid.isEmpty() || ssid.length() > 32) return sendErr(r, L("Вкажіть назву мережі (до 32 символів)", "Enter the network name (up to 32 characters)"));
  bool keepPass = !has(r, "pass");  // поле пароля не змінювали
  String pass = arg(r, "pass");
  if (pass.length() && (pass.length() < 8 || pass.length() > 63))
    return sendErr(r, L("Пароль Wi-Fi має містити 8-63 символи", "The Wi-Fi password must be 8-63 characters long"));
  Settings::update([&](Config& c) {
    if (!(keepPass && c.wifiSsid == ssid)) c.wifiPass = pass;
    c.wifiSsid = ssid;
  });
  sendOk(r, L("Збережено. Пристрій перезавантажується і підключається до мережі.", "Saved. The device is restarting and connecting to the network."));
  scheduleReboot(1500);
}

void handleSaveBms(AsyncWebServerRequest* r) {
  uint8_t b = battery(r, true);
  String mac = arg(r, "mac");
  if (!validMac(mac)) return sendErr(r, L("MAC-адреса має вигляд aa:bb:cc:dd:ee:ff", "The MAC address must look like aa:bb:cc:dd:ee:ff"));
  uint8_t type = arg(r, "type").toInt() ? 1 : 0;
  int proto = arg(r, "proto").toInt();
  if (proto < 0 || proto > 2) proto = 0;
  bool en = b == 0 || arg(r, "en") == "1";
  String name = arg(r, "name");
  name.trim();
  if (name.isEmpty()) name = Settings::defaultName(b);
  if (name.length() > 32) return sendErr(r, L("Назва батареї - до 32 символів", "The battery name can be up to 32 characters"));
  uint8_t iface = arg(r, "iface") == "1" ? IFACE_UART : IFACE_BLE;
  int rx = has(r, "rx") ? arg(r, "rx").toInt() : UART_DEFAULT_RX;
  int tx = has(r, "tx") ? arg(r, "tx").toInt() : UART_DEFAULT_TX;
  Config cur = Settings::get();
  if (iface == IFACE_UART) {
    if (!uartPinOk(rx) || !uartPinOk(tx) || rx == tx) return sendErr(r, L("Оберіть два різні піни RX і TX зі списку", "Choose two different RX and TX pins from the list"));
    uint8_t uarts = 1;
    for (uint8_t j = 0; j < BMS_COUNT; j++) {
      if (j == b || cur.bms[j].iface != IFACE_UART) continue;
      uarts++;
      const BmsCfg& o = cur.bms[j];
      if (o.rxPin == rx || o.rxPin == tx || o.txPin == rx || o.txPin == tx)
        return sendErr(r, L("Ці піни вже зайняті UART іншої батареї", "These pins are already used by another battery's UART"));
    }
    if (!Jk::uartAvailable(uarts)) return sendErr(r, L("Немає вільного апаратного UART", "No free hardware UART"));
  } else if (en && mac.length()) {
    for (uint8_t j = 0; j < BMS_COUNT; j++)
      if (j != b && cur.bms[j].enabled && cur.bms[j].iface == IFACE_BLE && cur.bms[j].mac == mac)
        return sendErr(r, L("Ця BMS уже вибрана для іншої батареї", "This BMS is already selected for another battery"));
  }
  const BmsCfg& was = cur.bms[b];
  // Зміна інтерфейсу або пінів, а також увімкнення/вимкнення UART-батареї - через перезавантаження.
  bool reboot = was.iface != iface || (iface == IFACE_UART && (was.rxPin != rx || was.txPin != tx || was.enabled != en));
  Settings::update([&](Config& c) {
    c.bms[b].enabled = en;
    c.bms[b].name = name;
    c.bms[b].iface = iface;
    if (iface == IFACE_UART) {
      c.bms[b].rxPin = (uint8_t)rx;
      c.bms[b].txPin = (uint8_t)tx;
    } else {
      c.bms[b].mac = mac;
      c.bms[b].addrType = type;
      c.bms[b].proto = (uint8_t)proto;
    }
  });
  Mqtt::refreshBatteries();
  if (reboot) {
    sendOk(r, L("Збережено. Пристрій перезавантажується, щоб застосувати підключення.", "Saved. The device is restarting to apply the connection settings."));
    scheduleReboot(1500);
    return;
  }
  if (iface == IFACE_BLE) Jk::setTarget(b, en, mac, type, (uint8_t)proto);
  else Jk::setTarget(b, en, cur.bms[b].mac, cur.bms[b].addrType, cur.bms[b].proto);
  sendOk(r, !en                     ? L("Збережено. Батарею вимкнено.", "Saved. The battery is disabled.")
            : iface == IFACE_UART  ? L("Збережено.", "Saved.")
            : mac.isEmpty()        ? L("Збережено. Шукаю BMS, знайдену адресу буде запам'ятовано.", "Saved. Searching for the BMS; the address found will be remembered.")
                                   : L("Збережено. Підключаюсь до обраної BMS.", "Saved. Connecting to the selected BMS."));
}

void handleSaveMqtt(AsyncWebServerRequest* r) {
  String host = arg(r, "host");
  host.trim();
  bool en = arg(r, "en") == "1";
  if (en && host.isEmpty()) return sendErr(r, L("Вкажіть адресу MQTT-сервера", "Enter the MQTT server address"));
  long port = arg(r, "port").toInt();
  if (port <= 0 || port > 65535) port = 1883;
  long interval = arg(r, "int").toInt();
  if (interval < 1) interval = 1;
  if (interval > 3600) interval = 3600;
  String base = arg(r, "base");
  base.trim();
  String prefix = arg(r, "ha_prefix");
  prefix.trim();
  Settings::update([&](Config& c) {
    c.mqttEnabled = en;
    c.mqttHost = host;
    c.mqttPort = (uint16_t)port;
    c.mqttUser = arg(r, "user");
    if (has(r, "pass")) c.mqttPass = arg(r, "pass");
    if (base.length()) c.mqttBase = base;
    c.mqttInterval = (uint16_t)interval;
    c.haDiscovery = arg(r, "ha") == "1";
    c.haPrefix = prefix.length() ? prefix : String("homeassistant");
  });
  Mqtt::reconfigure();
  sendOk(r, L("Налаштування MQTT збережено.", "MQTT settings saved."));
}

void handleSaveSystem(AsyncWebServerRequest* r) {
  String host = arg(r, "host");
  host.trim();
  host.toLowerCase();
  if (!validHost(host)) return sendErr(r, L("Ім'я пристрою: латиниця, цифри та дефіс, до 31 символу", "Device name: Latin letters, digits and hyphens, up to 31 characters"));
  long tx = has(r, "tx") ? arg(r, "tx").toInt() : -1;
  const long txOk[] = {78, 68, 60, 52, 44, 34, 28};
  bool txValid = tx < 0;
  for (long v : txOk) txValid |= v == tx;
  if (!txValid) return sendErr(r, L("Невідоме значення потужності Wi-Fi", "Unknown Wi-Fi TX power value"));
  Settings::update([&](Config& c) {
    c.hostname = host;
    if (tx >= 0) c.wifiTx = (uint8_t)tx;
  });
  sendOk(r, L("Збережено. Пристрій перезавантажується.", "Saved. The device is restarting."));
  scheduleReboot(1500);
}

void handleOtaUpload(AsyncWebServerRequest* r, const String& filename, size_t index, uint8_t* data, size_t len,
                     bool final) {
  if (index == 0) {
    otaOk = false;
    otaMsg = nullptr;
    Serial.printf("[ota] %s\n", filename.c_str());
    if (len < 1 || data[0] != 0xE9) {
      otaMsg = L("Це не файл прошивки ESP32", "This is not an ESP32 firmware file");
      return;
    }
    // заголовок образу: chip_id на зсуві 12 (ESP32-C3 = 5, ESP32-S3 = 9) - не дати записати прошивку іншої плати
    if (len >= 14 && (uint16_t)(data[12] | data[13] << 8) != CONFIG_IDF_FIRMWARE_CHIP_ID) {
      otaMsg = L("Цей файл прошивки для іншої плати (" BOARD_NAME " потребує файл jk-bms-" BOARD_FILE "-…-ota.bin)",
                 "This firmware file is for another board (" BOARD_NAME " needs jk-bms-" BOARD_FILE "-…-ota.bin)");
      return;
    }
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) Update.printError(Serial);
  }
  // Повний образ (*-full.bin) містить таблицю розділів з сигнатурою AA 50 на зсуві 0x8000.
  // Через веб-оновлення його записувати не можна - потрібен *-ota.bin.
  const size_t PT = 0x8000;
  if (!otaMsg && index <= PT && PT + 1 < index + len && data[PT - index] == 0xAA && data[PT - index + 1] == 0x50) {
    otaMsg = L("Це повний образ (full.bin). Для оновлення через веб потрібен файл ota.bin", "This is a full image (full.bin). Web updates need the ota.bin file");
    Update.abort();
  }
  if (otaMsg) return;
  if (Update.isRunning() && Update.write(data, len) != len) Update.printError(Serial);
  if (final) {
    otaOk = Update.end(true);
    if (!otaOk) Update.printError(Serial);
    Serial.printf("[ota] %s, %u bytes\n", otaOk ? "done" : "failed", (unsigned)(index + len));
  }
}
}  // namespace

namespace Web {

void begin() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* r) {
    if (captiveRedirect(r)) return;
    sendStatic(r, "text/html; charset=utf-8", INDEX_HTML);
  });
  server.on("/settings", HTTP_GET, [](AsyncWebServerRequest* r) {
    sendStatic(r, "text/html; charset=utf-8", SETTINGS_HTML);
  });
  server.on("/stats", HTTP_GET, [](AsyncWebServerRequest* r) {
    sendStatic(r, "text/html; charset=utf-8", STATS_HTML);
  });

  server.on("/api/stats", HTTP_GET, [](AsyncWebServerRequest* r) {
    uint8_t b = battery(r);
    long n = r->hasParam("days") ? r->getParam("days")->value().toInt() : 31;
    if (n < 1) n = 1;
    if (n > 62) n = 62;
    JsonDocument doc;
    doc["b"] = b;
    Stats::timeJson(doc["time"].to<JsonObject>());
    Jk::listJson(doc["list"].to<JsonArray>());
    Stats::todayJson(b, doc["today"].to<JsonObject>());
    Stats::daysJson(b, (uint16_t)n, doc["days"].to<JsonArray>());
    sendJson(r, doc);
  });
  server.on("/api/events", HTTP_GET, [](AsyncWebServerRequest* r) {
    uint8_t b = battery(r);
    uint32_t date = r->hasParam("date") ? (uint32_t)r->getParam("date")->value().toInt() : 0;
    if (date < 20200101 || date > 20991231) return sendErr(r, L("Вкажіть дату у форматі YYYYMMDD", "Enter the date as YYYYMMDD"));
    JsonDocument doc;
    doc["b"] = b;
    doc["date"] = date;
    Stats::eventsJson(b, date, doc["events"].to<JsonArray>());
    sendJson(r, doc);
  });
  // Перенесення статистики на іншу плату: копія (*.jkstats) і відновлення з неї.
  // Окремі шляхи, а не /api/stats/... - обробник /api/stats перехоплював би їх як префікс.
  server.on("/api/backup", HTTP_GET, [](AsyncWebServerRequest* r) {
    if (Stats::restoreBusyNow()) return sendErr(r, L("Триває відновлення статистики - спробуйте за хвилину.", "A statistics restore is running - try again in a minute."));
    Stats::flush();  // усе з пам'яті - у файли
    auto cur = std::make_shared<Stats::BackupCursor>();
    AsyncWebServerResponse* res = r->beginChunkedResponse(
        "application/octet-stream",
        [cur](uint8_t* buf, size_t maxLen, size_t) -> size_t { return Stats::backupChunk(*cur, buf, maxLen); });
    char date[12] = "";
    time_t t = time(nullptr);
    struct tm m;
    if (Stats::timeValid() && localtime_r(&t, &m)) strftime(date, sizeof(date), "-%Y%m%d", &m);
    res->addHeader("Content-Disposition",
                   "attachment; filename=\"jkbms-stats-" + Settings::get().hostname + String(date) + ".jkstats\"");
    r->send(res);
  });
  server.on("/api/restore", HTTP_GET, [](AsyncWebServerRequest* r) {
    JsonDocument doc;
    Stats::restoreStatusJson(doc.to<JsonObject>());
    sendJson(r, doc);
  });
  server.on(
      "/api/restore", HTTP_POST,
      [](AsyncWebServerRequest* r) {
        const char* err = restoreErr ? restoreErr : !restoreGot ? L("Файл не отримано.", "No file received.") : nullptr;
        restoreErr = nullptr;
        restoreGot = false;
        if (err) {
          if (restoreFile) restoreFile.close();
          LittleFS.remove(Stats::RESTORE_TMP);
          return sendErr(r, err);
        }
        Stats::requestRestore();
        sendOk(r, L("Файл завантажено, відновлюю статистику…", "File uploaded, restoring statistics…"));
      },
      [](AsyncWebServerRequest* r, const String&, size_t index, uint8_t* data, size_t len, bool final) {
        if (index == 0) {
          restoreErr = nullptr;
          restoreGot = false;
          if (Stats::restoreBusyNow()) restoreErr = L("Відновлення вже триває.", "A restore is already running.");
          else if (r->contentLength() + 16384 > Stats::fsFree())
            restoreErr = L("Файл завеликий: недостатньо місця у флеші.", "The file is too large: not enough flash space.");
          else if (!(restoreFile = LittleFS.open(Stats::RESTORE_TMP, "w")))
            restoreErr = L("Не вдалося створити тимчасовий файл.", "Could not create a temporary file.");
        }
        if (restoreErr) return;
        if (restoreFile.write(data, len) != len) {
          restoreErr = L("Помилка запису у флеш.", "Flash write error.");
          restoreFile.close();
          LittleFS.remove(Stats::RESTORE_TMP);
          return;
        }
        if (final) {
          restoreFile.close();
          restoreGot = true;
        }
      });
  server.on("/api/stats.csv", HTTP_GET, [](AsyncWebServerRequest* r) {
    auto cur = std::make_shared<Stats::CsvCursor>();
    cur->b = battery(r);
    cur->events = r->hasParam("type") && r->getParam("type")->value() == "events";
    AsyncWebServerResponse* res = r->beginChunkedResponse(
        "text/csv; charset=utf-8",
        [cur](uint8_t* buf, size_t maxLen, size_t) -> size_t { return Stats::csvChunk(*cur, buf, maxLen); });
    String fn = String(cur->events ? L("jkbms-perehody-", "jkbms-transitions-") : L("jkbms-dni-", "jkbms-days-")) + "bat" +
                String(cur->b + 1) + ".csv";
    res->addHeader("Content-Disposition", "attachment; filename=\"" + fn + "\"");
    r->send(res);
  });
  server.on("/api/time", HTTP_POST, [](AsyncWebServerRequest* r) {
    uint64_t ms = strtoull(arg(r, "ms").c_str(), nullptr, 10);
    bool set = Stats::setTimeFromBrowser(ms);
    JsonDocument doc;
    doc["ok"] = true;
    doc["set"] = set;
    sendJson(r, doc);
  });
  server.on("/app.css", HTTP_GET, [](AsyncWebServerRequest* r) {
    AsyncWebServerResponse* res = r->beginResponse(200, "text/css", (const uint8_t*)APP_CSS, strlen(APP_CSS));
    // сторінки посилаються на /app.css?v=<версія прошивки> - браузер може кешувати стилі довго
    res->addHeader("Cache-Control", r->hasParam("v") ? "public, max-age=31536000, immutable" : "no-cache");
    r->send(res);
  });

  // Мова сторінок: /lang.js - поточна мова (без кешу, змінюється в налаштуваннях),
  // /i18n.js?v=<версія> - словник і перекладач (кешується довго, як стилі).
  server.on("/lang.js", HTTP_GET, [](AsyncWebServerRequest* r) {
    AsyncWebServerResponse* res = r->beginResponse(200, "application/javascript",
                                                   Settings::lang() == LANG_EN ? "window.LANG=\"en\";" : "window.LANG=\"uk\";");
    res->addHeader("Cache-Control", "no-store");
    r->send(res);
  });
  server.on("/i18n.js", HTTP_GET, [](AsyncWebServerRequest* r) {
    AsyncWebServerResponse* res =
        r->beginResponse(200, "application/javascript", (const uint8_t*)I18N_JS, strlen(I18N_JS));
    res->addHeader("Cache-Control", r->hasParam("v") ? "public, max-age=31536000, immutable" : "no-cache");
    r->send(res);
  });
  // Значок вкладки браузера і значок для головного екрана телефона
  server.on("/icon.svg", HTTP_GET, [](AsyncWebServerRequest* r) {
    AsyncWebServerResponse* res = r->beginResponse(200, "image/svg+xml", (const uint8_t*)ICON_SVG, strlen(ICON_SVG));
    res->addHeader("Cache-Control", "public, max-age=604800");
    r->send(res);
  });
  auto png = [](const uint8_t* data, size_t len) {
    return [data, len](AsyncWebServerRequest* r) {
      AsyncWebServerResponse* res = r->beginResponse(200, "image/png", data, len);
      res->addHeader("Cache-Control", "public, max-age=604800");
      r->send(res);
    };
  };
  server.on("/favicon.png", HTTP_GET, png(ICON_PNG32, ICON_PNG32_LEN));
  server.on("/favicon.ico", HTTP_GET, png(ICON_PNG32, ICON_PNG32_LEN));  // браузери просять його самі
  server.on("/apple-touch-icon.png", HTTP_GET, png(ICON_PNG180, ICON_PNG180_LEN));
  server.on("/api/config/lang", HTTP_POST, [](AsyncWebServerRequest* r) {
    const uint8_t lang = arg(r, "lang") == "en" ? LANG_EN : LANG_UK;
    Settings::update([&](Config& c) { c.lang = lang; });
    Mqtt::refreshBatteries();  // назви батарей за замовчуванням («Battery 2») - нові назви пристроїв у HA
    sendOk(r, L("Мову змінено.", "Language changed."));
  });

  // Усі увімкнені батареї одним запитом (головна сторінка в режимі «Поруч»).
  server.on("/api/all", HTTP_GET, [](AsyncWebServerRequest* r) {
    JsonDocument doc;
    Jk::listJson(doc["list"].to<JsonArray>());
    JsonArray bats = doc["bats"].to<JsonArray>();
    for (uint8_t b = 0; b < BMS_COUNT; b++) {
      if (!Jk::enabled(b)) continue;
      JsonDocument one;
      Jk::dataJson(b, one);
      Stats::todayJson(b, one["today"].to<JsonObject>());
      bats.add(one);
    }
    sendJson(r, doc);
  });
  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest* r) {
    JsonDocument doc;
    uint8_t b = battery(r);
    Jk::dataJson(b, doc);
    Jk::listJson(doc["list"].to<JsonArray>());  // для вкладок батарей
    Stats::todayJson(b, doc["today"].to<JsonObject>());
    sendJson(r, doc);
  });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/config", HTTP_GET, handleConfig);
  server.on("/api/raw", HTTP_GET, [](AsyncWebServerRequest* r) {
    r->send(200, "text/plain; charset=utf-8", Jk::rawHex(battery(r)));
  });

  server.on("/api/wifi/scan", HTTP_GET, [](AsyncWebServerRequest* r) {
    if (r->hasParam("start")) Net::startScan();
    JsonDocument doc;
    Net::scanJson(doc);
    if (r->hasParam("start")) doc["running"] = true;
    sendJson(r, doc);
  });
  server.on("/api/ble/scan", HTTP_GET, [](AsyncWebServerRequest* r) {
    if (r->hasParam("start")) Jk::requestScan();
    JsonDocument doc;
    Jk::scanJson(doc);
    sendJson(r, doc);
  });

  server.on("/api/config/wifi", HTTP_POST, handleSaveWifi);
  server.on("/api/config/bms", HTTP_POST, handleSaveBms);
  server.on("/api/config/mqtt", HTTP_POST, handleSaveMqtt);
  server.on("/api/config/system", HTTP_POST, handleSaveSystem);
  server.on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest* r) {
    sendOk(r, L("Перезавантаження...", "Restarting..."));
    scheduleReboot(800);
  });
  server.on("/api/reset", HTTP_POST, [](AsyncWebServerRequest* r) {
    Settings::factoryReset();
    sendOk(r, L("Налаштування скинуто. Підключіться до точки доступу пристрою.", "Settings reset. Connect to the device's access point."));
    scheduleReboot(1000);
  });
  server.on(
      "/update", HTTP_POST,
      [](AsyncWebServerRequest* r) {
        JsonDocument doc;
        doc["ok"] = otaOk;
        doc["msg"] = otaOk ? L("Прошивку оновлено. Перезавантаження...", "Firmware updated. Restarting...") : otaMsg ? otaMsg : L("Помилка оновлення прошивки", "Firmware update failed");
        sendJson(r, doc, otaOk ? 200 : 500);
        if (otaOk) scheduleReboot(1000);
      },
      handleOtaUpload);

  server.onNotFound([](AsyncWebServerRequest* r) {
    if (captiveRedirect(r)) return;
    r->send(404, "text/plain", "Not found");
  });

  server.begin();
}

void loop() {
  if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) {
    Stats::flush();  // не втрачати облік з останніх хвилин
    Serial.println("[sys] restart");
    delay(100);
    ESP.restart();
  }
}

}  // namespace Web
