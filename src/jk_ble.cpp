// Протокол JK02 по BLE. Розкладка кадрів звірена з syssi/esphome-jk-bms (components/jk_bms_ble)
// та fl4p/batmon-ha. Сервіс 0xFFE0, характеристика 0xFFE1 (notify + write without response).
//
// Запит (20 байт):  AA 55 90 EB | cmd | len | value(4, LE) | 0 x 9 | crc(сума байтів 0..18)
//   0x97 - інформація про пристрій, 0x96 - потік даних комірок.
// Відповідь (300 байт, приходить кількома нотифікаціями): 55 AA EB 90 | type | counter | ... | crc
//   type 0x01 - налаштування, 0x02 - дані комірок, 0x03 - інформація про пристрій.

#include "jk_ble.h"
#include <HardwareSerial.h>
#include <soc/soc_caps.h>
#include <NimBLEDevice.h>
#include "jk_uart_proto.h"
#include <algorithm>
#include <vector>
#include "settings.h"

#define NUM(x, d) serialized(String((x), (d)))

namespace {

const NimBLEUUID SVC_UUID((uint16_t)0xFFE0);
const NimBLEUUID CHR_UUID((uint16_t)0xFFE1);
constexpr uint8_t CMD_CELL_INFO = 0x96;
constexpr uint8_t CMD_DEVICE_INFO = 0x97;
constexpr size_t FRAME_SIZE = 300;
constexpr size_t RX_MAX = 420;

const char* const ERR_EN[32] = {
    "Wire resistance", "MOSFET overtemperature", "Cell count is not equal to settings", "",
    "Battery is fully charged", "Battery pack overvoltage", "Charge overcurrent", "Charge short circuit",
    "Charge overtemperature", "Charge undertemperature", "Coprocessor communication error", "Cell undervoltage",
    "Battery pack undervoltage", "Discharge overcurrent", "Discharge short circuit", "Discharge overtemperature",
    "Charging MOSFET abnormal", "Discharging MOSFET abnormal", "GPS disconnected", "Modify password in time",
    "Discharge on failed", "Battery overtemperature", "Temperature sensor anomaly", "PL module anomaly",
    "SCP release failed", "Discharge OCP II", "Discharge OCP III", "Discharge undertemperature alarm",
    "GPS remote lock", "", "", ""};

enum State : uint8_t {
  ST_IDLE, ST_DISABLED, ST_SCANNING, ST_NO_DEVICE, ST_CONNECTING, ST_CONNECTED, ST_FAILED, ST_NO_ANSWER, ST_NO_PORT
};

struct ScanItem {
  String addr;
  String name;
  uint8_t type;
  int rssi;
  bool jk;
};

struct Slot {
  // --- прийом нотифікацій (виконується в задачі NimBLE host, під rxMux) ---
  uint8_t rxBuf[RX_MAX];
  size_t rxLen = 0;
  uint8_t pending[FRAME_SIZE];
  bool pendingReady = false;
  volatile uint32_t crcErrors = 0;

  // --- спільний стан (під mtx) ---
  BmsData data;
  uint8_t rawCells[FRAME_SIZE];
  uint8_t rawInfo[FRAME_SIZE];
  bool rawCellsValid = false, rawInfoValid = false;
  bool enabled = false;
  String targetMac;
  uint8_t targetType = 0;
  uint8_t cfgProto = PROTO_AUTO;
  bool targetChanged = true;
  char curAddr[18] = "";  // з ким працюємо зараз

  // --- UART (порт GPS) ---
  uint8_t iface = IFACE_BLE;
  uint8_t rxPin = 0, txPin = 0;
  HardwareSerial* port = nullptr;
  JkUart::Assembler* uasm = nullptr;
  uint8_t* rawUart = nullptr;  // останній кадр UART (під mtx)
  size_t rawUartLen = 0;
  uint32_t uLastReq = 0, uLastGood = 0;
  bool uAwait = false;
  volatile uint32_t uTimeouts = 0;

  // --- стан BLE-задачі ---
  NimBLEClient* client = nullptr;
  NimBLERemoteCharacteristic* volatile chrW = nullptr;
  NimBLERemoteCharacteristic* volatile chrN = nullptr;
  volatile State state = ST_IDLE;
  volatile bool connected = false;
  volatile bool autoMode = true;
  volatile int rssi = 0;
  volatile uint32_t frames = 0;
  bool autoNoDevice = false;
  uint8_t failCount = 0;
  volatile uint8_t activeProto = PROTO_AUTO;
  uint32_t lastAttempt = 0, connectedAt = 0, lastAnyFrame = 0, lastCellFrame = 0, cellReqAt = 0, lastRssiAt = 0;
  bool cellReqSent = false, infoThisConn = false;
};

portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
SemaphoreHandle_t mtx = nullptr;
Slot slots[BMS_COUNT];
std::vector<ScanItem> scanList;  // під mtx
volatile bool scanning = false;
bool bleOn = false;  // NimBLE запускається, лише якщо хоч одна батарея працює через Bluetooth
volatile bool scanReq = false;
volatile uint32_t scanDoneAt = 0;

inline uint16_t get16(const uint8_t* f, size_t i) { return (uint16_t)f[i] | ((uint16_t)f[i + 1] << 8); }
inline uint32_t get32(const uint8_t* f, size_t i) { return (uint32_t)get16(f, i) | ((uint32_t)get16(f, i + 2) << 16); }
inline int16_t s16(const uint8_t* f, size_t i) { return (int16_t)get16(f, i); }

uint8_t sum8(const uint8_t* d, size_t n) {
  uint8_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return s;
}

void lock() { xSemaphoreTake(mtx, portMAX_DELAY); }
void unlock() { xSemaphoreGive(mtx); }

const char* protoName(uint8_t p) {
  switch (p) {
    case PROTO_JK02_24S: return "JK02_24S";
    case PROTO_JK02_32S: return "JK02_32S";
    default: return "auto";
  }
}

const char* stateText(State st) {
  switch (st) {
    case ST_DISABLED: return L("Вимкнено", "Disabled");
    case ST_SCANNING: return L("Пошук BMS", "Searching for BMS");
    case ST_NO_DEVICE: return L("BMS не знайдено", "BMS not found");
    case ST_CONNECTING: return L("Підключення", "Connecting");
    case ST_CONNECTED: return L("Підключено", "Connected");
    case ST_FAILED: return L("Помилка підключення", "Connection failed");
    case ST_NO_ANSWER: return L("Немає відповіді від BMS", "No response from BMS");
    case ST_NO_PORT: return L("Немає вільного UART", "No free UART");
    default: return L("Очікування", "Waiting");
  }
}

void copyStr(char* dst, size_t dstSize, const uint8_t* src, size_t maxLen) {
  size_t n = 0;
  while (n < maxLen && n < dstSize - 1 && src[n] != 0) {
    dst[n] = (src[n] >= 32 && src[n] < 127) ? (char)src[n] : '?';
    n++;
  }
  dst[n] = 0;
}

// ---------------- Прийом ----------------
void onNotify(NimBLERemoteCharacteristic* chr, uint8_t* p, size_t len, bool) {
  if (len == 0 || len > RX_MAX) return;
  Slot* s = nullptr;
  for (auto& x : slots)
    if (x.chrN == chr) { s = &x; break; }
  if (!s) return;
  portENTER_CRITICAL(&rxMux);
  if (len >= 4 && p[0] == 0x55 && p[1] == 0xAA && p[2] == 0xEB && p[3] == 0x90) s->rxLen = 0;  // новий кадр
  if (s->rxLen + len > RX_MAX) s->rxLen = 0;
  memcpy(s->rxBuf + s->rxLen, p, len);
  s->rxLen += len;
  if (s->rxLen >= FRAME_SIZE) {
    // Навіть якщо кадр 320 байт, CRC завжди на позиції 299.
    if (s->rxBuf[0] == 0x55 && s->rxBuf[1] == 0xAA && sum8(s->rxBuf, FRAME_SIZE - 1) == s->rxBuf[FRAME_SIZE - 1]) {
      memcpy(s->pending, s->rxBuf, FRAME_SIZE);
      s->pendingReady = true;
    } else {
      s->crcErrors++;
    }
    s->rxLen = 0;
  }
  portEXIT_CRITICAL(&rxMux);
}

bool sendCmd(Slot& s, uint8_t cmd, uint32_t value = 0, uint8_t len = 0) {
  NimBLERemoteCharacteristic* w = s.chrW;
  if (!w) return false;
  uint8_t f[20] = {0xAA, 0x55, 0x90, 0xEB, cmd, len,
                   (uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24)};
  f[19] = sum8(f, 19);
  bool withResponse = !w->canWriteNoResponse();
  bool ok = w->writeValue(f, sizeof(f), withResponse);
  log_i("[%u] cmd 0x%02X -> %s", (unsigned)(&s - slots), cmd, ok ? "ok" : "FAIL");
  return ok;
}

// ---------------- Декодування ----------------
float sumCells(const uint8_t* f, uint8_t off, uint8_t n) {
  uint32_t mask = get32(f, 54 + off);
  float s = 0;
  uint8_t cnt = 0;
  for (uint8_t i = 0; i < n; i++)
    if (mask & (1UL << i)) { s += get16(f, 6 + 2 * i) * 0.001f; cnt++; }
  return cnt ? s : -1.0f;
}

// Визначення варіанту кадру за даними: сума напруг комірок має збігатися з напругою батареї.
uint8_t detectProto(const uint8_t* f) {
  float v32 = get32(f, 118 + 32) * 0.001f, s32 = sumCells(f, 16, 32);
  float v24 = get32(f, 118) * 0.001f, s24 = sumCells(f, 0, 24);
  bool ok32 = s32 > 1 && v32 > 1 && fabsf(s32 - v32) < v32 * 0.05f;
  bool ok24 = s24 > 1 && v24 > 1 && fabsf(s24 - v24) < v24 * 0.05f;
  if (ok32 && !ok24) return PROTO_JK02_32S;
  if (ok24 && !ok32) return PROTO_JK02_24S;
  return PROTO_AUTO;
}

void decodeInfo(Slot& s, const uint8_t* f) {
  lock();
  BmsData& d = s.data;
  copyStr(d.model, sizeof(d.model), f + 6, 16);
  copyStr(d.hwVer, sizeof(d.hwVer), f + 22, 8);
  copyStr(d.swVer, sizeof(d.swVer), f + 30, 8);
  d.powerOnCount = get32(f, 42);
  copyStr(d.devName, sizeof(d.devName), f + 46, 16);
  if (f[78]) {
    d.mfgDate[0] = '2';
    d.mfgDate[1] = '0';
    copyStr(d.mfgDate + 2, sizeof(d.mfgDate) - 2, f + 78, 6);
  } else {
    d.mfgDate[0] = 0;
  }
  copyStr(d.serial, sizeof(d.serial), f + 86, 11);
  d.infoValid = true;
  memcpy(s.rawInfo, f, FRAME_SIZE);
  s.rawInfoValid = true;
  log_i("[%u] device: %s HW %s SW %s", (unsigned)(&s - slots), d.model, d.hwVer, d.swVer);
  unlock();
  s.infoThisConn = true;
}

void decodeCells(Slot& s, const uint8_t* f) {
  BmsData t;
  lock();
  t = s.data;
  unlock();

  if (s.activeProto == PROTO_AUTO) {
    uint8_t p = detectProto(f);
    if (p == PROTO_AUTO) {
      // Дані неоднозначні (наприклад, батарея відключена) - беремо за версією заліза.
      int hw = t.infoValid ? atoi(t.hwVer) : 11;
      p = hw >= 11 ? PROTO_JK02_32S : PROTO_JK02_24S;
    }
    s.activeProto = p;
    log_i("[%u] protocol: %s", (unsigned)(&s - slots), protoName(p));
  }
  const bool is32 = s.activeProto == PROTO_JK02_32S;
  const uint8_t n = is32 ? 32 : 24;
  uint8_t off = is32 ? 16 : 0;

  uint32_t mask = get32(f, 54 + off);
  uint8_t count = 0;
  for (uint8_t i = 0; i < n; i++)
    if (mask & (1UL << i)) count = i + 1;
  if (count == 0)  // запасний варіант: до останньої ненульової напруги
    for (uint8_t i = 0; i < n; i++)
      if (get16(f, 6 + 2 * i)) count = i + 1;
  if (count > BMS_MAX_CELLS) count = BMS_MAX_CELLS;

  t.cellCount = count;
  float sum = 0, vmax = -1, vmin = 100;
  uint8_t imax = 0, imin = 0, used = 0;
  for (uint8_t i = 0; i < BMS_MAX_CELLS; i++) {
    if (i < count) {
      t.cellV[i] = get16(f, 6 + 2 * i) * 0.001f;
      t.cellR[i] = get16(f, 64 + off + 2 * i) * 0.001f;
      float v = t.cellV[i];
      if (v > 0) {
        sum += v;
        used++;
        if (v > vmax) { vmax = v; imax = i + 1; }
        if (v < vmin) { vmin = v; imin = i + 1; }
      }
    } else {
      t.cellV[i] = 0;
      t.cellR[i] = 0;
    }
  }
  t.cellAvg = used ? sum / used : 0;
  t.cellMax = used ? vmax : 0;
  t.cellMin = used ? vmin : 0;
  t.cellDelta = used ? vmax - vmin : 0;
  t.cellMaxIdx = imax;
  t.cellMinIdx = imin;

  off *= 2;  // після блоку опорів зсув подвоюється (як у оригінальному протоколі)
  if (is32) t.tMos = s16(f, 112 + off) * 0.1f;
  t.voltage = get32(f, 118 + off) * 0.001f;
  t.current = (int32_t)get32(f, 126 + off) * 0.001f;
  t.power = t.voltage * t.current;
  t.t1 = s16(f, 130 + off) * 0.1f;
  t.t2 = s16(f, 132 + off) * 0.1f;
  if (is32) {
    t.errors = get32(f, 134 + off);
  } else {
    t.tMos = s16(f, 134 + off) * 0.1f;
    t.errors = get16(f, 136 + off);
  }
  t.balanceCurrent = s16(f, 138 + off) * 0.001f;
  t.balanceAction = f[140 + off];
  t.balancing = t.balanceAction != 0;
  t.soc = f[141 + off];
  t.capRemain = get32(f, 142 + off) * 0.001f;
  t.capNominal = get32(f, 146 + off) * 0.001f;
  t.cycles = get32(f, 150 + off);
  t.cycleCapacity = get32(f, 154 + off) * 0.001f;
  t.soh = f[158 + off];
  t.runtime = get32(f, 162 + off);
  t.chargeOn = f[166 + off] != 0;
  t.dischargeOn = f[167 + off] != 0;
  t.precharge = f[168 + off] != 0;
  t.heating = f[183 + off] != 0;
  t.proto = s.activeProto;
  t.hasData = true;
  t.lastUpdate = millis();

  lock();
  // інформацію про пристрій могли оновити паралельно - зберігаємо її
  const BmsData& o = s.data;
  memcpy(t.model, o.model, sizeof(t.model));
  memcpy(t.hwVer, o.hwVer, sizeof(t.hwVer));
  memcpy(t.swVer, o.swVer, sizeof(t.swVer));
  memcpy(t.serial, o.serial, sizeof(t.serial));
  memcpy(t.mfgDate, o.mfgDate, sizeof(t.mfgDate));
  memcpy(t.devName, o.devName, sizeof(t.devName));
  t.infoValid = o.infoValid;
  t.powerOnCount = o.powerOnCount;
  s.data = t;
  memcpy(s.rawCells, f, FRAME_SIZE);
  s.rawCellsValid = true;
  unlock();
  s.lastCellFrame = millis();
}

void handleFrame(Slot& s, const uint8_t* f) {
  s.frames++;
  s.lastAnyFrame = millis();
  switch (f[4]) {
    case 0x03: decodeInfo(s, f); break;
    case 0x02: decodeCells(s, f); break;
    case 0x01: break;  // кадр налаштувань BMS - не використовується (прошивка лише читає дані)
    default: log_w("unknown frame type 0x%02X", f[4]); break;
  }
}

// ---------------- Пошук ----------------
// Адреса вже закріплена за іншою батареєю (у налаштуваннях або поточним з'єднанням)?
bool takenByOther(uint8_t self, const String& addr) {
  for (uint8_t j = 0; j < BMS_COUNT; j++) {
    if (j == self || !slots[j].enabled || slots[j].iface != IFACE_BLE) continue;
    if (slots[j].targetMac == addr) return true;
    if ((slots[j].connected || slots[j].state == ST_CONNECTING) && addr == slots[j].curAddr) return true;
  }
  return false;
}

// Найсильніший сигнал з назвою JK..., який ще не зайнятий іншою батареєю.
bool pickCandidate(uint8_t self, String& addr, uint8_t& type) {
  int best = -1000;
  lock();
  for (auto& it : scanList) {
    if (!it.jk || !it.name.startsWith("JK") || it.rssi <= best || takenByOther(self, it.addr)) continue;
    best = it.rssi;
    addr = it.addr;
    type = it.type;
  }
  unlock();
  return best > -1000;
}

void dropCandidate(const String& addr) {
  lock();
  scanList.erase(std::remove_if(scanList.begin(), scanList.end(), [&](const ScanItem& x) { return x.addr == addr; }),
                 scanList.end());
  unlock();
}

void onScanDone(NimBLEScanResults res) {
  std::vector<ScanItem> list;
  for (auto it = res.begin(); it != res.end(); ++it) {
    NimBLEAdvertisedDevice* d = *it;
    String name = d->haveName() ? String(d->getName().c_str()) : String();
    bool jk = name.startsWith("JK") || d->isAdvertisingService(SVC_UUID);
    if (name.isEmpty() && !jk) continue;
    list.push_back({String(d->getAddress().toString().c_str()), name, d->getAddress().getType(), d->getRSSI(), jk});
  }
  lock();
  scanList = list;
  unlock();
  // батареї в режимі автопошуку пробують підключитися одразу
  for (auto& s : slots)
    if (s.autoMode && !s.connected) s.lastAttempt = 0;
  scanDoneAt = millis();
  scanning = false;
  log_i("scan done: %u devices", (unsigned)list.size());
}

void startScan() {
  if (!bleOn) return;
  NimBLEScan* sc = NimBLEDevice::getScan();
  if (sc->isScanning()) return;
  sc->setActiveScan(true);
  sc->setInterval(97);
  sc->setWindow(37);
  sc->clearResults();
  scanning = true;
  if (!sc->start(6, onScanDone, false)) scanning = false;
}

// ---------------- З'єднання ----------------
void lost(Slot& s) {
  s.connected = false;
  s.chrW = s.chrN = nullptr;
  s.state = ST_IDLE;
  log_w("[%u] BLE link lost", (unsigned)(&s - slots));
}

void tryConnect(uint8_t i) {
  Slot& s = slots[i];
  String mac;
  uint8_t type;
  lock();
  mac = s.targetMac;
  type = s.targetType;
  s.activeProto = s.cfgProto;
  unlock();

  s.autoMode = mac.isEmpty();
  if (s.autoMode) {
    if (!pickCandidate(i, mac, type)) {
      s.autoNoDevice = true;
      s.state = ST_NO_DEVICE;
      startScan();
      return;
    }
  } else if (s.failCount % 2 == 1) {
    type ^= 1;  // MAC введено вручну: пробуємо обидва типи адреси (public/random) по черзі
  }
  s.autoNoDevice = false;
  s.state = ST_CONNECTING;
  lock();
  strlcpy(s.curAddr, mac.c_str(), sizeof(s.curAddr));
  unlock();

  if (!s.client) {
    s.client = NimBLEDevice::createClient();
    s.client->setConnectTimeout(10);                // секунди (NimBLE 1.4)
    // 30-50 мс: запас ефірного часу для кількох BMS і Wi-Fi на одному радіо; supervision timeout 5 с
    s.client->setConnectionParams(24, 40, 0, 500);
  }
  log_i("[%u] connecting to %s (type %u)", i, mac.c_str(), type);
  if (!s.client->connect(NimBLEAddress(std::string(mac.c_str()), type), true)) {
    s.state = ST_FAILED;
    if (++s.failCount >= 4 && s.autoMode) {  // цей пристрій не відповідає - автопошук бере інший
      dropCandidate(mac);
      s.failCount = 0;
    }
    log_w("[%u] connect failed", i);
    return;
  }

  NimBLERemoteCharacteristic *w = nullptr, *n = nullptr;
  NimBLERemoteService* svc = s.client->getService(SVC_UUID);
  if (svc) {
    // Новий BLE-модуль має дві характеристики FFE1 (окремо write і notify), старий - одну.
    std::vector<NimBLERemoteCharacteristic*>* chars = svc->getCharacteristics(true);
    for (auto* c : *chars) {
      if (c->getUUID() != CHR_UUID) continue;
      if (!n && c->canNotify()) n = c;
      if (!w && (c->canWriteNoResponse() || c->canWrite())) w = c;
    }
  }
  s.chrW = w;
  s.chrN = n;  // до subscribe, щоб onNotify знайшов слот
  if (!n || !w || !n->subscribe(true, onNotify, false)) {
    log_w("[%u] FFE0/FFE1 not found - not a JK BMS?", i);
    s.client->disconnect();
    s.chrW = s.chrN = nullptr;
    s.state = ST_FAILED;
    s.failCount++;
    if (s.autoMode) dropCandidate(mac);
    return;
  }

  portENTER_CRITICAL(&rxMux);
  s.rxLen = 0;
  s.pendingReady = false;
  portEXIT_CRITICAL(&rxMux);

  // Знайдену автопошуком BMS запам'ятовуємо: після перезавантаження «Батарея 1» і «Батарея 2»
  // не поміняються місцями.
  if (s.autoMode) {
    lock();
    s.targetMac = mac;
    s.targetType = type;
    unlock();
    Settings::update([&](Config& c) {
      c.bms[i].mac = mac;
      c.bms[i].addrType = type;
    });
    s.autoMode = false;
    log_i("[%u] auto-detected BMS %s saved", i, mac.c_str());
  }

  s.connected = true;
  s.failCount = 0;
  s.state = ST_CONNECTED;
  s.connectedAt = s.lastAnyFrame = s.lastCellFrame = millis();
  s.cellReqSent = s.infoThisConn = false;
  s.cellReqAt = 0;
  sendCmd(s, CMD_DEVICE_INFO);
}

void step(uint8_t i) {
  Slot& s = slots[i];
  uint32_t now = millis();

  uint8_t f[FRAME_SIZE];
  bool have = false;
  portENTER_CRITICAL(&rxMux);
  if (s.pendingReady) {
    memcpy(f, s.pending, FRAME_SIZE);
    s.pendingReady = false;
    have = true;
  }
  portEXIT_CRITICAL(&rxMux);
  if (have) handleFrame(s, f);

  lock();
  bool en = s.enabled;
  bool changed = s.targetChanged;
  if (!en) s.targetChanged = false;
  unlock();

  bool linkUp = s.client && s.client->isConnected() && s.chrW && s.chrN;
  if (s.connected && !linkUp) lost(s);

  if (!en) {
    if (linkUp) s.client->disconnect();
    s.state = ST_DISABLED;
    s.autoMode = false;
    return;
  }

  if (!linkUp) {
    if (scanning) {
      if (s.state != ST_NO_DEVICE && s.state != ST_FAILED) s.state = ST_SCANNING;
      return;  // NimBLE не підключається під час пошуку
    }
    lock();
    bool force = s.targetChanged;
    s.targetChanged = false;
    unlock();
    uint32_t wait = s.autoNoDevice ? BMS_AUTO_RESCAN_MS : BMS_RECONNECT_MS;
    if (!force && s.lastAttempt && now - s.lastAttempt < wait) return;
    s.lastAttempt = now;
    tryConnect(i);
    return;
  }

  if (changed) {  // користувач обрав іншу BMS - перепідключаємось
    s.client->disconnect();
    return;
  }

  // Після інформації про пристрій (або через 4 с без неї) вмикаємо потік даних комірок.
  if (!s.cellReqSent && (s.infoThisConn || now - s.connectedAt > 4000)) {
    sendCmd(s, CMD_CELL_INFO);
    s.cellReqSent = true;
    s.cellReqAt = now;
  }
  // Потік зупинився - запитуємо повторно.
  if (s.cellReqSent && now - s.lastCellFrame > 10000 && now - s.cellReqAt > 10000) {
    sendCmd(s, CMD_CELL_INFO);
    s.cellReqAt = now;
  }
  // Зовсім тиша - рвемо з'єднання.
  if (now - s.lastAnyFrame > 30000) {
    log_w("[%u] no data for 30 s, disconnecting", i);
    s.client->disconnect();
  }
  if (now - s.lastRssiAt > 5000) {
    s.lastRssiAt = now;
    s.rssi = s.client->getRssi();
  }
}

// ---------------- UART ----------------
void uartStep(uint8_t i) {
  Slot& s = slots[i];
  uint32_t now = millis();
  lock();
  bool en = s.enabled;
  s.targetChanged = false;
  unlock();
  if (!en) {
    s.state = ST_DISABLED;
    s.connected = false;
    return;
  }
  if (!s.port) {
    s.state = ST_NO_PORT;
    return;
  }

  while (s.port->available() > 0) {
    int c = s.port->read();
    if (c < 0) break;
    if (!s.uasm->push((uint8_t)c)) continue;
    BmsData t;
    lock();
    t = s.data;
    unlock();
    if (!JkUart::decode(s.uasm->frame(), s.uasm->length(), t)) continue;
    t.hasData = true;
    t.lastUpdate = millis();
    lock();
    s.data = t;
    s.rawUartLen = s.uasm->length();
    memcpy(s.rawUart, s.uasm->frame(), s.rawUartLen);
    unlock();
    s.frames++;
    s.uLastGood = now;
    s.uAwait = false;
  }
  s.crcErrors = s.uasm->crcErrors;

  if (s.uAwait && now - s.uLastReq > UART_TIMEOUT_MS) {
    s.uAwait = false;
    s.uTimeouts++;
    s.uasm->reset();
  }
  if (!s.uAwait && now - s.uLastReq >= UART_POLL_MS) {
    uint8_t req[JkUart::REQ_LEN];
    JkUart::buildReadAll(req);
    s.port->write(req, sizeof(req));
    s.uLastReq = now;
    s.uAwait = true;
  }
  s.connected = s.uLastGood && now - s.uLastGood < 10000;
  s.state = s.connected ? ST_CONNECTED : ST_NO_ANSWER;
}

void task(void*) {
  for (;;) {
    if (scanReq && !scanning) {
      scanReq = false;
      startScan();
    }
    for (uint8_t i = 0; i < BMS_COUNT; i++) {
      if (slots[i].iface == IFACE_UART) uartStep(i);
      else step(i);
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void fillData(uint8_t i, BmsData& out) {
  lock();
  out = slots[i].data;
  unlock();
  out.ageMs = out.hasData ? millis() - out.lastUpdate : 0;
  out.online = slots[i].connected && out.hasData && out.ageMs < BMS_DATA_TIMEOUT_MS;
}

const char* ifaceName(uint8_t f) { return f == IFACE_UART ? "uart" : "ble"; }

}  // namespace

static_assert(BMS_COUNT >= 1 && BMS_COUNT <= 3, "BMS_COUNT must be 1..3");
static_assert(BMS_COUNT <= CONFIG_BT_NIMBLE_MAX_CONNECTIONS,
              "Raise -DCONFIG_BT_NIMBLE_MAX_CONNECTIONS in platformio.ini to at least BMS_COUNT");

namespace Jk {

void begin() {
  mtx = xSemaphoreCreateMutex();
  Config c = Settings::get();
  // Апаратні UART для батарей. ESP32-S3: UART1 і UART2 (консоль - UART0).
  // ESP32-C3: UART1; другий - UART0, лише коли консоль іде через USB.
  HardwareSerial* freePorts[2] = {&Serial1,
#if SOC_UART_NUM > 2
                                  &Serial2
#elif ARDUINO_USB_CDC_ON_BOOT
                                  &Serial0
#else
                                  nullptr
#endif
  };
  uint8_t nextPort = 0;
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    Slot& s = slots[i];
    s.enabled = c.bms[i].enabled;
    s.iface = c.bms[i].iface == IFACE_UART ? (uint8_t)IFACE_UART : (uint8_t)IFACE_BLE;
    s.targetMac = c.bms[i].mac;
    s.targetType = c.bms[i].addrType;
    s.cfgProto = c.bms[i].proto;
    s.autoMode = s.enabled && s.iface == IFACE_BLE && s.targetMac.isEmpty();
    s.targetChanged = true;
    if (s.iface == IFACE_UART) {
      s.rxPin = c.bms[i].rxPin;
      s.txPin = c.bms[i].txPin;
      s.autoMode = false;
      s.uasm = new JkUart::Assembler();
      s.rawUart = new uint8_t[JkUart::MAX_FRAME];
      HardwareSerial* port = nextPort < 2 ? freePorts[nextPort++] : nullptr;
      if (port && s.enabled) {
        port->setRxBufferSize(1024);
        port->begin(UART_BAUD, SERIAL_8N1, s.rxPin, s.txPin);
        s.port = port;
        log_i("[%u] UART RX=%u TX=%u", i, s.rxPin, s.txPin);
      }
    } else {
      bleOn = true;
    }
  }

  if (bleOn) {
    NimBLEDevice::init("");
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);
    NimBLEDevice::setMTU(247);
  }
  xTaskCreate(task, "jk_ble", 8192, nullptr, 2, nullptr);
}

bool enabled(uint8_t i) { return i < BMS_COUNT && slots[i].enabled; }

void setTarget(uint8_t i, bool en, const String& mac, uint8_t addrType, uint8_t proto) {
  if (i >= BMS_COUNT) return;
  Slot& s = slots[i];
  lock();
  bool same = s.enabled == en && s.targetMac == mac && s.targetType == addrType && s.cfgProto == proto;
  s.enabled = en;
  s.targetMac = mac;
  s.targetType = addrType;
  s.cfgProto = proto;
  if (!same) {
    s.targetChanged = true;
    s.data = BmsData();
    s.rawCellsValid = s.rawInfoValid = false;
  }
  unlock();
  if (!same) {
    s.autoMode = en && s.iface == IFACE_BLE && mac.isEmpty();
    s.failCount = 0;
  }
}

uint32_t sampleTime(uint8_t i) {
  if (i >= BMS_COUNT) return 0;
  lock();
  uint32_t t = slots[i].data.hasData ? slots[i].data.lastUpdate : 0;
  unlock();
  return t;
}

uint8_t iface(uint8_t i) { return i < BMS_COUNT ? slots[i].iface : (uint8_t)IFACE_BLE; }

bool uartAvailable(uint8_t count) {
#if SOC_UART_NUM > 2 || ARDUINO_USB_CDC_ON_BOOT
  return count <= 2;
#else
  return count <= 1;
#endif
}

void requestScan() { scanReq = true; }

void snapshot(uint8_t i, BmsData& out) {
  if (i >= BMS_COUNT) { out = BmsData(); return; }
  fillData(i, out);
}

bool allConnected() {
  for (auto& s : slots)
    if (s.enabled && !s.connected) return false;
  return true;
}

const char* errorName(uint8_t src, uint8_t bit) {
  if (src == IFACE_UART) return JkUart::alarmName(bit);
  return bit < 32 ? ERR_EN[bit] : "";
}

void scanJson(JsonDocument& doc) {
  doc["ble"] = bleOn;
  doc["scanning"] = bleOn && (scanning || scanReq);
  JsonArray arr = doc["devices"].to<JsonArray>();
  lock();
  std::vector<ScanItem> list = scanList;
  String used[BMS_COUNT];
  for (uint8_t j = 0; j < BMS_COUNT; j++)
    if (slots[j].enabled) used[j] = slots[j].targetMac.length() ? slots[j].targetMac : String(slots[j].curAddr);
  unlock();
  // спочатку JK, далі за рівнем сигналу
  std::sort(list.begin(), list.end(), [](const ScanItem& a, const ScanItem& b) {
    if (a.jk != b.jk) return a.jk;
    return a.rssi > b.rssi;
  });
  for (auto& it : list) {
    JsonObject o = arr.add<JsonObject>();
    o["addr"] = it.addr;
    o["name"] = it.name;
    o["type"] = it.type;
    o["rssi"] = it.rssi;
    o["jk"] = it.jk;
    int slot = -1;
    for (uint8_t j = 0; j < BMS_COUNT; j++)
      if (used[j].length() && used[j] == it.addr) slot = j;
    o["slot"] = slot;  // за якою батареєю вже закріплений пристрій
  }
}

void statusJson(JsonArray arr) {
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    Slot& s = slots[i];
    JsonObject o = arr.add<JsonObject>();
    lock();
    String addr = s.curAddr;
    bool en = s.enabled;
    unlock();
    o["en"] = en;
    o["iface"] = ifaceName(s.iface);
    if (s.iface == IFACE_UART) {
      o["rx"] = s.rxPin;
      o["tx"] = s.txPin;
      o["timeouts"] = (uint32_t)s.uTimeouts;
    }
    o["state"] = stateText(s.state);
    o["connected"] = (bool)s.connected;
    o["auto"] = (bool)s.autoMode;
    o["addr"] = addr;
    o["proto"] = protoName(s.activeProto);
    o["rssi"] = s.connected && s.iface == IFACE_BLE ? (int)s.rssi : 0;
    o["frames"] = (uint32_t)s.frames;
    o["crc_err"] = (uint32_t)s.crcErrors;
  }
}

void listJson(JsonArray arr) {
  Config c = Settings::get();
  for (uint8_t i = 0; i < BMS_COUNT; i++) {
    BmsData d;
    fillData(i, d);
    JsonObject o = arr.add<JsonObject>();
    o["name"] = c.bms[i].name;
    o["en"] = slots[i].enabled;
    o["online"] = d.online;
    if (d.hasData) {
      o["soc"] = d.soc;
      o["i"] = NUM(d.current, 2);
    }
  }
}

void dataJson(uint8_t i, JsonDocument& doc) {
  if (i >= BMS_COUNT) i = 0;
  Slot& s = slots[i];
  BmsData d;
  fillData(i, d);
  lock();
  String addr = s.curAddr;
  unlock();
  doc["b"] = i;
  doc["name"] = Settings::get().bms[i].name;
  doc["en"] = s.enabled;
  doc["online"] = d.online;
  doc["has_data"] = d.hasData;
  doc["age"] = d.ageMs;
  doc["state"] = stateText(s.state);
  doc["src"] = ifaceName(s.iface);
  if (s.iface == IFACE_UART) {
    doc["addr"] = String("UART RX ") + s.rxPin + ", TX " + s.txPin;
    doc["proto"] = "UART";
  } else {
    doc["addr"] = addr;
    doc["proto"] = protoName(d.proto);
  }
  if (d.infoValid) {
    doc["model"] = d.model;
    doc["hw"] = d.hwVer;
    doc["sw"] = d.swVer;
    doc["serial"] = d.serial;
    doc["mfg"] = d.mfgDate;
    doc["power_on"] = d.powerOnCount;
  }
  if (!d.hasData) return;
  doc["v"] = NUM(d.voltage, 3);
  doc["i"] = NUM(d.current, 3);
  doc["p"] = NUM(d.power, 1);
  const bool full = d.src != IFACE_UART;  // через UART частини полів немає - не віддаємо їх зовсім
  doc["soc"] = d.soc;
  if (full) doc["soh"] = d.soh;
  doc["cap_rem"] = NUM(d.capRemain, 3);
  doc["cap_nom"] = NUM(d.capNominal, 3);
  doc["cycles"] = d.cycles;
  doc["cycle_cap"] = NUM(d.cycleCapacity, 1);
  doc["t_mos"] = NUM(d.tMos, 1);
  doc["t1"] = NUM(d.t1, 1);
  doc["t2"] = NUM(d.t2, 1);
  if (full) doc["bal_i"] = NUM(d.balanceCurrent, 3);
  doc["bal"] = d.balancing;
  doc["chg"] = d.chargeOn;
  doc["dis"] = d.dischargeOn;
  if (full) {
    doc["heat"] = d.heating;
    doc["prechg"] = d.precharge;
  }
  doc["runtime"] = d.runtime;
  doc["errors"] = d.errors;
  doc["cavg"] = NUM(d.cellAvg, 3);
  doc["cdelta"] = NUM(d.cellDelta, 3);
  doc["cmax"] = NUM(d.cellMax, 3);
  doc["cmin"] = NUM(d.cellMin, 3);
  doc["imax"] = d.cellMaxIdx;
  doc["imin"] = d.cellMinIdx;
  JsonArray cells = doc["cells"].to<JsonArray>();
  for (uint8_t k = 0; k < d.cellCount; k++) {
    JsonArray c = cells.add<JsonArray>();
    c.add(NUM(d.cellV[k], 3));
    if (full) c.add(NUM(d.cellR[k], 3));
  }
}

String rawHex(uint8_t i) {
  if (i >= BMS_COUNT) i = 0;
  Slot& s = slots[i];
  String out;
  out.reserve(FRAME_SIZE * 3 * 2 + 64);
  auto dump = [&](const char* title, const uint8_t* f, bool valid) {
    out += title;
    out += valid ? "\n" : L(" (немає)\n", " (none)\n");
    if (!valid) return;
    char b[4];
    for (size_t k = 0; k < FRAME_SIZE; k++) {
      snprintf(b, sizeof(b), "%02X%c", f[k], (k % 20 == 19) ? '\n' : ' ');
      out += b;
    }
    out += "\n";
  };
  lock();
  if (s.iface == IFACE_UART) {
    out += "# battery " + String(i + 1) + ", UART RX " + String(s.rxPin) + " TX " + String(s.txPin) +
           ", timeouts " + String((uint32_t)s.uTimeouts) + ", crc errors " + String((uint32_t)s.crcErrors) + "\n";
    out += "# read all (4E 57 ... 06)";
    out += s.rawUartLen ? "\n" : L(" (немає)\n", " (none)\n");
    char b[4];
    for (size_t k = 0; k < s.rawUartLen; k++) {
      snprintf(b, sizeof(b), "%02X%c", s.rawUart[k], (k % 20 == 19) ? '\n' : ' ');
      out += b;
    }
    out += "\n";
  } else {
    out += "# battery " + String(i + 1) + ", " + String(s.curAddr) + "\n";
    dump("# device info (0x03)", s.rawInfo, s.rawInfoValid);
    dump("# cell info (0x02)", s.rawCells, s.rawCellsValid);
  }
  unlock();
  return out;
}

}  // namespace Jk
