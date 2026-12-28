#pragma once
#include "Arduino.h"
#define WL_CONNECTED 3
struct IPStub { String toString() { return "192.168.4.1"; } };
struct WiFiStub {
  int state = WL_CONNECTED;
  int status() { return state; }
  IPStub softAPIP() { return {}; }
};
inline WiFiStub WiFi;
