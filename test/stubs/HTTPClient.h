#pragma once
#include "Arduino.h"
inline int g_httpCode = 200;
inline std::string g_httpReply = "{}", g_httpUrl, g_httpBody;
class HTTPClient {
  int go(String b) { g_httpBody = b.s; return g_httpCode; }
public:
  bool begin(String u) { g_httpUrl = u.s; return true; }
  void setTimeout(int) {}
  void addHeader(String, String) {}
  int GET() { return g_httpCode; }
  int POST(String b) { return go(b); }
  int PUT(String b) { return go(b); }
  int PATCH(String b) { return go(b); }
  int sendRequest(const char*, String b) { return go(b); }
  String getString() { return String(g_httpReply); }
  void end() {}
};
