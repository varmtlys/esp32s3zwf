#ifndef ENGINE_H
#define ENGINE_H

#include "config.h"

struct ExecTask {
  String nodeId;
  String activeLoopId;
  String sourceNodeId;
};

void broadcastEvent(String json) {
  if (wsMutex && xSemaphoreTakeRecursive(wsMutex, portMAX_DELAY)) {
    webSocket.broadcastTXT(json);
    xSemaphoreGiveRecursive(wsMutex);
  }
}

bool cronMatch(const char* cron, struct tm* t) {
  if (!cron || strlen(cron) < 5) return false;
  char buf[64];
  strncpy(buf, cron, 63);
  buf[63] = '\0';
  
  char* fields[5];
  int i = 0;
  char* saveptr1;
  char* p = strtok_r(buf, " ", &saveptr1);
  while (p && i < 5) {
    fields[i++] = p;
    p = strtok_r(NULL, " ", &saveptr1);
  }
  if (i < 5) return false;
  
  auto match = [](const char* f, int val, bool isWeekday = false) -> bool {
    if (strcmp(f, "*") == 0) return true;
    int n = atoi(f);
    if (isWeekday && n == 7) n = 0;
    return (n == val);
  };
  
  if (!match(fields[0], t->tm_min)) return false;
  if (!match(fields[1], t->tm_hour)) return false;
  if (!match(fields[2], t->tm_mday)) return false;
  if (!match(fields[3], t->tm_mon + 1)) return false;
  if (!match(fields[4], t->tm_wday, true)) return false;
  
  return true;
}

String resolveVariables(String input, cJSON* currentContext = NULL, bool urlEncode = false) {
  if (!currentContext) currentContext = contextDoc;
  if (!currentContext) return input;
  bool found = true;
  int passes = 0;
  while (found && passes < 10) {
    found = false;
    passes++;
    int start = input.indexOf("{{");
    while (start != -1) {
      int end = input.indexOf("}}", start);
      if (end == -1) break;
      
      String placeholder = input.substring(start + 2, end);
      int dot = placeholder.indexOf('.');
      if (dot != -1) {
        String nodeId = placeholder.substring(0, dot);
        String path = placeholder.substring(dot + 1);
        
        cJSON* nodeCtx = cGet(currentContext, nodeId.c_str());
        if (nodeCtx) {
          cJSON* current = nodeCtx;
          int lastDot = 0;
          int nextDot = path.indexOf('.');
          bool fail = false;
          while (nextDot != -1) {
            String part = path.substring(lastDot, nextDot);
            cJSON* child = NULL;
            if (cJSON_IsArray(current) && part.length() > 0 && part.toInt() >= 0 && part.indexOf('.') == -1) {
              child = cJSON_GetArrayItem(current, part.toInt());
            } else {
              child = cGet(current, part.c_str());
            }
            if (child) {
              current = child;
              lastDot = nextDot + 1;
              nextDot = path.indexOf('.', lastDot);
            } else {
              fail = true; break;
            }
          }
          if (!fail) {
            String lastPart = path.substring(lastDot);
            cJSON* val = NULL;
            if (cJSON_IsArray(current) && lastPart.length() > 0 && lastPart.toInt() >= 0 && lastPart.indexOf('.') == -1) {
              val = cJSON_GetArrayItem(current, lastPart.toInt());
            } else {
              val = cGet(current, lastPart.c_str());
            }
            if (val) {
              String value;
              if (cJSON_IsString(val)) value = val->valuestring;
              else if (cJSON_IsNumber(val)) value = String(val->valuedouble);
              else if (cJSON_IsBool(val)) value = cJSON_IsTrue(val) ? "true" : "false";
              else {
                char* s = cJSON_PrintUnformatted(val);
                if (s) { value = String(s); cJSON_free(s); }
              }
              
              if (urlEncode) {
                value.replace(" ", "%20");
                value.replace("\n", "%0A");
                value.replace("\r", "%0D");
                value.replace("&", "%26");
                value.replace("=", "%3D");
                value.replace("?", "%3F");
                value.replace("#", "%23");
                value.replace("+", "%2B");
                value.replace("%", "%25");
              }
              input = input.substring(0, start) + value + input.substring(end + 2);
              found = true;
              start = input.indexOf("{{", start + value.length());
              if (start == -1) break;
              continue;
            }
          }
        }
      }
      start = input.indexOf("{{", start + 1);
    }
  }
  return input;
}

struct FlowExecParams {
  cJSON* flow;
  String name;
  std::vector<ExecTask> queue;
  cJSON* context;
};

void startFlowFromNodes(std::vector<ExecTask> queue, cJSON* currentFlowDoc, String flowName, cJSON* currentContext);

void flowExecTask(void* parameter) {
  FlowExecParams* p = (FlowExecParams*)parameter;
  cJSON* ctx = p->context;
  if (!ctx) ctx = cJSON_CreateObject();
  startFlowFromNodes(p->queue, p->flow, p->name, ctx);
  cJSON_Delete(ctx);
  cJSON_Delete(p->flow);
  delete p;
  vTaskDelete(NULL);
}

void startFlowInTask(std::vector<ExecTask> queue, cJSON* flow, String name, cJSON* initialContext = NULL) {
  if (ESP.getFreeHeap() < 30000) {
    broadcastEvent("{\"event\":\"log\",\"msg\":\"! Low mem: " + name + "\"}");
    if (initialContext) cJSON_Delete(initialContext);
    return;
  }
  
  FlowExecParams* p = new FlowExecParams();
  if (!p) {
    if (initialContext) cJSON_Delete(initialContext);
    return;
  }

  p->flow = cJSON_Duplicate(flow, true);
  if (!p->flow) {
    broadcastEvent("{\"event\":\"log\",\"msg\":\"! Dup fail\"}");
    delete p;
    if (initialContext) cJSON_Delete(initialContext);
    return;
  }
  
  p->name = name;
  p->queue = queue;
  p->context = initialContext;
  
  // Use priority 0 for background tasks to keep Core1 loop (WiFi/Server) responsive
  if (xTaskCreate(flowExecTask, "flowTask", 8192, p, 0, NULL) != pdPASS) {
      broadcastEvent("{\"event\":\"log\",\"msg\":\"! Task fail\"}");
      cJSON_Delete(p->flow);
      delete p;
      if (initialContext) cJSON_Delete(initialContext);
  }
}

void startFlowFromNodes(std::vector<ExecTask> queue, cJSON* currentFlowDoc, String flowName, cJSON* currentContext) {
  int safetyCounter = 0;
  if (!currentFlowDoc || !currentContext) {
    broadcastEvent("{\"event\":\"log\",\"msg\":\"! No flow/ctx\"}");
    return;
  }
  cJSON* nodes = cGet(currentFlowDoc, "nodes");
  cJSON* conns = cGet(currentFlowDoc, "connections");
  
  broadcastEvent("{\"event\":\"log\",\"msg\":\"* Run: " + flowName + " (" + String(queue.size()) + " )\"}");

  while (queue.size() > 0 && safetyCounter < 1000) {
    if (stopExecution) {
      broadcastEvent("{\"event\":\"log\",\"msg\":\"! Stopped\"}");
      broadcastEvent("{\"event\":\"stopped\"}");
      break;
    }
    ExecTask task = queue[0];
    queue.erase(queue.begin());
    String nodeId = task.nodeId;
    String activeLoopId = task.activeLoopId;
    String sourceNodeId = task.sourceNodeId;
    safetyCounter++;

    cJSON* node = NULL;
    cJSON* item;
    cJSON_ArrayForEach(item, nodes) {
      if (strcmp(cStr(item, "id"), nodeId.c_str()) == 0) { node = item; break; }
    }
    if (!node) {
      broadcastEvent("{\"event\":\"log\",\"msg\":\"! " + nodeId + " missing\"}");
      continue;
    }

    String type = cStr(node, "type");
    cJSON* config = cGet(node, "config");
    
    broadcastEvent("{\"event\":\"executing\",\"nodeId\":\"" + nodeId + "\"}");
    broadcastEvent("{\"event\":\"log\",\"msg\":\"> \" + nodeId + \" [\" + type + \"]\"}");

    String branchToTake = "out";

    if (type == "http") {
      HTTPClient http;
      String url = resolveVariables(String(cStr(config, "url")), currentContext, true);
      broadcastEvent("{\"event\":\"log\",\"msg\":\"GET: " + url + "\"}");
      if (!http.begin(url)) { broadcastEvent("{\"event\":\"log\",\"msg\":\"! bad url\"}"); continue; }
      http.setTimeout(10000); 
      String method = cStr(config, "method", "GET");
      
      String headersStr = cStr(config, "headers", "");
      if (headersStr.length() > 0) {
        headersStr = resolveVariables(headersStr, currentContext);
        int lastIdx = 0;
        while (lastIdx < (int)headersStr.length()) {
          int nextLine = headersStr.indexOf('\n', lastIdx);
          if (nextLine == -1) nextLine = headersStr.length();
          String line = headersStr.substring(lastIdx, nextLine);
          line.trim();
          int colon = line.indexOf(':');
          if (colon != -1) {
             String hKey = line.substring(0, colon); hKey.trim();
             String hVal = line.substring(colon + 1); hVal.trim();
             http.addHeader(hKey, hVal);
          }
          lastIdx = nextLine + 1;
        }
      }

      int code = -1;
      String bodyStr = resolveVariables(String(cStr(config, "body")), currentContext);
      if (method == "POST") code = http.POST(bodyStr);
      else if (method == "PUT") code = http.PUT(bodyStr);
      else if (method == "PATCH") code = http.PATCH(bodyStr);
      else if (method == "DELETE") code = http.sendRequest("DELETE", bodyStr);
      else code = http.GET();
      
      broadcastEvent("{\"event\":\"log\",\"msg\":\"~ HTTP:" + String(code) + "\"}");

      cJSON* ctx = cGet(currentContext, nodeId.c_str());
      if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
      cSetInt(ctx, "status", code);
      if (code > 0) {
        String payload = http.getString();
        if(payload.length() > 5000) payload = payload.substring(0, 5000);
        cSet(ctx, "data", payload.c_str());
        cJSON* parsed = cJSON_Parse(payload.c_str());
        if (parsed) {
          cJSON_DeleteItemFromObject(ctx, "json");
          cJSON_AddItemToObject(ctx, "json", parsed);
          cJSON_DeleteItemFromObject(ctx, "data");
        }
      }
      http.end();
    } 
    else if (type == "delay") {
      int ms = cInt(config, "ms", 1000);
      if (ms <= 0) ms = 1000;
      broadcastEvent("{\"event\":\"log\",\"msg\":\"~ Wait:" + String(ms) + "ms...\"}");
      int elapsed = 0;
      while (elapsed < ms) {
        if (stopExecution) break;
        delay(50);
        yield();
        elapsed += 50;
      }
    } 
    else if (type == "condition") {
      String v1 = resolveVariables(String(cStr(config, "value1")), currentContext);
      String v2 = resolveVariables(String(cStr(config, "value2")), currentContext);
      String op = cStr(config, "op", "==");
      bool res = false;
      if (op == "==") res = (v1 == v2);
      else if (op == "!=") res = (v1 != v2);
      else if (op == ">") res = (v1.toFloat() > v2.toFloat());
      else if (op == "<") res = (v1.toFloat() < v2.toFloat());
      else if (op == ">=") res = (v1.toFloat() >= v2.toFloat());
      else if (op == "<=") res = (v1.toFloat() <= v2.toFloat());
      else if (op == "contains") res = (v1.indexOf(v2) != -1);
      else if (op == "n-contains") res = (v1.indexOf(v2) == -1);
      else if (op == "empty") { String t = v1; t.trim(); res = (t.length() == 0); }
      else if (op == "n-empty") { String t = v1; t.trim(); res = (t.length() > 0); }
      else res = (v1 == v2);
      
      broadcastEvent("{\"event\":\"log\",\"msg\":\"? Condition: '" + v1 + "' " + op + " '" + v2 + "' -> " + (res ? "TRUE" : "FALSE") + "\"}");
      
      cJSON* ctx = cGet(currentContext, nodeId.c_str());
      if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
      cSetBool(ctx, "result", res);
      branchToTake = res ? "true" : "false";
    }
    else if (type == "telegram") {
      HTTPClient http;
      String token = resolveVariables(String(cStr(config, "token")), currentContext);
      String method = cStr(config, "method", "sendMessage");
      String url = "https://api.telegram.org/bot" + token + "/" + method;
      broadcastEvent("{\"event\":\"log\",\"msg\":\"@ TG: " + method + "...\"}");
      
      cJSON* bodyDoc = cJSON_CreateObject();
      cJSON_AddStringToObject(bodyDoc, "chat_id", resolveVariables(String(cStr(config, "chat_id")), currentContext).c_str());
      
      if (method == "sendMessage") {
        cJSON_AddStringToObject(bodyDoc, "text", resolveVariables(String(cStr(config, "text")), currentContext).c_str());
      } else if (method == "sendPhoto") {
        cJSON_AddStringToObject(bodyDoc, "photo", resolveVariables(String(cStr(config, "url")), currentContext).c_str());
        cJSON_AddStringToObject(bodyDoc, "caption", resolveVariables(String(cStr(config, "caption")), currentContext).c_str());
      }
      
      String body = cSerialize(bodyDoc);
      cJSON_Delete(bodyDoc);
      
      http.begin(url);
      http.addHeader("Content-Type", "application/json");
      int code = http.POST(body);
      broadcastEvent("{\"event\":\"log\",\"msg\":\"@ TG:" + String(code) + "\"}");
      
      cJSON* ctx = cGet(currentContext, nodeId.c_str());
      if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
      cSetInt(ctx, "status", code);
      if (code > 0) {
        cSet(ctx, "data", http.getString().c_str());
      }
      http.end();
    }
    else if (type == "transform") {
      String script = cStr(config, "script");
      broadcastEvent("{\"event\":\"log\",\"msg\":\"f Script\"}");
      int lastIdx = 0;
      while (lastIdx < (int)script.length()) {
        if (stopExecution) break;
        int nextLine = script.indexOf('\n', lastIdx);
        if (nextLine == -1) nextLine = script.length();
        String line = script.substring(lastIdx, nextLine);
        line.trim();
        if (line.startsWith("SET ")) {
          int eq = line.indexOf('=');
          if (eq != -1) {
            String key = line.substring(4, eq); key.trim();
            String expr = line.substring(eq + 1); expr.trim();
            expr = resolveVariables(expr, currentContext);
            
            cJSON* ctx = cGet(currentContext, nodeId.c_str());
            if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
            
            if (expr.indexOf('+') != -1) {
              cJSON_DeleteItemFromObject(ctx, key.c_str());
              cJSON_AddNumberToObject(ctx, key.c_str(), expr.substring(0, expr.indexOf('+')).toFloat() + expr.substring(expr.indexOf('+')+1).toFloat());
            } else if (expr.indexOf('-') != -1) {
              cJSON_DeleteItemFromObject(ctx, key.c_str());
              cJSON_AddNumberToObject(ctx, key.c_str(), expr.substring(0, expr.indexOf('-')).toFloat() - expr.substring(expr.indexOf('-')+1).toFloat());
            } else if (expr.indexOf('*') != -1) {
              cJSON_DeleteItemFromObject(ctx, key.c_str());
              cJSON_AddNumberToObject(ctx, key.c_str(), expr.substring(0, expr.indexOf('*')).toFloat() * expr.substring(expr.indexOf('*')+1).toFloat());
            } else if (expr.indexOf('/') != -1) {
              float v2 = expr.substring(expr.indexOf('/')+1).toFloat();
              cJSON_DeleteItemFromObject(ctx, key.c_str());
              cJSON_AddNumberToObject(ctx, key.c_str(), (v2 != 0) ? expr.substring(0, expr.indexOf('/')).toFloat() / v2 : 0);
            } else {
              cSet(ctx, key.c_str(), expr.c_str());
            }
          }
        }
        lastIdx = nextLine + 1;
      }
    }
    else if (type == "loop") {
      int count = cInt(config, "count", 1);
      int current = 0;
      cJSON* ctx = cGet(currentContext, nodeId.c_str());
      if (ctx) current = cInt(ctx, "index", 0);
      else { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
      
      if (current < count) {
        cSetInt(ctx, "index", current + 1);
        branchToTake = "body";
        activeLoopId = nodeId;
        broadcastEvent("{\"event\":\"log\",\"msg\":\"L L" + nodeId + ": " + String(current + 1) + "/" + String(count) + "\"}");
      } else {
        cSetInt(ctx, "index", 0);
        branchToTake = "done";
      }
    }
    else if (type == "read_table") {
      String table = cStr(config, "table", "");
      table.trim();
      table.replace("/", "");
      table.replace("..", "");
      if (table.length() > 0) {
        String path = "/tables/" + table + ".json";
        broadcastEvent("{\"event\":\"log\",\"msg\":\"{R:" + path + "\"}");
        
        cJSON* content = NULL;
        if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
          if (LittleFS.exists(path)) {
            File f = LittleFS.open(path, "r");
            content = cParseFile(f);
            f.close();
          }
          xSemaphoreGiveRecursive(fsMutex);
        }
        
        cJSON* ctx = cGet(currentContext, nodeId.c_str());
        if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
        
        cJSON_DeleteItemFromObject(ctx, "data"); 
        if (content && cJSON_IsArray(content)) {
          cJSON_AddItemToObject(ctx, "data", content);
          cJSON_DeleteItemFromObject(ctx, "count");
          cJSON_AddNumberToObject(ctx, "count", cJSON_GetArraySize(content));
          broadcastEvent("{\"event\":\"log\",\"msg\":\"{ " + String(cJSON_GetArraySize(content)) + "\"}");
        } else {
          cJSON_AddItemToObject(ctx, "data", cJSON_CreateArray());
          cSetInt(ctx, "count", 0);
          if(content) cJSON_Delete(content);
          broadcastEvent("{\"event\":\"log\",\"msg\":\"! bad tbl\"}");
        }
      }
      branchToTake = "out";
    }
    else if (type == "write_table") {
      String table = cStr(config, "table", "");
      table.trim();
      table.replace("/", "");
      table.replace("..", "");
      String mode = cStr(config, "write_mode", "append");
      String dataStr = resolveVariables(String(cStr(config, "data", "{}")), currentContext);
      broadcastEvent("{\"event\":\"log\",\"msg\":\"} W:" + table + " [" + mode + "]\"}");
      
      cJSON* item = cJSON_Parse(dataStr.c_str());
      if (item) {
        if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
          cJSON* content = NULL;
          String path = "/tables/" + table + ".json";
          if (mode == "append" && LittleFS.exists(path)) {
            File f = LittleFS.open(path, "r");
            content = cParseFile(f);
            f.close();
          }
          
          if (!content || !cJSON_IsArray(content)) {
            if(content) cJSON_Delete(content);
            content = cJSON_CreateArray();
          }
          
          cJSON_AddItemToArray(content, item);
          
          File f = LittleFS.open(path, "w");
          if (f) {
            char* s = cJSON_PrintUnformatted(content);
            if (s) { f.print(s); cJSON_free(s); }
            f.close();
          }
          cJSON_Delete(content);
          xSemaphoreGiveRecursive(fsMutex);
        }
      } else {
        broadcastEvent("{\"event\":\"log\",\"msg\":\"! bad json\"}");
      }
      branchToTake = "out";
    }
    else if (type == "loop_array") {
      cJSON* ctx = cGet(currentContext, nodeId.c_str());
      if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(currentContext, nodeId.c_str(), ctx); }
      
      int current = cInt(ctx, "index", 0);
      cJSON* arr = cGet(ctx, "_arr");
      
      if (!arr || !cJSON_IsArray(arr)) {
        String var = cStr(config, "array", "");
        if (var.length() > 0) {
          String resolved = resolveVariables(var, currentContext);
          arr = cJSON_Parse(resolved.c_str());
          if (arr && !cJSON_IsArray(arr)) { cJSON_Delete(arr); arr = NULL; }
        }
        
        if (!arr && sourceNodeId.length() > 0) {
          cJSON* srcCtx = cGet(currentContext, sourceNodeId.c_str());
          if (srcCtx) {
            const char* fields[] = {"data", "json", "result", "body", "payload", "items", "rows"};
            for (const char* f : fields) {
              cJSON* foundField = cGet(srcCtx, f);
              if (foundField && cJSON_IsArray(foundField)) {
                arr = cJSON_Duplicate(foundField, true);
                break;
              }
            }
          }
        }
        
        if (arr && cJSON_IsArray(arr)) {
          cJSON_DeleteItemFromObject(ctx, "_arr");
          cJSON_AddItemToObject(ctx, "_arr", arr);
        }
      }
      
      if (arr && cJSON_IsArray(arr)) {
        int size = cJSON_GetArraySize(arr);
        if (current < size) {
          cJSON_DeleteItemFromObject(ctx, "cur_data");
          cJSON_AddItemToObject(ctx, "cur_data", cJSON_Duplicate(cJSON_GetArrayItem(arr, current), true));
          cSetInt(ctx, "index", current + 1);
          branchToTake = "body";
          activeLoopId = nodeId;
          broadcastEvent("{\"event\":\"log\",\"msg\":\"A A" + nodeId + ": " + String(current + 1) + "/" + String(size) + "\"}");
        } else {
          cSetInt(ctx, "index", 0);
          cJSON_DeleteItemFromObject(ctx, "_arr"); 
          branchToTake = "done";
        }
      } else {
        broadcastEvent("{\"event\":\"log\",\"msg\":\"! LArray: No valid array found to iterate.\"}");
        branchToTake = "done";
      }
    }
    else if (type == "break_loop") {
      String targetId = cStr(config, "loop_id", "");
      if (targetId.length() == 0) targetId = activeLoopId;
      broadcastEvent("{\"event\":\"log\",\"msg\":\"X X:" + targetId + "\"}");
      cJSON* targetCtx = cGet(currentContext, targetId.c_str());
      if (targetCtx) {
        cSetInt(targetCtx, "index", 999999);
        cJSON* cn;
        cJSON_ArrayForEach(cn, conns) {
          if (strcmp(cStr(cn, "from"), targetId.c_str()) == 0) {
            if (strcmp(cStr(cn, "fromPort"), "done") == 0) {
              queue.push_back({String(cStr(cn, "to")), activeLoopId, nodeId});
            }
          }
        }
      }
      branchToTake = "__none__";
    }

    cJSON* conn;
    int nextCount = 0;
    cJSON_ArrayForEach(conn, conns) {
      if (strcmp(cStr(conn, "from"), nodeId.c_str()) == 0) {
        String fromPort = cStr(conn, "fromPort", "out");
        if (fromPort == branchToTake) {
          queue.push_back({String(cStr(conn, "to")), activeLoopId, nodeId});
          nextCount++;
        }
      }
    }
    if (nextCount > 0) broadcastEvent("{\"event\":\"log\",\"msg\":\"> Node " + nodeId + " ->" + String(nextCount) + " \"}");
    else if (branchToTake != "__none__" && type != "break_loop") broadcastEvent("{\"event\":\"log\",\"msg\":\". Node " + nodeId + " .\"}");
    
    yield();
  }

  unsigned long now = time(NULL);
  bool changed = false;
  cJSON* nodesArr = cGet(currentFlowDoc, "nodes");
  cJSON* n;
  cJSON_ArrayForEach(n, nodesArr) {
    if (strcmp(cStr(n, "type"), "start") == 0) {
      cJSON* cfg = cGet(n, "config");
      if (cfg) { 
        cJSON_DeleteItemFromObject(cfg, "last_finished");
        cJSON_AddNumberToObject(cfg, "last_finished", now); 
        changed = true; 
      }
      break;
    }
  }
  
  if (changed && flowName != "") {
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      File f = LittleFS.open("/flows/" + flowName + ".json", "w");
      if (f) { String s = cSerialize(currentFlowDoc); f.print(s); f.close(); }
      xSemaphoreGiveRecursive(fsMutex);
    }
  }

  broadcastEvent("{\"event\":\"finished\"}");
  broadcastEvent("{\"event\":\"log\",\"msg\":\"= " + flowName + " done\"}");
}

void startFlowFromTrigger(cJSON* currentFlowDoc, bool isSchedule = false, String flowName = "") {
  if (!currentFlowDoc) return;
  std::vector<ExecTask> queue;
  time_t now_t = time(NULL);
  struct tm timeinfo;
  bool timeValid = getLocalTime(&timeinfo);
  bool changed = false;

  cJSON* nodesArr = cGet(currentFlowDoc, "nodes");
  cJSON* node;
  cJSON_ArrayForEach(node, nodesArr) {
    if (strcmp(cStr(node, "type"), "start") != 0) continue;
    cJSON* config = cGet(node, "config");
    if (!config) continue;
    String mode = cStr(config, "mode", "manual");
    
    if (isSchedule) {
      if (mode == "schedule" && cBool(config, "enabled")) {
        String schedType = cStr(config, "schedType", "period");
        bool shouldRun = false;

        if (schedType == "cron") {
          if (timeValid) {
            String cronStr = cStr(config, "cron", "* * * * *");
            uint32_t lastRun = (uint32_t)cInt(config, "last_run", 0);
            // Check if it matches cron AND hasn't run in this minute already
            if (cronMatch(cronStr.c_str(), &timeinfo)) {
               // lastRun is unix timestamp. Check if same minute.
               if (now_t / 60 > lastRun / 60) {
                 shouldRun = true;
               }
            }
          }
        } else {
          // Period mode
          uint32_t interval = (uint32_t)cInt(config, "interval", 60);
          uint32_t lastRun = (uint32_t)cInt(config, "last_run", 0);
          uint32_t lastFinished = (uint32_t)cInt(config, "last_finished", 0);
          String anchor = cStr(config, "anchor", "start");
          bool immediate = cBool(config, "immediate");

          if (lastRun == 0) {
            if (immediate) shouldRun = true;
            else { 
                cJSON_DeleteItemFromObject(config, "last_run");
                cJSON_AddNumberToObject(config, "last_run", (double)now_t);
                cJSON_DeleteItemFromObject(config, "last_finished");
                cJSON_AddNumberToObject(config, "last_finished", (double)now_t);
                changed = true; 
            }
          } else {
            uint32_t baseTime = (anchor == "end") ? lastFinished : lastRun;
            if ((uint32_t)now_t - baseTime >= interval) shouldRun = true;
          }
        }

        if (shouldRun) {
          cJSON_DeleteItemFromObject(config, "last_run");
          cJSON_AddNumberToObject(config, "last_run", (double)now_t);
          changed = true;
          
          std::vector<ExecTask> q;
          q.push_back({String(cStr(node, "id")), "", ""});
          startFlowInTask(q, currentFlowDoc, flowName, NULL);
        }
      }
    } else {
      std::vector<ExecTask> q;
      q.push_back({String(cStr(node, "id")), "", ""});
      startFlowInTask(q, currentFlowDoc, flowName, NULL);
      cJSON_DeleteItemFromObject(config, "last_run");
      cJSON_AddNumberToObject(config, "last_run", (double)now_t);
      changed = true;
    }
  }

  if (changed && flowName != "") {
    if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
      File f = LittleFS.open("/flows/" + flowName + ".json", "w");
      if (f) { String s = cSerialize(currentFlowDoc); f.print(s); f.close(); }
      xSemaphoreGiveRecursive(fsMutex);
    }
  }
}

void startFlowFromNode(String nodeId, cJSON* currentFlowDoc, String flowName = "", cJSON* initialContext = NULL) {
  std::vector<ExecTask> queue;
  queue.push_back({nodeId, "", ""});
  stopExecution = false;
  startFlowInTask(queue, currentFlowDoc, flowName, initialContext);
}

bool startFlowFromFile(String name) {
  String path = "/flows/" + name + ".json";
  cJSON* tmp = NULL;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    if (LittleFS.exists(path)) {
      File f = LittleFS.open(path, "r");
      tmp = cParseFile(f);
      f.close();
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
  if (tmp) {
    stopExecution = false;
    startFlowFromTrigger(tmp, false, name);
    cJSON_Delete(tmp);
    return true;
  }
  return false;
}

struct WebhookQueueItem {
  String flowName;
  String nodeId;
  String body;
};

std::vector<WebhookQueueItem> webhookQueue;
SemaphoreHandle_t webhookQueueMutex = NULL;

void processWebhookItem(String flowName, String nodeId, String body) {
  cJSON* doc = NULL;
  bool fromCache = false;

  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    if (flowCache.count(flowName)) {
      doc = flowCache[flowName];
      fromCache = true;
    } else {
      File f = LittleFS.open("/flows/" + flowName + ".json", "r");
      if (f) { doc = cParseFile(f); f.close(); }
    }
    if (!doc) { xSemaphoreGiveRecursive(fsMutex); return; }

    if (ESP.getFreeHeap() < 30000) {
      broadcastEvent("{\"event\":\"log\",\"msg\":\"Low mem wh\"}");
      if (!fromCache) { cJSON_Delete(doc); doc = NULL; }
      xSemaphoreGiveRecursive(fsMutex);
      return;
    }

    cJSON* initCtx = cJSON_CreateObject();
    cJSON* nodeCtx = cJSON_CreateObject();
    cJSON_AddStringToObject(nodeCtx, "body", body.c_str());
    cJSON* parsed = cJSON_Parse(body.c_str());
    if (parsed) cJSON_AddItemToObject(nodeCtx, "json", parsed);
    cJSON_AddItemToObject(initCtx, nodeId.c_str(), nodeCtx);

    stopExecution = false;

    std::vector<ExecTask> queue;
    queue.push_back({nodeId, "", ""});

    cJSON* flowCpy = cJSON_Duplicate(doc, true);
    xSemaphoreGiveRecursive(fsMutex);
    if (flowCpy) {
      startFlowFromNodes(queue, flowCpy, flowName, initCtx);
      cJSON_Delete(flowCpy);
    }
    cJSON_Delete(initCtx);
    if (!fromCache) cJSON_Delete(doc);
  }
}

void webhookWorkerTask(void* parameter) {
  while (true) {
    WebhookQueueItem item;
    bool hasItem = false;
    
    if (webhookQueueMutex && xSemaphoreTake(webhookQueueMutex, portMAX_DELAY)) {
      if (webhookQueue.size() > 0) {
        item = webhookQueue[0];
        webhookQueue.erase(webhookQueue.begin());
        hasItem = true;
      }
      xSemaphoreGive(webhookQueueMutex);
    }
    
    if (hasItem) {
      processWebhookItem(item.flowName, item.nodeId, item.body);
      yield();
    } else {
      delay(100);
    }
  }
}

void initWebhookWorker() {
  if (!webhookQueueMutex) {
    webhookQueueMutex = xSemaphoreCreateMutex();
    // Start background webhook processor task
    xTaskCreate(webhookWorkerTask, "webhookWorker", 8192, NULL, 0, NULL);
  }
}

// Inline webhook execution - queues for background worker
void executeWebhook(String flowName, String nodeId, String body) {
  if (webhookQueueMutex && xSemaphoreTake(webhookQueueMutex, portMAX_DELAY)) {
    if (webhookQueue.size() < 20 && ESP.getFreeHeap() > 40000) {
      webhookQueue.push_back({flowName, nodeId, body});
      broadcastEvent("{\"event\":\"log\",\"msg\":\"<< HQ:" + String(webhookQueue.size()) + ")\"}");
    } else {
      broadcastEvent("{\"event\":\"log\",\"msg\":\"!HQfull\"}");
    }
    xSemaphoreGive(webhookQueueMutex);
  }
}

void rebuildWebhookCache() {
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    for (auto const& [name, doc] : flowCache) {
      if (doc) cJSON_Delete(doc);
    }
    flowCache.clear();
    webhookEndpoints.clear();
    
    if (LittleFS.exists("/flows")) {
      File root = LittleFS.open("/flows");
      File file = root.openNextFile();
      while (file) {
        String name = String(file.name());
        if (name.endsWith(".json")) {
          String flowName = name.substring(0, name.length() - 5);
          File f = LittleFS.open("/flows/" + name, "r");
          cJSON* doc = cParseFile(f);
          f.close();
          if (doc) {
            bool hasWebhook = false;
            bool enabled = false;
            cJSON* nodes = cGet(doc, "nodes");
            cJSON* n;
            cJSON_ArrayForEach(n, nodes) {
              if (strcmp(cStr(n, "type"), "start") == 0) {
                cJSON* cfg = cGet(n, "config");
                enabled = cBool(cfg, "enabled");
                if (strcmp(cStr(cfg, "mode"), "webhook") == 0) {
                  WebhookEndpoint ep;
                  ep.flowName = flowName;
                  ep.nodeId = cStr(n, "id");
                  ep.path = cStr(cfg, "path", "");
                  ep.enabled = enabled;
                  webhookEndpoints.push_back(ep);
                  hasWebhook = true;
                }
                break;
              }
            }
            // Cache if enabled (schedules or webhooks)
            if (enabled) flowCache[flowName] = doc;
            else cJSON_Delete(doc);
          }
        }
        file = root.openNextFile();
      }
      root.close();
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
}

void checkAndRunSchedules() {
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    for (auto const& [name, doc] : flowCache) {
      if (doc) startFlowFromTrigger(doc, true, name);
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
}

#endif
