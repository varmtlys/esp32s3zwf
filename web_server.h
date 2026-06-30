#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include "config.h"
#include "web_ui.h"
#include "engine.h"

inline String sanitizeName(const String& name) {
  String s = name;
  s.replace("/", "");
  s.replace("\\", "");
  s.replace("..", "");
  return s;
}

bool loadFlow(String name) {
  String path = "/flows/" + name + ".json";
  bool success = false;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    if (LittleFS.exists(path)) {
      File f = LittleFS.open(path, "r");
      if (flowDoc) cJSON_Delete(flowDoc);
      flowDoc = cParseFile(f);
      f.close();
      success = (flowDoc != NULL);
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
  return success;
}

void setupRoutes() {
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html", INDEX_HTML);
  });

  server.on("/api/flows", HTTP_GET, []() {
    cJSON* arr = cJSON_CreateArray();
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      if (LittleFS.exists("/flows")) {
        File root = LittleFS.open("/flows");
        File file = root.openNextFile();
        while(file){
          String name = String(file.name());
          if(name.endsWith(".json")) {
            cJSON* obj = cJSON_CreateObject();
            String flowName = name.substring(0, name.length() - 5);
            cJSON_AddStringToObject(obj, "name", flowName.c_str());
            
            File f = LittleFS.open("/flows/" + name, "r");
            cJSON* tmp = cParseFile(f);
            f.close();
            
            bool enabled = false;
            if (tmp) {
              cJSON* nodes = cGet(tmp, "nodes");
              if (nodes && cJSON_IsArray(nodes)) {
                cJSON* n;
                cJSON_ArrayForEach(n, nodes) {
                  if (n && strcmp(cStr(n, "type"), "start") == 0) {
                    cJSON* cfg = cGet(n, "config");
                    if (cfg) enabled = cBool(cfg, "enabled");
                    break;
                  }
                }
              }
              cJSON_Delete(tmp);
            }
            cJSON_AddBoolToObject(obj, "enabled", enabled);
            cJSON_AddItemToArray(arr, obj);
          }
          file = root.openNextFile();
        }
        root.close();
      }
      xSemaphoreGiveRecursive(fsMutex);
    }
    String out = cSerialize(arr);
    cJSON_Delete(arr);
    server.send(200, "application/json", out);
  });

  server.on("/api/flow", HTTP_GET, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") name = "default";
    if (loadFlow(name)) {
      String out = cSerialize(flowDoc);
      server.send(200, "application/json", out);
    } else {
      server.send(404, "text/plain", "Not Found");
    }
  });

  server.on("/api/flow", HTTP_POST, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") name = "default";
    if (server.hasArg("plain")) {
      if (flowDoc) cJSON_Delete(flowDoc);
      flowDoc = cJSON_Parse(server.arg("plain").c_str());
      if (!flowDoc) {
        server.send(400, "text/plain", "Invalid JSON");
        return;
      }
      
      if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
        if(!LittleFS.exists("/flows")) LittleFS.mkdir("/flows");
        File f = LittleFS.open("/flows/" + name + ".json", "w");
        if (f) {
          String s = cSerialize(flowDoc);
          f.print(s);
          f.close();
        }
        xSemaphoreGiveRecursive(fsMutex);
      }
      
      server.send(200, "text/plain", "OK");
      rebuildWebhookCache();
    }
  });

  server.on("/api/flow", HTTP_DELETE, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") { server.send(400, "text/plain", "Missing name"); return; }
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
      if(!LittleFS.exists("/tables")) LittleFS.mkdir("/tables");
      File root = LittleFS.open("/tables");
      File file = root.openNextFile();
      while(file){
        String name = String(file.name());
        if(name.endsWith(".json")) {
          String tableName = name.substring(0, name.length() - 5);
          cJSON* item = cJSON_CreateObject();
          cJSON_AddStringToObject(item, "name", tableName.c_str());
          cJSON_AddNumberToObject(item, "size", file.size());
          cJSON_AddItemToArray(arr, item);
        }
        file = root.openNextFile();
      }
      root.close();
      xSemaphoreGiveRecursive(fsMutex);
    }
    String out = cSerialize(arr);
    cJSON_Delete(arr);
    server.send(200, "application/json", out);
  });

  server.on("/api/table", HTTP_POST, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") { server.send(400, "text/plain", "Missing name"); return; }
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      if(!LittleFS.exists("/tables")) LittleFS.mkdir("/tables");
      File f = LittleFS.open("/tables/" + name + ".json", "w");
      if (f) {
        f.print("[]");
        f.close();
        server.send(200, "text/plain", "OK");
      } else {
        server.send(500, "text/plain", "Error creating table");
      }
      xSemaphoreGiveRecursive(fsMutex);
    }
  });

  server.on("/api/table", HTTP_DELETE, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") { server.send(400, "text/plain", "Missing name"); return; }
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      LittleFS.remove("/tables/" + name + ".json");
      xSemaphoreGiveRecursive(fsMutex);
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/table/data", HTTP_GET, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") { server.send(400, "text/plain", "Missing name"); return; }
    String path = "/tables/" + name + ".json";
    String out = "[]";
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      if (LittleFS.exists(path)) {
        File f = LittleFS.open(path, "r");
        out = f.readString();
        f.close();
      }
      xSemaphoreGiveRecursive(fsMutex);
    }
    server.send(200, "application/json", out);
  });

  server.on("/api/run", HTTP_POST, []() {
    String name = sanitizeName(server.arg("name"));
    if(name == "") name = "default";
    if (loadFlow(name)) {
      stopExecution = false;
      server.send(200, "text/plain", "Started");
      startFlowFromTrigger(flowDoc, false, name);
    } else {
      server.send(404, "text/plain", "Not Found");
    }
  });

  server.on("/api/flow/status", HTTP_POST, []() {
    String name = server.arg("name");
    bool status = server.arg("enabled") == "true";
    if (loadFlow(name)) {
      cJSON* nodes = cGet(flowDoc, "nodes");
      cJSON* node;
      cJSON_ArrayForEach(node, nodes) {
        if (strcmp(cStr(node, "type"), "start") == 0) {
          cJSON* cfg = cGet(node, "config");
          if (cfg) cSetBool(cfg, "enabled", status);
          break;
        }
      }
      if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
        File f = LittleFS.open("/flows/" + name + ".json", "w");
        if (f) { f.print(cSerialize(flowDoc)); f.close(); }
        xSemaphoreGiveRecursive(fsMutex);
      }
      rebuildWebhookCache();
      server.send(200, "text/plain", "OK");
    } else {
      server.send(404, "text/plain", "Not Found");
    }
  });

  server.on("/api/stop", HTTP_POST, []() {
    stopExecution = true;
    server.send(200, "text/plain", "Stopping");
  });

  server.on("/api/wifi", HTTP_POST, []() {
    if (server.hasArg("plain")) {
      if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
        File f = LittleFS.open("/wifi.json", "w");
        if (f) { f.print(server.arg("plain")); f.close(); }
        xSemaphoreGiveRecursive(fsMutex);
      }
      server.send(200, "text/plain", "OK");
      delay(500);
      ESP.restart();
    }
  });

  server.on("/api/status", HTTP_GET, []() {
    cJSON* doc = cJSON_CreateObject();
    cJSON_AddBoolToObject(doc, "apMode", apMode);
    cJSON_AddStringToObject(doc, "ssid", wifi_ssid);
    cJSON_AddNumberToObject(doc, "heap", ESP.getFreeHeap());
    cJSON_AddStringToObject(doc, "version", FW_VERSION);
    cJSON_AddBoolToObject(doc, "tunnel", tunnelEnabled);
    String out = cSerialize(doc);
    cJSON_Delete(doc);
    server.send(200, "application/json", out);
  });

  // Tunnel Config Routes
  server.on("/api/tunnel/config", HTTP_GET, []() {
    cJSON* doc = cJSON_CreateObject();
    cJSON_AddBoolToObject(doc, "enabled", tunnelEnabled);
    cJSON_AddStringToObject(doc, "host", tunnelHost.c_str());
    cJSON_AddNumberToObject(doc, "port", tunnelPort);
    cJSON_AddStringToObject(doc, "protocol", tunnelProtocol.c_str());
    String out = cSerialize(doc);
    cJSON_Delete(doc);
    server.send(200, "application/json", out);
  });

  server.on("/api/tunnel/config", HTTP_POST, []() {
    if (server.hasArg("plain")) {
      cJSON* doc = cJSON_Parse(server.arg("plain").c_str());
      if (doc) {
        tunnelEnabled = cBool(doc, "enabled");
        tunnelHost = cStr(doc, "host", "domain.com");
        tunnelPort = cInt(doc, "port", 443);
        tunnelProtocol = cStr(doc, "protocol", "https");
        cJSON_Delete(doc);
      }
      if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
        File f = LittleFS.open("/tunnel.json", "w");
        if (f) {
          cJSON* saveDoc = cJSON_Parse(server.arg("plain").c_str());
          if (saveDoc) { String s = cSerialize(saveDoc); f.print(s); cJSON_Delete(saveDoc); }
          f.close();
        }
        xSemaphoreGiveRecursive(fsMutex);
      }
      server.send(200, "text/plain", "OK");
    }
  });

  server.onNotFound([]() {
    String uri = server.uri();
    broadcastEvent("{\"event\":\"log\",\"msg\":\"🔍︎ Server: Incoming request " + uri + "\"}");
    
    bool isDirectWebhook = uri.startsWith("/webhook/");
    
    if (isDirectWebhook) {
      auto normalize = [](String p) {
        p.trim();
        while(p.startsWith("/")) p = p.substring(1);
        while(p.endsWith("/")) p = p.substring(0, p.length() - 1);
        return p;
      };
      String triggerPath = normalize(uri.substring(9));
      String body = server.hasArg("plain") ? server.arg("plain") : "";
      
      for (const auto& ep : webhookEndpoints) {
         if (triggerPath == ep.nodeId || (ep.path.length() > 0 && triggerPath == normalize(ep.path)) || (ep.path.length() == 0 && triggerPath == "")) {
            if (ep.enabled) {
              executeWebhook(ep.flowName, ep.nodeId, body);
              server.send(200, "text/plain", "OK");
              return;
            }
         }
      }
      server.send(404, "text/plain", "No match found");
      return;
    }
    else if (apMode) {
      server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
    } else {
      broadcastEvent("{\"event\":\"log\",\"msg\":\"? 404: " + uri + "\"}");
      server.send(404, "text/plain", "Not Found");
    }
  });
}

#endif
