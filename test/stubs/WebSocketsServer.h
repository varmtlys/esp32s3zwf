#pragma once
#include "Arduino.h"
inline std::vector<std::string> g_events;  // everything sent to the editor
class WebSocketsServer { public: void broadcastTXT(String& s) { g_events.push_back(s.s); } };
