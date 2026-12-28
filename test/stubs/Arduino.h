// Host stand-ins for the Arduino core, just enough to compile and run the real
// engine.h and vlgr_client.h. Time only moves when a test or delay() moves it.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <string>
#include <vector>

class String {
public:
  std::string s;
  String() {}
  String(const char* c) : s(c ? c : "") {}
  String(const std::string& x) : s(x) {}
  explicit String(int v) : s(std::to_string(v)) {}
  explicit String(unsigned v) : s(std::to_string(v)) {}
  explicit String(long v) : s(std::to_string(v)) {}
  explicit String(unsigned long v) : s(std::to_string(v)) {}
  explicit String(unsigned long long v) : s(std::to_string(v)) {}  // 64-bit size_t
  explicit String(double v, unsigned digits = 2) { char b[400]; snprintf(b, sizeof b, "%.*f", (int)digits, v); s = b; }

  const char* c_str() const { return s.c_str(); }
  unsigned length() const { return (unsigned)s.size(); }
  void reserve(unsigned) {}
  char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
  float toFloat() const { return (float)atof(s.c_str()); }
  long toInt() const { return atol(s.c_str()); }
  int indexOf(char c, unsigned from = 0) const { return pos(s.find(c, from)); }
  int indexOf(const String& x, unsigned from = 0) const { return pos(s.find(x.s, from)); }
  String substring(unsigned a) const { return substring(a, length()); }
  String substring(unsigned a, unsigned b) const {
    if (a > b) std::swap(a, b);
    if (a >= s.size()) return String();
    return String(s.substr(a, b - a));
  }
  void replace(const String& a, const String& b) {
    if (a.s.empty()) return;
    for (size_t p = 0; (p = s.find(a.s, p)) != std::string::npos; p += b.s.size()) s.replace(p, a.s.size(), b.s);
  }
  void trim() {
    size_t a = 0, e = s.size();
    while (a < e && isspace((unsigned char)s[a])) a++;
    while (e > a && isspace((unsigned char)s[e - 1])) e--;
    s = s.substr(a, e - a);
  }
  bool startsWith(const String& p) const { return s.compare(0, p.s.size(), p.s) == 0; }
  bool endsWith(const String& p) const { return s.size() >= p.s.size() && s.compare(s.size() - p.s.size(), p.s.size(), p.s) == 0; }
  bool operator==(const String& o) const { return s == o.s; }
  bool operator!=(const String& o) const { return s != o.s; }
  bool operator==(const char* o) const { return s == o; }
  bool operator!=(const char* o) const { return s != o; }
  bool operator<(const String& o) const { return s < o.s; }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(char c) { s += c; return *this; }
private:
  static int pos(size_t p) { return p == std::string::npos ? -1 : (int)p; }
};
inline String operator+(const String& a, const String& b) { return String(a.s + b.s); }
inline String operator+(const String& a, const char* b) { return String(a.s + b); }
inline String operator+(const char* a, const String& b) { return String(a + b.s); }

// --- clock: g_epoch is 0 until "NTP" sets it
inline int64_t g_us = 0;
inline time_t g_epoch = 0;
inline std::function<void()> g_onDelay;  // runs once, on the next delay()
inline time_t fakeTime(time_t* p) { time_t t = g_epoch + (time_t)(g_us / 1000000); if (p) *p = t; return t; }
#define time(x) fakeTime(x)
#undef localtime_r
#define localtime_r(t, out) (*(out) = *gmtime(t), (out))
inline unsigned long millis() { return (unsigned long)(g_us / 1000); }
inline void delay(unsigned ms) {
  g_us += (int64_t)ms * 1000;
  if (g_onDelay) { auto f = g_onDelay; g_onDelay = nullptr; f(); }
}
inline void yield() {}

struct EspStub {
  size_t heap = 200000;
  int restarts = 0;
  size_t getFreeHeap() { return heap; }
  void restart() { restarts++; }
};
inline EspStub ESP;
inline uint32_t esp_random() { return 7; }
#define PROGMEM
