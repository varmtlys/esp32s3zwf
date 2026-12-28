#pragma once
#include "Arduino.h"
inline std::map<std::string, std::string> g_fs;
inline size_t g_fsLimit = SIZE_MAX;  // writes are cut at this size, like a full flash
inline int g_fsWrites = 0;
class File {
public:
  std::string path;
  bool ok = false;
  std::vector<std::string> children;
  size_t next = 0;
  operator bool() const { return ok; }
  size_t size() { return g_fs[path].size(); }
  size_t readBytes(char* b, size_t n) { memcpy(b, g_fs[path].data(), n); return n; }
  size_t write(const uint8_t* d, size_t n) { g_fs[path].assign((const char*)d, std::min(n, g_fsLimit)); return n; }
  void close() {}
  const char* name() const { return path.c_str() + path.rfind('/') + 1; }
  File openNextFile() { File f; if (next < children.size()) { f.path = children[next++]; f.ok = true; } return f; }
};
class LittleFSStub {
public:
  bool exists(const String& p) { return p == "/flows" || p == "/tables" || g_fs.count(p.s); }
  File open(const String& p, const char* mode = "r") {
    File f;
    f.path = p.s;
    f.ok = true;
    if (p == "/flows" || p == "/tables") { for (auto& e : g_fs) if (e.first.rfind(p.s + "/", 0) == 0) f.children.push_back(e.first); }
    else if (*mode == 'w') { g_fs[p.s] = ""; g_fsWrites++; }
    else f.ok = g_fs.count(p.s) > 0;
    return f;
  }
  bool remove(const String& p) { return g_fs.erase(p.s) > 0; }
  bool rename(const String& a, const String& b) { if (!g_fs.count(a.s)) return false; g_fs[b.s] = g_fs[a.s]; g_fs.erase(a.s); return true; }
};
inline LittleFSStub LittleFS;
