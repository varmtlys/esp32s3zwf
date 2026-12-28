#ifndef CONFIG_H
#define CONFIG_H

#define FW_VERSION "dev"  // CI replaces this with the release tag

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <HTTPClient.h>
#include <Update.h>
#include <time.h>
#include <vector>
#include <WebSocketsServer.h>
#include <cJSON.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <esp_timer.h>
#include <map>

// Global objects
extern WebServer server;
extern WebSocketsServer webSocket;
extern volatile bool stopExecution;
extern SemaphoreHandle_t wsMutex;
extern SemaphoreHandle_t fsMutex;

// Configuration
extern char wifi_ssid[33];
extern char wifi_pass[65];
extern bool apMode;
extern String adminPass;  // empty = no login required
extern String timeZone;   // POSIX TZ string

// Tunnel (Strings are shared with vlgrTask: access them under fsMutex)
extern String tunnelHost;
extern uint16_t tunnelPort;
extern String tunnelProtocol;
extern String tunnelToken;
extern String tunnelSubdomain;
extern String tunnelUrl;  // public host assigned by the server, empty while offline
extern bool tunnelEnabled;
extern volatile bool tunnelReload;

// cJSON helpers
inline cJSON* cGet(cJSON* obj, const char* key) { return cJSON_GetObjectItem(obj, key); }
inline const char* cStr(cJSON* obj, const char* key, const char* def = "") {
  cJSON* i = cGet(obj, key);
  return (i && cJSON_IsString(i)) ? i->valuestring : def;
}
inline int cInt(cJSON* obj, const char* key, int def = 0) {
  cJSON* i = cGet(obj, key);
  return (i && cJSON_IsNumber(i)) ? i->valueint : def;
}
inline bool cBool(cJSON* obj, const char* key, bool def = false) {
  cJSON* i = cGet(obj, key);
  if (!i) return def;
  if (cJSON_IsBool(i)) return cJSON_IsTrue(i);
  return def;
}
inline void cSet(cJSON* obj, const char* key, const char* val) {
  cJSON_DeleteItemFromObject(obj, key);
  cJSON_AddStringToObject(obj, key, val);
}
inline void cSetInt(cJSON* obj, const char* key, int val) {
  cJSON_DeleteItemFromObject(obj, key);
  cJSON_AddNumberToObject(obj, key, val);
}
inline void cSetBool(cJSON* obj, const char* key, bool val) {
  cJSON_DeleteItemFromObject(obj, key);
  cJSON_AddBoolToObject(obj, key, val);
}
inline String cSerialize(cJSON* obj) {
  char* s = cJSON_PrintUnformatted(obj);
  String r = s ? String(s) : "{}";
  if(s) cJSON_free(s);
  return r;
}
// cJSON recurses into nested values and allows 1000 levels, which overflows an
// 8 KB task stack. Webhook bodies are public, so refuse deep nesting first.
inline cJSON* cParse(const char* text) {
  int depth = 0;
  bool inString = false;
  for (const char* p = text; *p; p++) {
    if (inString) {
      if (*p == '\\' && p[1]) p++;
      else if (*p == '"') inString = false;
    }
    else if (*p == '"') inString = true;
    else if ((*p == '{' || *p == '[') && ++depth > 30) return NULL;
    else if (*p == '}' || *p == ']') depth--;
  }
  return cJSON_Parse(text);
}
inline cJSON* cParseFile(File& f) {
  size_t size = f.size();
  if (size == 0) return NULL;
  char* buf = (char*)malloc(size + 1);
  if (!buf) return NULL;
  size = f.readBytes(buf, size);
  buf[size] = '\0';
  cJSON* doc = cParse(buf);
  free(buf);
  return doc;
}
inline cJSON* readJsonFile(const String& path) {
  cJSON* doc = NULL;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    if (LittleFS.exists(path)) {
      File f = LittleFS.open(path, "r");
      if (f) { doc = cParseFile(f); f.close(); }
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
  return doc;
}
// Writes a temp file and renames it over the old one, so low heap or a full
// flash leaves the previous version intact. The size is read back because
// writes are buffered and a full flash only shows up on close.
inline bool writeJsonFile(const String& path, cJSON* doc) {
  char* s = cJSON_PrintUnformatted(doc);
  if (!s) return false;
  size_t len = strlen(s);
  bool ok = false;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    String tmp = path + ".tmp";
    File f = LittleFS.open(tmp, "w");
    if (f) { f.write((const uint8_t*)s, len); f.close(); }
    f = LittleFS.open(tmp, "r");
    if (f) { ok = f.size() == len; f.close(); }
    ok = ok && LittleFS.rename(tmp, path);
    if (!ok) LittleFS.remove(tmp);
    xSemaphoreGiveRecursive(fsMutex);
  }
  cJSON_free(s);
  return ok;
}

struct WebhookEndpoint {
  String flowName;
  String nodeId;
  String path;
};
extern std::vector<WebhookEndpoint> webhookEndpoints;
extern std::map<String, cJSON*> flowCache;

#endif
