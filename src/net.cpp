#include "net.h"
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <algorithm>
#include <vector>
#include "config.h"
#include "settings.h"

namespace {
const IPAddress AP_IP(192, 168, 4, 1);
DNSServer dns;
bool ap = false;
bool wasSta = false;
bool mdns = false;
bool ntpStarted = false;
uint32_t staUpAt = 0, staLostAt = 0, lastRetry = 0, lastReconnect = 0;
String ssid, pass, host, apName;
uint8_t txPower = WIFI_TX_DEFAULT;
volatile uint8_t lastReason = 0;      // причина останнього розриву (wifi_err_reason_t)
volatile uint32_t disconnects = 0;

uint8_t validTx(uint8_t v) {
  const uint8_t ok[] = {78, 76, 74, 68, 60, 52, 44, 34, 28, 20, 8};  // значення wifi_power_t
  for (uint8_t x : ok)
    if (x == v) return v;
  return WIFI_TX_DEFAULT;
}

// Після кожної зміни режиму: потужність передавача (знижена - для стабільності ESP32-C3 SuperMini).
void applyRadio() {
  if (!WiFi.setTxPower((wifi_power_t)txPower)) Serial.println("[net] failed to set Wi-Fi TX power");
}

void beginSta() {
  WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);          // також старі роутери з WPA
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);       // повне сканування: у mesh-мережі вибирається найсильніша точка
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  WiFi.begin(ssid.c_str(), pass.c_str());
  lastReconnect = millis();
}

void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint8_t r = info.wifi_sta_disconnected.reason;
    if (r == WIFI_REASON_ASSOC_LEAVE) return;  // це наш власний disconnect() - справжню причину не затираємо
    lastReason = r;
    disconnects++;
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    lastReason = 0;
  }
}

const char* reasonText(uint8_t r) {
  switch (r) {
    case 0: return "";
    case WIFI_REASON_NO_AP_FOUND: return L("мережу не знайдено: далеко від роутера, неправильна назва або мережа лише 5 ГГц", "network not found: too far from the router, wrong name or a 5 GHz-only network");
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_AUTH_EXPIRE: return L("роутер не прийняв пароль (неправильний пароль або тип захисту WPA3)", "the router rejected the password (wrong password or WPA3-only security)");
    case WIFI_REASON_BEACON_TIMEOUT: return L("зв'язок втрачено: слабкий сигнал", "connection lost: weak signal");
    case WIFI_REASON_ASSOC_FAIL:
    case WIFI_REASON_ASSOC_EXPIRE:
    case WIFI_REASON_ASSOC_TOOMANY: return L("роутер відхилив підключення", "the router refused the connection");
    case WIFI_REASON_ASSOC_LEAVE: return L("відключено самим пристроєм", "disconnected by the device");
    case WIFI_REASON_CONNECTION_FAIL: return L("не вдалося підключитися", "could not connect");
    default: return L("інша помилка", "other error");
  }
}

void startAP() {
  if (ap) return;
  WiFi.mode(WIFI_AP_STA);  // STA потрібен для сканування мереж
  applyRadio();
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(apName.c_str());  // без пароля
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", AP_IP);  // усі домени -> 192.168.4.1 (captive portal)
  ap = true;
  Serial.printf("[net] access point \"%s\" -> http://192.168.4.1\n", apName.c_str());
}

void stopAP() {
  if (!ap) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  applyRadio();
  ap = false;
  Serial.println("[net] access point stopped");
}

void startMdns() {
  if (mdns) return;
  if (MDNS.begin(host.c_str())) {
    MDNS.addService("http", "tcp", 80);
    mdns = true;
  }
}
}  // namespace

namespace Net {

void begin() {
  Config c = Settings::get();
  ssid = c.wifiSsid;
  pass = c.wifiPass;
  host = c.hostname;
  apName = Settings::apSsid();
  txPower = validTx(c.wifiTx);

  WiFi.persistent(false);
  WiFi.onEvent(onWifiEvent);
  WiFi.setHostname(host.c_str());  // до WiFi.mode()
  // Увага: WiFi.setSleep(false) разом з BLE на ESP32 заборонено (coexistence потребує modem sleep).

  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    applyRadio();
    WiFi.setAutoReconnect(true);
    beginSta();
    Serial.printf("[net] connecting to \"%s\" (TX power %.1f dBm)", ssid.c_str(), txPower / 4.0f);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_CONNECT_TIMEOUT_MS) {
      delay(250);
      Serial.print('.');
    }
    Serial.println();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.printf("[net] connection failed: %s (code %u)\n", reasonText(lastReason), lastReason);
      WiFi.setAutoReconnect(false);
      WiFi.disconnect();
      startAP();
      lastRetry = millis();
    }
  } else {
    startAP();
  }
}

void loop() {
  if (ap) dns.processNextRequest();

  uint32_t now = millis();
  bool sta = WiFi.status() == WL_CONNECTED;
  if (sta && !wasSta) {
    staUpAt = now;
    staLostAt = 0;
    WiFi.setAutoReconnect(true);
    startMdns();
    if (!ntpStarted) {  // синхронізація часу для статистики; далі SNTP оновлює сам раз на годину
      configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
      ntpStarted = true;
    }
    Serial.printf("[net] Wi-Fi: %s, IP %s, http://%s.local\n", ssid.c_str(), WiFi.localIP().toString().c_str(),
                  host.c_str());
  }
  if (!sta && wasSta) {
    staLostAt = now;
    lastReconnect = now;
    Serial.printf("[net] Wi-Fi lost: %s (code %u)\n", reasonText(lastReason), lastReason);
  }
  wasSta = sta;

  if (sta) {
    // AP ще хвилину живе, щоб користувач побачив нову адресу на сторінці налаштувань
    if (ap && now - staUpAt > AP_LINGER_MS && WiFi.softAPgetStationNum() == 0) stopAP();
  } else if (ssid.length()) {
    // Ядро Arduino саме перепідключається не за всіх причин розриву (наприклад, після перезапуску роутера) -
    // тому поки не ввімкнулась точка доступу, пробуємо самі кожні WIFI_RECONNECT_MS.
    if (!ap && now - lastReconnect > WIFI_RECONNECT_MS) {
      Serial.println("[net] reconnecting to Wi-Fi");
      WiFi.disconnect();
      beginSta();
    }
    if (!ap && staLostAt && now - staLostAt > WIFI_LOST_AP_DELAY_MS) {
      WiFi.setAutoReconnect(false);  // інакше постійний пошук мережі заважає роботі AP
      WiFi.disconnect();
      startAP();
      lastRetry = now;
    }
    if (ap && WiFi.softAPgetStationNum() == 0 && now - lastRetry > WIFI_RETRY_IN_AP_MS) {
      lastRetry = now;
      Serial.println("[net] retrying Wi-Fi connection");
      beginSta();
    }
  }
}

bool apActive() { return ap; }
bool staConnected() { return WiFi.status() == WL_CONNECTED; }

void startScan() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  WiFi.scanDelete();
  if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
  WiFi.scanNetworks(true, false);
}

void scanJson(JsonDocument& doc) {
  int n = WiFi.scanComplete();
  doc["running"] = n == WIFI_SCAN_RUNNING;
  JsonArray arr = doc["networks"].to<JsonArray>();
  if (n <= 0) return;

  struct WNet { String ssid; int rssi; bool open; };
  std::vector<WNet> list;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.isEmpty()) continue;
    int r = WiFi.RSSI(i);
    auto it = std::find_if(list.begin(), list.end(), [&](const WNet& x) { return x.ssid == s; });
    if (it != list.end()) {
      if (r > it->rssi) it->rssi = r;
      continue;
    }
    list.push_back({s, r, WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
  }
  std::sort(list.begin(), list.end(), [](const WNet& a, const WNet& b) { return a.rssi > b.rssi; });
  for (auto& x : list) {
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = x.ssid;
    o["rssi"] = x.rssi;
    o["open"] = x.open;
  }
}

void statusJson(JsonObject o) {
  bool sta = WiFi.status() == WL_CONNECTED;
  o["ssid"] = ssid;
  o["connected"] = sta;
  o["ip"] = sta ? WiFi.localIP().toString() : String();
  o["rssi"] = sta ? WiFi.RSSI() : 0;
  o["host"] = host;
  o["ap"] = ap;
  o["ap_ssid"] = apName;
  o["ap_ip"] = ap ? WiFi.softAPIP().toString() : String();
  o["ap_clients"] = ap ? WiFi.softAPgetStationNum() : 0;
  o["tx"] = txPower;
  if (!sta && lastReason) {
    o["reason"] = reasonText(lastReason);
    o["reason_code"] = (uint8_t)lastReason;
  }
  o["disconnects"] = (uint32_t)disconnects;
}

}  // namespace Net
