#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Статистика батарей: переходи заряд/розряд, енергія і час роботи від батареї за добу.
// Логіка - stats_core; тут збереження у LittleFS (розділ "spiffs", 128 КБ) і видача для веб/MQTT.
namespace Stats {

void begin();   // часовий пояс, монтування LittleFS, читання збереженого стану
void loop();    // з головного циклу: облік кадрів, закриття доби, запис раз на STATS_FLUSH_MS
void flush();   // примусовий запис (перед перезавантаженням)

bool timeValid();
bool setTimeFromBrowser(uint64_t epochMs);  // лише якщо годинник ще не встановлено
void timeJson(JsonObject o);

void todayJson(uint8_t b, JsonObject o);                         // для /api/data і сторінки статистики
void daysJson(uint8_t b, uint16_t limit, JsonArray arr);         // найновіші спершу
void eventsJson(uint8_t b, uint32_t date, JsonArray arr);        // переходи за добу YYYYMMDD
void storageJson(JsonObject o);

struct Live {
  bool valid = false;
  uint8_t state = 0;          // StatsCore::ST_*
  float whOutToday = 0, whInToday = 0;
  uint32_t disSecToday = 0;
  double whOutTotal = 0, whInTotal = 0;
};
bool live(uint8_t b, Live& out);

// CSV для Excel (роздільник ";", десяткова кома, UTF-8 з BOM). Читається частинами.
struct CsvCursor {
  uint8_t b = 0;
  bool events = false;
  uint8_t phase = 0;   // 0 - BOM і заголовок, 1 - записи з файлу, 2 - незаписані записи з пам'яті, 3 - кінець
  uint32_t k = 0;
  uint8_t prev = 0;    // стан попереднього переходу (для колонок «Попередній стан» і «Кінець заряду»)
  char carry[320];     // рядок, що не вмістився в попередню частину
  uint16_t carryLen = 0, carryPos = 0;
};
size_t csvChunk(CsvCursor& c, uint8_t* buf, size_t maxLen);

// ---- Перенесення статистики на іншу плату (наприклад, з ESP32-C3 на ESP32-S3) ----
// Копія (*.jkstats): заголовок, по батареї - поточна доба і лічильники енергії за весь час,
// далі всі підсумки діб і всі переходи. Записи однакові на всіх платах.
struct BackupCursor {
  uint8_t phase = 0;   // 0 - заголовок і батареї, 1 - доби, 2 - переходи, 3 - кінець
  uint32_t k = 0;
  uint32_t dNext = 0, dCount = 0, dCap = 0, eNext = 0, eCount = 0, eCap = 0;
  uint8_t head[320];
  uint16_t headLen = 0, headPos = 0;
};
size_t backupChunk(BackupCursor& c, uint8_t* buf, size_t maxLen);  // викликати після flush()
uint32_t fsFree();   // вільне місце у файловій системі статистики, байт

// Відновлення: файл копії вже записаний у LittleFS (RESTORE_TMP). Записи з нього додаються до наявних
// (без дублікатів; доба з однаковою датою з іншої плати сумується), поточна доба і лічильники енергії -
// до поточних. Власна копія цієї ж плати нічого не задвоює: лічильники додаються, лише якщо їх втрачено.
// Виконується в Stats::loop(); результат - restoreStatusJson().
extern const char* RESTORE_TMP;   // куди веб-сервер пише завантажений файл
void requestRestore();
void restoreStatusJson(JsonObject o);
bool restoreBusyNow();

}  // namespace Stats
