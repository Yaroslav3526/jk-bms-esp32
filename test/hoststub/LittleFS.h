#pragma once
// Файлова система в пам'яті. seek за кінець файлу - помилка (щоб ловити зсуви).
#include <map>
#include <memory>
#include <vector>
#include "Arduino.h"

struct FsNode { std::vector<uint8_t> d; };

class File {
 public:
  std::shared_ptr<FsNode> n;
  size_t pos = 0;
  bool canWrite = false;
  explicit operator bool() const { return (bool)n; }
  size_t read(uint8_t* b, size_t len) {
    if (!n || pos >= n->d.size()) return 0;
    size_t k = std::min(len, n->d.size() - pos);
    memcpy(b, n->d.data() + pos, k);
    pos += k;
    return k;
  }
  size_t write(const uint8_t* b, size_t len) {
    if (!n || !canWrite) return 0;
    if (n->d.size() < pos + len) n->d.resize(pos + len);
    memcpy(n->d.data() + pos, b, len);
    pos += len;
    return len;
  }
  bool seek(size_t p) {
    if (!n || p > n->d.size()) return false;
    pos = p;
    return true;
  }
  size_t size() const { return n ? n->d.size() : 0; }
  int available() const { return n && pos < n->d.size() ? (int)(n->d.size() - pos) : 0; }
  void close() { n.reset(); }
  size_t print(const String& s) { return write((const uint8_t*)s.data(), s.size()); }
  String readStringUntil(char c) {
    String s;
    uint8_t ch;
    while (read(&ch, 1) == 1 && ch != c) s += (char)ch;
    return s;
  }
};

class LittleFSStub {
 public:
  std::map<std::string, std::shared_ptr<FsNode>> files;
  size_t total = 4 * 1024 * 1024;
  bool begin(bool) { return true; }
  bool exists(const String& p) { return files.count(p) > 0; }
  File open(const String& p, const char* mode) {
    File f;
    std::string m = mode;
    auto it = files.find(p);
    if (m == "r" || m == "r+") {
      if (it == files.end()) return f;
      f.n = it->second;
      f.canWrite = m == "r+";
    } else if (m == "w" || m == "w+") {
      files[p] = std::make_shared<FsNode>();
      f.n = files[p];
      f.canWrite = true;
    } else if (m == "a") {
      if (it == files.end()) files[p] = std::make_shared<FsNode>();
      f.n = files[p];
      f.canWrite = true;
      f.pos = f.n->d.size();
    }
    return f;
  }
  bool remove(const String& p) { return files.erase(p) > 0; }
  bool rename(const String& a, const String& b) {
    auto it = files.find(a);
    if (it == files.end()) return false;
    files[b] = it->second;
    files.erase(a);
    return true;
  }
  size_t totalBytes() { return total; }
  size_t usedBytes() {
    size_t u = 0;
    for (auto& f : files) u += (f.second->d.size() + 4095) / 4096 * 4096;
    return u;
  }
};
extern LittleFSStub LittleFS;
