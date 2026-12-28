#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include "config.h"
#include "web_ui.h"
#include "engine.h"

String wsToken;   // proves to port 81 that the page passed the login; new on every boot
bool otaDone = false;
String otaError;

inline String sanitizeName(const String& name) {
  String s = name;
  s.replace("/", "");
  s.replace("\\", "");
  s.replace("..", "");
  return s;
}

bool saveSettings() {
  cJSON* doc = cJSON_CreateObject();
  cJSON_AddStringToObject(doc, "pass", adminPass.c_str());
  cJSON_AddStringToObject(doc, "tz", timeZone.c_str());
  bool ok = writeJsonFile("/settings.json", doc);
  cJSON_Delete(doc);
  return ok;
}

// Browsers send Origin with every cross-site POST/DELETE. Without this check any
// web page open on the same network could change flows or upload firmware.
bool sameOrigin() {
  String origin = server.header("Origin");
  int host = origin.indexOf("://");
  return origin.length() == 0 || (host != -1 && origin.substring(host + 3) == server.hostHeader());
}

bool loggedIn() {
  return adminPass.length() == 0 || server.authenticate("admin", adminPass.c_str());
}

void sendJson(cJSON* doc) {
  char* s = cJSON_PrintUnformatted(doc);
  cJSON_Delete(doc);
  if (!s) { server.send(503, "text/plain", "Not enough memory"); return; }
  server.send_P(200, "application/json", s);
  cJSON_free(s);
}

// Streams the file as is: a half-read flow must never look like a complete one
void sendFile(const String& path) {
  if (!fsMutex || !xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
  File f;
  if (LittleFS.exists(path)) f = LittleFS.open(path, "r");
  if (f) { server.streamFile(f, "application/json"); f.close(); }
  else server.send(404, "text/plain", "Not Found");
  xSemaphoreGiveRecursive(fsMutex);
}

void sendSaved(bool ok) {
  if (ok) server.send(200, "text/plain", "OK");
  else server.send(500, "text/plain", "Write failed: storage full or not enough memory");
}

// Returns the JSON object from the request body or answers 400
cJSON* bodyObject() {
  cJSON* doc = cParse(server.arg("plain").c_str());
  if (cJSON_IsObject(doc)) return doc;
  cJSON_Delete(doc);
  server.send(400, "text/plain", "Invalid JSON");
  return NULL;
}

// Returns the sanitized "name" argument or answers 400
String nameArg() {
  String name = sanitizeName(server.arg("name"));
  if (name.length() == 0) server.send(400, "text/plain", "Missing name");
  return name;
}

void restartSoon() {
  delay(500);
  ESP.restart();
}

void setupRoutes() {
  static const char* headers[] = {"Origin"};
  server.collectHeaders(headers, 1);

  char token[33];
  snprintf(token, sizeof token, "%08x%08x%08x%08x", (unsigned)esp_random(), (unsigned)esp_random(), (unsigned)esp_random(), (unsigned)esp_random());
  wsToken = token;

  // Runs before every handler. Webhooks are public by design.
  server.addMiddleware([](WebServer& s, Middleware::Callback next) -> bool {
    if (s.uri().startsWith("/webhook/")) return next();
    if (!sameOrigin()) { s.send(403, "text/plain", "Cross-origin request refused"); return true; }
    if (!loggedIn()) { s.requestAuthentication(BASIC_AUTH, "ESP32 WorkFlow"); return true; }
    return next();
  });

  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-cache");  // the page changes with the firmware
    server.send_P(200, "text/html", INDEX_HTML);
  });

  server.on("/api/flows", HTTP_GET, []() {
    cJSON* arr = cJSON_CreateArray();
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      File root = LittleFS.open("/flows");
      File file = root.openNextFile();
      while (file) {
        String name = String(file.name());
        if (name.endsWith(".json")) {
          cJSON* flow = readJsonFile("/flows/" + name);
          cJSON* obj = cJSON_CreateObject();
          cJSON_AddStringToObject(obj, "name", name.substring(0, name.length() - 5).c_str());
          cJSON_AddBoolToObject(obj, "enabled", cBool(cGet(findStartNode(flow), "config"), "enabled"));
          cJSON_AddItemToArray(arr, obj);
          cJSON_Delete(flow);
        }
        file = root.openNextFile();
      }
      root.close();
      xSemaphoreGiveRecursive(fsMutex);
    }
    sendJson(arr);
  });

  server.on("/api/flow", HTTP_GET, []() {
    String name = nameArg();
    if (name.length()) sendFile("/flows/" + name + ".json");
  });

  server.on("/api/flow", HTTP_POST, []() {
    String name = nameArg();
    if (name.length() == 0) return;
    cJSON* doc = bodyObject();
    if (!doc) return;
    if (!cJSON_IsArray(cGet(doc, "nodes"))) server.send(400, "text/plain", "Not a flow");
    else {
      bool ok = writeJsonFile("/flows/" + name + ".json", doc);
      sendSaved(ok);
      if (ok) rebuildWebhookCache();
    }
    cJSON_Delete(doc);
  });

  server.on("/api/flow", HTTP_DELETE, []() {
    String name = nameArg();
    if (name.length() == 0) return;
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      LittleFS.remove("/flows/" + name + ".json");
      xSemaphoreGiveRecursive(fsMutex);
    }
    server.send(200, "text/plain", "OK");
    rebuildWebhookCache();
  });

  // --- Tables API ---
  server.on("/api/tables", HTTP_GET, []() {
    cJSON* arr = cJSON_CreateArray();
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      File root = LittleFS.open("/tables");
      File file = root.openNextFile();
      while (file) {
        String name = String(file.name());
        if (name.endsWith(".json")) {
          cJSON* item = cJSON_CreateObject();
          cJSON_AddStringToObject(item, "name", name.substring(0, name.length() - 5).c_str());
          cJSON_AddNumberToObject(item, "size", file.size());
          cJSON_AddItemToArray(arr, item);
        }
        file = root.openNextFile();
      }
      root.close();
      xSemaphoreGiveRecursive(fsMutex);
    }
    sendJson(arr);
  });

  server.on("/api/table", HTTP_POST, []() {
    String name = sanitizeTableName(server.arg("name"));
    if (name.length() == 0) { server.send(400, "text/plain", "Missing name"); return; }
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      String path = "/tables/" + name + ".json";
      if (LittleFS.exists(path)) server.send(409, "text/plain", "Table already exists");
      else {
        cJSON* empty = cJSON_CreateArray();
        sendSaved(writeJsonFile(path, empty));
        cJSON_Delete(empty);
      }
      xSemaphoreGiveRecursive(fsMutex);
    }
  });

  server.on("/api/table", HTTP_DELETE, []() {
    String name = nameArg();
    if (name.length() == 0) return;
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      LittleFS.remove("/tables/" + name + ".json");
      xSemaphoreGiveRecursive(fsMutex);
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/table/data", HTTP_GET, []() {
    String name = nameArg();
    if (name.length()) sendFile("/tables/" + name + ".json");
  });

  server.on("/api/run", HTTP_POST, []() {
    String name = nameArg();
    if (name.length() == 0) return;
    cJSON* flow = readJsonFile("/flows/" + name + ".json");
    if (!flow) { server.send(404, "text/plain", "Not Found"); return; }
    bool ok = runFlow(flow, name);
    cJSON_Delete(flow);
    server.send(ok ? 200 : 503, "text/plain", ok ? "Started" : "Not started, see the log");
  });

  server.on("/api/flow/status", HTTP_POST, []() {
    String name = nameArg();
    if (name.length() == 0) return;
    if (!fsMutex || !xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
    String path = "/flows/" + name + ".json";
    cJSON* flow = readJsonFile(path);
    cJSON* cfg = cGet(findStartNode(flow), "config");
    if (!flow) server.send(404, "text/plain", "Not Found");
    else if (!cfg) server.send(400, "text/plain", "The flow has no Start node");
    else {
      cSetBool(cfg, "enabled", server.arg("enabled") == "true");
      bool ok = writeJsonFile(path, flow);
      sendSaved(ok);
      if (ok) rebuildWebhookCache();
    }
    cJSON_Delete(flow);
    xSemaphoreGiveRecursive(fsMutex);
  });

  server.on("/api/stop", HTTP_POST, []() {
    stopExecution = true;
    server.send(200, "text/plain", "Stopping");
  });

  server.on("/api/wifi", HTTP_POST, []() {
    cJSON* doc = bodyObject();
    if (!doc) return;
    String ssid = cStr(doc, "ssid"), pass = cStr(doc, "pass");
    cJSON_Delete(doc);
    // The page never sees the stored password, so an empty one means "unchanged"
    if (pass.length() == 0 && ssid == wifi_ssid) pass = wifi_pass;
    if (ssid.length() == 0 || ssid.length() > 32 || pass.length() > 64 || (pass.length() > 0 && pass.length() < 8)) {
      server.send(400, "text/plain", "SSID must be 1-32 characters, password 8-64 or empty for an open network");
      return;
    }
    doc = cJSON_CreateObject();
    cJSON_AddStringToObject(doc, "ssid", ssid.c_str());
    cJSON_AddStringToObject(doc, "pass", pass.c_str());
    bool ok = writeJsonFile("/wifi.json", doc);
    cJSON_Delete(doc);
    sendSaved(ok);
    if (ok) restartSoon();
  });

  server.on("/api/status", HTTP_GET, []() {
    cJSON* doc = cJSON_CreateObject();
    cJSON_AddBoolToObject(doc, "apMode", apMode);
    cJSON_AddStringToObject(doc, "ssid", wifi_ssid);
    cJSON_AddNumberToObject(doc, "heap", ESP.getFreeHeap());
    cJSON_AddStringToObject(doc, "version", FW_VERSION);
    cJSON_AddBoolToObject(doc, "tunnel", tunnelEnabled);
    cJSON_AddBoolToObject(doc, "hasPass", adminPass.length() > 0);
    cJSON_AddStringToObject(doc, "wsToken", wsToken.c_str());
    sendJson(doc);
  });

  server.on("/api/settings", HTTP_GET, []() {
    cJSON* doc = cJSON_CreateObject();
    cJSON_AddBoolToObject(doc, "hasPass", adminPass.length() > 0);
    cJSON_AddStringToObject(doc, "tz", timeZone.c_str());
    sendJson(doc);
  });

  // {"tz": "...", "pass": "..."}: a missing key keeps its value, an empty pass removes the login
  server.on("/api/settings", HTTP_POST, []() {
    cJSON* doc = bodyObject();
    if (!doc) return;
    String pass = cStr(doc, "pass", adminPass.c_str()), tz = cStr(doc, "tz", timeZone.c_str());
    cJSON_Delete(doc);
    bool ascii = true;  // browsers disagree on how to encode other characters in Basic auth
    for (unsigned i = 0; i < pass.length(); i++) ascii = ascii && pass[i] >= ' ' && pass[i] <= '~';
    if (!ascii || pass.length() > 64 || (pass.length() > 0 && pass.length() < 8)) {
      server.send(400, "text/plain", "Password must be 8-64 Latin characters, digits or symbols");
      return;
    }
    String oldPass = adminPass, oldTz = timeZone;
    adminPass = pass;
    timeZone = tz;
    bool ok = saveSettings();
    if (!ok) { adminPass = oldPass; timeZone = oldTz; }
    else applyTimeZone();
    sendSaved(ok);
  });

  server.on("/api/tunnel/config", HTTP_GET, []() {
    if (!fsMutex || !xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
    cJSON* doc = cJSON_CreateObject();
    cJSON_AddBoolToObject(doc, "enabled", tunnelEnabled);
    cJSON_AddStringToObject(doc, "host", tunnelHost.c_str());
    cJSON_AddNumberToObject(doc, "port", tunnelPort);
    cJSON_AddStringToObject(doc, "protocol", tunnelProtocol.c_str());
    cJSON_AddStringToObject(doc, "subdomain", tunnelSubdomain.c_str());
    cJSON_AddBoolToObject(doc, "hasToken", tunnelToken.length() > 0);
    cJSON_AddStringToObject(doc, "url", tunnelUrl.c_str());
    xSemaphoreGiveRecursive(fsMutex);
    sendJson(doc);
  });

  server.on("/api/tunnel/config", HTTP_POST, []() {
    cJSON* doc = bodyObject();
    if (!doc) return;
    int port = cInt(doc, "port", 443);
    if (port < 1 || port > 65535 || strlen(cStr(doc, "host")) == 0 || strlen(cStr(doc, "subdomain")) > 63) {
      server.send(400, "text/plain", "Check host, port and subdomain");
      cJSON_Delete(doc);
      return;
    }
    if (strlen(cStr(doc, "token")) == 0) cSet(doc, "token", tunnelToken.c_str());  // empty = unchanged
    bool ok = writeJsonFile("/tunnel.json", doc);
    if (ok) {
      applyTunnelConfig(doc);
      tunnelReload = true;
    }
    cJSON_Delete(doc);
    sendSaved(ok);
  });

  // Firmware upload. The upload callback runs while the body is being received,
  // before the middleware above, so it has to check the login itself.
  server.on("/api/ota", HTTP_POST, []() {
    if (otaDone) server.send(200, "text/plain", "OK");
    else server.send(400, "text/plain", otaError.length() ? otaError : String("No firmware file"));
    if (otaDone) restartSoon();
  }, []() {
    HTTPUpload& up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      otaDone = false;
      otaError = "";
      if (Update.isRunning()) Update.abort();
      if (!sameOrigin() || !loggedIn()) otaError = "Login required";
      else if (!Update.begin(UPDATE_SIZE_UNKNOWN)) otaError = Update.errorString();
      else logEvent("Firmware upload: " + up.filename);
    }
    else if (otaError.length()) return;
    else if (up.status == UPLOAD_FILE_WRITE) {
      if (Update.write(up.buf, up.currentSize) != up.currentSize) { otaError = Update.errorString(); Update.abort(); }
    }
    else if (up.status == UPLOAD_FILE_END) {
      otaDone = Update.end(true);
      if (!otaDone) otaError = Update.errorString();
    }
    else {
      otaError = "Upload aborted";
      Update.abort();
    }
  });

  server.onNotFound([]() {
    String uri = server.uri();
    if (uri.startsWith("/webhook/")) {
      int code = triggerWebhook(uri, server.arg("plain"));
      server.send(code, "text/plain", code == 200 ? "OK" : code == 404 ? "No match found" : "Busy");
    }
    else if (apMode) {
      server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
    } else {
      logEvent("? 404: " + uri);
      server.send(404, "text/plain", "Not Found");
    }
  });
}

#endif
