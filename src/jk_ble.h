#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "bms_data.h"

// Зв'язок з JK BMS. Кожна батарея (слот 0 .. BMS_COUNT-1) працює через Bluetooth (протокол JK02:
// JK-B2A24S, B2A8S, B2A20S, BD6A..., HW 6.x-15.x) або через UART порту GPS (протокол 4E 57).
// Працює у власній FreeRTOS-задачі; всі публічні функції потокобезпечні.
namespace Jk {
void begin();
bool enabled(uint8_t i);
void snapshot(uint8_t i, BmsData& out);                    // копія + прапорець online
// Застосувати налаштування слота (після збереження у веб-інтерфейсі). mac == "" -> автопошук.
void setTarget(uint8_t i, bool enabled, const String& mac, uint8_t addrType, uint8_t proto);
void requestScan();                                        // пошук BLE-пристроїв (для сторінки налаштувань)
void scanJson(JsonDocument& doc);
void statusJson(JsonArray arr);                            // стан з'єднання кожного слота
void listJson(JsonArray arr);                              // короткий підсумок для вкладок
void dataJson(uint8_t i, JsonDocument& doc);               // те саме, що віддає /api/data?b=i
bool allConnected();                                       // усі увімкнені батареї на зв'язку
String rawHex(uint8_t i);                                  // останні сирі кадри (діагностика)
const char* errorName(uint8_t src, uint8_t bit);           // англійські назви тривог для MQTT/HA
uint32_t sampleTime(uint8_t i);                            // millis() останнього кадру (0 - даних ще немає)
uint8_t iface(uint8_t i);                                  // IFACE_BLE / IFACE_UART (з налаштувань при старті)
bool uartAvailable(uint8_t count);                         // чи вистачить апаратних UART на count батарей
}
