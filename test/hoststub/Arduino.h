#pragma once
// Мінімальна заміна Arduino для перевірки stats.cpp на комп'ютері.
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using std::min;
using std::max;

class String : public std::string {
 public:
  String() {}
  String(const char* s) : std::string(s ? s : "") {}
  String(const std::string& s) : std::string(s) {}
  String(char c) : std::string(1, c) {}
  String(int v) : std::string(std::to_string(v)) {}
  String(unsigned v) : std::string(std::to_string(v)) {}
  String(long v) : std::string(std::to_string(v)) {}
  String(unsigned long v) : std::string(std::to_string(v)) {}
  String(double v, unsigned digits) {
    char b[48];
    snprintf(b, sizeof(b), "%.*f", (int)digits, v);
    assign(b);
  }
  void replace(char a, char b) { std::replace(begin(), end(), a, b); }
  bool isEmpty() const { return empty(); }
};

extern uint32_t g_millis;
inline uint32_t millis() { return g_millis; }

struct SerialStub {
  void printf(const char* f, ...) {
    va_list a;
    va_start(a, f);
    vprintf(f, a);
    va_end(a);
  }
  void println(const char* s) { puts(s); }
};
extern SerialStub Serial;

typedef int* SemaphoreHandle_t;
#define portMAX_DELAY 0xffffffff
inline SemaphoreHandle_t xSemaphoreCreateMutex() { static int m; return &m; }
extern int g_lockDepth;
inline int xSemaphoreTake(SemaphoreHandle_t, uint32_t) {
  if (g_lockDepth++) { printf("FAIL: recursive lock\n"); exit(2); }
  return 1;
}
inline int xSemaphoreGive(SemaphoreHandle_t) { g_lockDepth--; return 1; }
extern int g_yields;
inline void vTaskDelay(uint32_t) { g_yields++; }
