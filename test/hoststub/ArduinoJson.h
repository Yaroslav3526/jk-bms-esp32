#pragma once
// Лише стільки, щоб stats.cpp зібрався; JSON у цьому тесті не перевіряється.
struct JsonVar {
  template <class T> JsonVar& operator=(const T&) { return *this; }
};
struct JsonObject {
  JsonVar operator[](const char*) { return {}; }
};
struct JsonArray {
  template <class T> T add() { return T(); }
};
template <class T> int serialized(const T&) { return 0; }
