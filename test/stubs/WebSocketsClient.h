#pragma once
#include "Arduino.h"
enum WStype_t { WStype_DISCONNECTED, WStype_CONNECTED, WStype_TEXT, WStype_BIN };
class WebSocketsClient {
public:
  std::vector<std::string> sent;
  std::function<void(WStype_t, uint8_t*, size_t)> handler;
  String host, url;
  uint16_t port = 0;
  bool ssl = false, online = false;
  void begin(String h, uint16_t p, String u, String = "") { host = h; port = p; url = u; ssl = false; }
  void beginSSL(String h, uint16_t p, String u, String = "", String = "") { host = h; port = p; url = u; ssl = true; }
  void onEvent(std::function<void(WStype_t, uint8_t*, size_t)> f) { handler = f; }
  void setReconnectInterval(unsigned long) {}
  void enableHeartbeat(uint32_t, uint32_t, uint8_t) {}
  void loop() {}
  bool isConnected() { return online; }
  bool sendBIN(const uint8_t* d, size_t n) { if (online) sent.emplace_back((const char*)d, n); return online; }
  void disconnect() { if (online) { online = false; handler(WStype_DISCONNECTED, nullptr, 0); } }
  // test side
  void connectNow() { online = true; handler(WStype_CONNECTED, nullptr, 0); }
  void receive(std::string f) { f.push_back('\0'); handler(WStype_BIN, (uint8_t*)&f[0], f.size() - 1); }
};
