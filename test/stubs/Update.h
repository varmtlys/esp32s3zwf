#pragma once
#include "Arduino.h"
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
struct UpdateStub {
  size_t written = 0;
  bool running = false, bad = false;
  bool begin(size_t) { written = 0; return running = true; }
  size_t write(uint8_t*, size_t n) { written += n; return n; }
  bool end(bool) { running = false; return !bad; }
  void abort() { running = false; }
  bool isRunning() { return running; }
  const char* errorString() { return "bad image"; }
};
inline UpdateStub Update;
