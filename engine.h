#ifndef ENGINE_H
#define ENGINE_H

#include "config.h"

struct ExecTask {
  String nodeId;
  String activeLoopId;
  String sourceNodeId;
};

inline String sanitizeTableName(String name) {
  name.trim();
  name.replace("/", "");
  name.replace("\\", "");
  name.replace("..", "");
  return name;
}

// Recursive descent over + - * / ( ) and unary signs. ok turns false when the
// text is not pure arithmetic, so the caller can keep it as a string.
struct ArithParser {
  const char* p;
  bool ok = true;
  int depth = 0;

  void skip() { while (*p == ' ' || *p == '\t') p++; }
  double factor() {
    double v = 0;
    if (++depth > 20) ok = false;
    skip();
    if (!ok) {}
    else if (*p == '-') { p++; v = -factor(); }
    else if (*p == '+') { p++; v = factor(); }
    else if (*p == '(') {
      p++; v = sum(); skip();
      if (*p == ')') p++; else ok = false;
    }
    else if (isdigit((unsigned char)*p) || *p == '.') {
      char* end;
      v = strtod(p, &end);
      if (end == p) ok = false;
      p = end;
    }
    else ok = false;
    depth--;
    return v;
  }
  double product() {
    double v = factor();
    for (skip(); ok && (*p == '*' || *p == '/'); skip()) {
      char op = *p++;
      double r = factor();
      if (op == '*') v *= r;
      else v = (r == 0) ? 0 : v / r;
    }
    return v;
  }
  double sum() {
    double v = product();
    for (skip(); ok && (*p == '+' || *p == '-'); skip()) {
      char op = *p++;
      double r = product();
      v = (op == '+') ? v + r : v - r;
    }
    return v;
  }
};

inline double evaluateArithmetic(const String& expr, bool* ok = NULL) {
  ArithParser a;
  a.p = expr.c_str();
  double v = a.sum();
  a.skip();
  if (*a.p) a.ok = false;
  if (ok) *ok = a.ok;
  return a.ok ? v : 0;
}

// Operators count only in the script itself, not inside {{...}}: a date that
// arrives in a variable must stay a date.
inline bool hasOperator(const String& raw) {
  int depth = 0;
  for (int i = 0; i < (int)raw.length(); i++) {
    char c = raw[i];
    if (c == '{') depth++;
    else if (c == '}') depth--;
    else if (depth == 0 && (c == '+' || c == '-' || c == '*' || c == '/')) return true;
  }
  return false;
}

void broadcastEvent(String json) {
  if (wsMutex && xSemaphoreTakeRecursive(wsMutex, portMAX_DELAY)) {
    webSocket.broadcastTXT(json);
    xSemaphoreGiveRecursive(wsMutex);
  }
}

// Builds the event with cJSON so quotes in msg can't break it
void logEvent(const String& msg) {
  cJSON* o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "event", "log");
  cJSON_AddStringToObject(o, "msg", msg.c_str());
  broadcastEvent(cSerialize(o));
  cJSON_Delete(o);
}

// One cron field: "*", "N", "A-B", each with an optional "/STEP", comma separated.
// Returns 1 match, 0 no match, -1 syntax error.
inline int cronField(const char* f, int val, int lo, int hi) {
  int res = 0;
  while (true) {
    char* end;
    int a = lo, b = hi, step = 1;
    if (*f == '*') f++;
    else {
      if (!isdigit((unsigned char)*f)) return -1;
      a = b = strtol(f, &end, 10); f = end;
      if (*f == '-') {
        if (!isdigit((unsigned char)*++f)) return -1;
        b = strtol(f, &end, 10); f = end;
      }
      else if (*f == '/') b = hi;
    }
    if (*f == '/') {
      if (!isdigit((unsigned char)*++f)) return -1;
      step = strtol(f, &end, 10); f = end;
    }
    if (a < lo || b > hi || a > b || step < 1) return -1;
    if (val >= a && val <= b && (val - a) % step == 0) res = 1;
    if (*f == '\0') return res;
    if (*f++ != ',') return -1;
  }
}

// Returns 1 match, 0 no match, -1 syntax error.
inline int cronCheck(const char* cron, const struct tm* t) {
  if (!cron || !t || strlen(cron) > 127) return -1;
  char buf[128];
  strcpy(buf, cron);
  char* fields[5];
  char* save;
  int n = 0;
  for (char* p = strtok_r(buf, " \t", &save); p; p = strtok_r(NULL, " \t", &save)) {
    if (n == 5) return -1;
    fields[n++] = p;
  }
  if (n < 5) return -1;

  int minute = cronField(fields[0], t->tm_min, 0, 59);
  int hour = cronField(fields[1], t->tm_hour, 0, 23);
  int mday = cronField(fields[2], t->tm_mday, 1, 31);
  int month = cronField(fields[3], t->tm_mon + 1, 1, 12);
  int wday = cronField(fields[4], t->tm_wday, 0, 7);
  if (wday == 0 && t->tm_wday == 0) wday = cronField(fields[4], 7, 0, 7);  // Sunday is 0 and 7
  if (minute < 0 || hour < 0 || mday < 0 || month < 0 || wday < 0) return -1;

  // Standard cron: when both day fields are restricted, either one is enough
  bool day = (fields[2][0] != '*' && fields[4][0] != '*') ? (mday || wday) : (mday && wday);
  return minute && hour && month && day;
}

inline bool cronMatch(const char* cron, const struct tm* t) { return cronCheck(cron, t) == 1; }

enum { VAR_PLAIN, VAR_URL, VAR_JSON };

// ref is "node.path.to.value"; numeric parts index arrays
inline cJSON* findVariable(cJSON* context, const String& ref) {
  if (ref.indexOf('.') == -1) return NULL;
  cJSON* cur = context;
  int pos = 0;
  while (cur) {
    int dot = ref.indexOf('.', pos);
    String part = (dot == -1) ? ref.substring(pos) : ref.substring(pos, dot);
    if (cJSON_IsArray(cur) && part.length() > 0 && isdigit((unsigned char)part[0])) cur = cJSON_GetArrayItem(cur, part.toInt());
    else cur = cGet(cur, part.c_str());
    if (dot == -1) break;
    pos = dot + 1;
  }
  return cur;
}

inline String urlEscape(String v) {
  v.replace("%", "%25");
  v.replace(" ", "%20");
  v.replace("\n", "%0A");
  v.replace("\r", "%0D");
  v.replace("&", "%26");
  v.replace("=", "%3D");
  v.replace("?", "%3F");
  v.replace("#", "%23");
  v.replace("+", "%2B");
  return v;
}

// Replaces {{node.path}}. Placeholders may nest ({{t.data.{{loop.index}}.name}}),
// but substituted values are never expanded again: they can come from a public
// webhook, and a self-referencing body would grow until the heap is gone.
// VAR_JSON escapes strings that land inside a quoted JSON string.
String resolveVariables(const String& in, cJSON* context, int mode = VAR_PLAIN) {
  if (!context) return in;
  String out;
  bool inStr = false, esc = false;
  int len = in.length(), pos = 0;

  auto literal = [&](int from, int to) {
    if (mode == VAR_JSON) {
      for (int i = from; i < to; i++) {
        if (esc) esc = false;
        else if (in[i] == '\\') esc = inStr;
        else if (in[i] == '"') inStr = !inStr;
      }
    }
    out += in.substring(from, to);
  };

  while (true) {
    int start = in.indexOf("{{", pos);
    if (start == -1) break;
    int depth = 1, end = start + 2;
    while (end < len - 1) {
      if (in[end] == '{' && in[end + 1] == '{') { depth++; end += 2; }
      else if (in[end] == '}' && in[end + 1] == '}') { if (--depth == 0) break; end += 2; }
      else end++;
    }
    literal(pos, start);
    if (depth > 0) {  // unterminated: keep the braces, look further
      out += "{{";
      pos = start + 2;
      continue;
    }
    String ref = resolveVariables(in.substring(start + 2, end), context);
    pos = end + 2;
    cJSON* val = findVariable(context, ref);
    if (!val) { out += "{{" + ref + "}}"; continue; }

    String value;
    bool escape = mode == VAR_JSON && inStr;
    if (cJSON_IsString(val) && !escape) value = val->valuestring;
    else {
      value = cSerialize(val);
      if (cJSON_IsString(val)) value = value.substring(1, value.length() - 1);
    }
    out += (mode == VAR_URL) ? urlEscape(value) : value;
  }
  literal(pos, len);
  return out;
}

inline cJSON* findStartNode(cJSON* flow) {
  cJSON* n;
  cJSON_ArrayForEach(n, cGet(flow, "nodes")) {
    if (strcmp(cStr(n, "type"), "start") == 0) return n;
  }
  return NULL;
}

// Output of a node inside the run context, created on first use
inline cJSON* nodeContext(cJSON* context, const String& nodeId) {
  cJSON* ctx = cGet(context, nodeId.c_str());
  if (!ctx) { ctx = cJSON_CreateObject(); cJSON_AddItemToObject(context, nodeId.c_str(), ctx); }
  return ctx;
}

// Schedule state lives in RAM, not in the flow file: a finished run must not
// overwrite the user's edits, and saving a flow must not restart its timer.
struct FlowState {
  long base = 0;          // uptime of the last start (or finish when anchor is "end")
  long cronMinute = 0;    // epoch minute of the last cron run
  time_t savedEpoch = 0;  // last run restored from flash, applied once the clock is set
  bool running = false;
};
std::map<String, FlowState> flowState;  // guarded by fsMutex

// Shorter periods simply start over after a reboot, which saves flash writes
const int PERSIST_MIN_INTERVAL = 600;
const char* const STATE_FILE = "/state.json";

inline long uptimeSec() { return (long)(esp_timer_get_time() / 1000000); }
inline bool clockValid() { return time(NULL) > 1600000000; }

struct FlowExecParams {
  cJSON* flow;
  String name;
  std::vector<ExecTask> queue;
  cJSON* context;
  bool scheduled;
};

void startFlowFromNodes(std::vector<ExecTask> queue, cJSON* currentFlowDoc, String flowName, cJSON* currentContext);

void flowExecTask(void* parameter) {
  FlowExecParams* p = (FlowExecParams*)parameter;
  cJSON* ctx = p->context;
  if (!ctx) ctx = cJSON_CreateObject();
  startFlowFromNodes(p->queue, p->flow, p->name, ctx);
  if (p->scheduled && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    auto it = flowState.find(p->name);
    if (it != flowState.end()) {
      it->second.running = false;
      if (strcmp(cStr(cGet(findStartNode(p->flow), "config"), "anchor"), "end") == 0) it->second.base = uptimeSec();
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
  cJSON_Delete(ctx);
  cJSON_Delete(p->flow);
  delete p;
  vTaskDelete(NULL);
}

bool startFlowInTask(std::vector<ExecTask> queue, cJSON* flow, String name, bool scheduled = false) {
  if (ESP.getFreeHeap() < 30000) {
    logEvent("! Low mem: " + name);
    return false;
  }

  FlowExecParams* p = new FlowExecParams();
  p->flow = cJSON_Duplicate(flow, true);
  if (!p->flow) {
    logEvent("! Dup fail");
    delete p;
    return false;
  }
  p->name = name;
  p->queue = queue;
  p->context = NULL;
  p->scheduled = scheduled;

  // Use priority 0 for background tasks to keep Core1 loop (WiFi/Server) responsive
  if (xTaskCreate(flowExecTask, "flowTask", 12288, p, 0, NULL) != pdPASS) {
    logEvent("! Task fail");
    cJSON_Delete(p->flow);
    delete p;
    return false;
  }
  return true;
}

// True when loopId is one of the loops the current branch runs inside of
inline bool insideLoop(cJSON* context, String active, const String& loopId) {
  for (int i = 0; i < 16 && active.length() > 0; i++) {
    if (active == loopId) return true;
    active = cStr(cGet(context, active.c_str()), "_outer");
  }
  return false;
}

// Shared by loop and loop_array. A jump back from the loop's own body continues
// it, anything else starts it from zero. Returns false when the loop is already
// over (break, or a second branch of the body coming back late).
inline bool enterLoop(cJSON* context, cJSON* ctx, const String& nodeId, const String& activeLoopId) {
  if (insideLoop(context, activeLoopId, nodeId)) return !cBool(ctx, "_over");
  cSetInt(ctx, "index", 0);
  cJSON_DeleteItemFromObject(ctx, "_arr");
  cSet(ctx, "_outer", activeLoopId.c_str());
  cSetBool(ctx, "_over", false);
  return true;
}

const int MAX_STEPS = 10000;   // stops flows that never end
const size_t MAX_QUEUE = 200;  // and cycles that fan out on every pass

void startFlowFromNodes(std::vector<ExecTask> queue, cJSON* currentFlowDoc, String flowName, cJSON* currentContext) {
  int safetyCounter = 0;
  if (!currentFlowDoc || !currentContext) {
    logEvent("! No flow/ctx");
    return;
  }
  cJSON* nodes = cGet(currentFlowDoc, "nodes");
  cJSON* conns = cGet(currentFlowDoc, "connections");
  
  logEvent("* Run: " + flowName + " (" + String(queue.size()) + " )");

  while (queue.size() > 0) {
    if (safetyCounter >= MAX_STEPS || queue.size() > MAX_QUEUE) {
      logEvent("! " + flowName + " aborted: limit of " + String(MAX_STEPS) + " steps or " + String((int)MAX_QUEUE) + " queued nodes");
      break;
    }
    if (stopExecution) {
      logEvent("! Stopped");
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
      logEvent("! " + nodeId + " missing");
      continue;
    }

    String type = cStr(node, "type");
    cJSON* config = cGet(node, "config");
    
    broadcastEvent("{\"event\":\"executing\",\"nodeId\":\"" + nodeId + "\"}");
    logEvent("> " + nodeId + " [" + type + "]");

    String branchToTake = "out";

    if (type == "start") {
      cJSON* ctx = nodeContext(currentContext, nodeId);
      cJSON_DeleteItemFromObject(ctx, "last_run");
      cJSON_AddNumberToObject(ctx, "last_run", (double)time(NULL));
    }
    else if (type == "http") {
      HTTPClient http;
      String url = resolveVariables(String(cStr(config, "url")), currentContext, VAR_URL);
      logEvent(String(cStr(config, "method", "GET")) + ": " + url);
      if (!http.begin(url)) { logEvent("! bad url"); continue; }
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
      String bodyStr = cStr(config, "body");
      bodyStr.trim();
      bool jsonBody = bodyStr.startsWith("{") || bodyStr.startsWith("[");
      bodyStr = resolveVariables(cStr(config, "body"), currentContext, jsonBody ? VAR_JSON : VAR_PLAIN);
      if (method == "POST") code = http.POST(bodyStr);
      else if (method == "PUT") code = http.PUT(bodyStr);
      else if (method == "PATCH") code = http.PATCH(bodyStr);
      else if (method == "DELETE") code = http.sendRequest("DELETE", bodyStr);
      else code = http.GET();
      
      logEvent("~ HTTP:" + String(code));

      cJSON* ctx = nodeContext(currentContext, nodeId);
      cSetInt(ctx, "status", code);
      if (code > 0) {
        String payload = http.getString();
        if(payload.length() > 5000) payload = payload.substring(0, 5000);
        cSet(ctx, "data", payload.c_str());
        cJSON* parsed = cParse(payload.c_str());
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
      logEvent("~ Wait:" + String(ms) + "ms...");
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
      
      logEvent("? Condition: '" + v1 + "' " + op + " '" + v2 + "' -> " + (res ? "TRUE" : "FALSE"));
      
      cJSON* ctx = nodeContext(currentContext, nodeId);
      cSetBool(ctx, "result", res);
      branchToTake = res ? "true" : "false";
    }
    else if (type == "telegram") {
      HTTPClient http;
      String token = resolveVariables(String(cStr(config, "token")), currentContext);
      String method = cStr(config, "method", "sendMessage");
      String url = "https://api.telegram.org/bot" + token + "/" + method;
      logEvent("@ TG: " + method + "...");
      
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
      logEvent("@ TG:" + String(code));
      
      cJSON* ctx = nodeContext(currentContext, nodeId);
      cSetInt(ctx, "status", code);
      if (code > 0) {
        cSet(ctx, "data", http.getString().c_str());
      }
      http.end();
    }
    else if (type == "transform") {
      String script = cStr(config, "script");
      logEvent("f Script");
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
            bool quoted = expr.length() >= 2 && expr.startsWith("\"") && expr.endsWith("\"");
            if (quoted) expr = expr.substring(1, expr.length() - 1);
            bool isMath = !quoted && hasOperator(expr);
            expr = resolveVariables(expr, currentContext);
            double result = isMath ? evaluateArithmetic(expr, &isMath) : 0;
            
            cJSON* ctx = nodeContext(currentContext, nodeId);
            
            cJSON_DeleteItemFromObject(ctx, key.c_str());
            if (isMath) cJSON_AddNumberToObject(ctx, key.c_str(), result);
            else cJSON_AddStringToObject(ctx, key.c_str(), expr.c_str());
          }
        }
        lastIdx = nextLine + 1;
      }
    }
    else if (type == "loop") {
      int count = cInt(config, "count", 1);
      cJSON* ctx = nodeContext(currentContext, nodeId);
      if (!enterLoop(currentContext, ctx, nodeId, activeLoopId)) continue;
      int current = cInt(ctx, "index", 0);
      if (current < count) {
        cSetInt(ctx, "index", current + 1);
        branchToTake = "body";
        activeLoopId = nodeId;
        logEvent("L L" + nodeId + ": " + String(current + 1) + "/" + String(count));
      } else {
        cSetBool(ctx, "_over", true);
        activeLoopId = cStr(ctx, "_outer");
        branchToTake = "done";
      }
    }
    else if (type == "read_table") {
      String table = sanitizeTableName(String(cStr(config, "table", "")));
      if (table.length() > 0) {
        String path = "/tables/" + table + ".json";
        logEvent("{R:" + path);
        
        cJSON* content = readJsonFile(path);
        cJSON* ctx = nodeContext(currentContext, nodeId);
        
        cJSON_DeleteItemFromObject(ctx, "data"); 
        if (content && cJSON_IsArray(content)) {
          cJSON_AddItemToObject(ctx, "data", content);
          cJSON_DeleteItemFromObject(ctx, "count");
          cJSON_AddNumberToObject(ctx, "count", cJSON_GetArraySize(content));
          logEvent("{ " + String(cJSON_GetArraySize(content)));
        } else {
          cJSON_AddItemToObject(ctx, "data", cJSON_CreateArray());
          cSetInt(ctx, "count", 0);
          if(content) cJSON_Delete(content);
          logEvent("! bad tbl");
        }
      }
      branchToTake = "out";
    }
    else if (type == "write_table") {
      String table = sanitizeTableName(String(cStr(config, "table", "")));
      String mode = cStr(config, "write_mode", "append");
      String dataStr = resolveVariables(cStr(config, "data", "{}"), currentContext, VAR_JSON);
      logEvent("} W:" + table + " [" + mode + "]");

      cJSON* item = cParse(dataStr.c_str());
      if (table.length() == 0 || !item) {
        logEvent(item ? "! no table name" : "! bad json");
        cJSON_Delete(item);
      }
      else if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
        String path = "/tables/" + table + ".json";
        cJSON* content = NULL;
        bool readable = true;
        if (mode == "append" && LittleFS.exists(path)) {
          File f = LittleFS.open(path, "r");
          size_t size = f.size();
          content = cParseFile(f);
          f.close();
          // Never replace rows we could not read (broken file or not enough heap)
          readable = size == 0 || cJSON_IsArray(content);
        }
        if (!cJSON_IsArray(content)) {
          cJSON_Delete(content);
          content = cJSON_CreateArray();
        }
        cJSON_AddItemToArray(content, item);
        if (!readable) logEvent("! " + table + ": table is unreadable or too big, row skipped");
        else if (!writeJsonFile(path, content)) logEvent("! " + table + ": write failed (flash full or low heap), row skipped");
        cJSON_Delete(content);
        xSemaphoreGiveRecursive(fsMutex);
      }
      branchToTake = "out";
    }
    else if (type == "loop_array") {
      cJSON* ctx = nodeContext(currentContext, nodeId);
      
      if (!enterLoop(currentContext, ctx, nodeId, activeLoopId)) continue;
      int current = cInt(ctx, "index", 0);
      cJSON* arr = cGet(ctx, "_arr");
      
      if (!arr || !cJSON_IsArray(arr)) {
        String var = cStr(config, "array", "");
        if (var.length() > 0) {
          String resolved = resolveVariables(var, currentContext);
          arr = cParse(resolved.c_str());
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
          logEvent("A A" + nodeId + ": " + String(current + 1) + "/" + String(size));
        } else {
          cJSON_DeleteItemFromObject(ctx, "_arr");
          cSetBool(ctx, "_over", true);
          activeLoopId = cStr(ctx, "_outer");
          branchToTake = "done";
        }
      } else {
        logEvent("! LArray: No valid array found to iterate.");
        cSetBool(ctx, "_over", true);
        activeLoopId = cStr(ctx, "_outer");
        branchToTake = "done";
      }
    }
    else if (type == "break_loop") {
      String targetId = cStr(config, "loop_id", "");
      if (targetId.length() == 0) targetId = activeLoopId;
      logEvent("X X:" + targetId);
      cJSON* targetCtx = cGet(currentContext, targetId.c_str());
      if (targetCtx && insideLoop(currentContext, activeLoopId, targetId) && !cBool(targetCtx, "_over")) {
        cSetBool(targetCtx, "_over", true);
        String outer = cStr(targetCtx, "_outer");
        cJSON* cn;
        cJSON_ArrayForEach(cn, conns) {
          if (strcmp(cStr(cn, "from"), targetId.c_str()) == 0 && strcmp(cStr(cn, "fromPort"), "done") == 0) {
            queue.push_back({String(cStr(cn, "to")), outer, nodeId});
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
    if (nextCount > 0) logEvent("> Node " + nodeId + " ->" + String(nextCount) + " ");
    else if (branchToTake != "__none__" && type != "break_loop") logEvent(". Node " + nodeId + " .");
    
    yield();
  }

  broadcastEvent("{\"event\":\"finished\"}");
  logEvent("= " + flowName + " done");
}

bool runFlow(cJSON* flow, String name) {
  cJSON* start = findStartNode(flow);
  if (!start) { logEvent("! " + name + ": no Start node"); return false; }
  stopExecution = false;
  return startFlowInTask({{String(cStr(start, "id")), "", ""}}, flow, name);
}

// Remembers the last start of long periods across reboots
void saveLastRun(const String& name) {
  cJSON* old = readJsonFile(STATE_FILE);
  cJSON* doc = cJSON_CreateObject();
  cJSON* item;
  cJSON_ArrayForEach(item, old) {  // drops flows that no longer exist
    if (cJSON_IsNumber(item) && flowCache.count(item->string)) cJSON_AddNumberToObject(doc, item->string, item->valuedouble);
  }
  cJSON_DeleteItemFromObjectCaseSensitive(doc, name.c_str());
  cJSON_AddNumberToObject(doc, name.c_str(), (double)time(NULL));
  if (!writeJsonFile(STATE_FILE, doc)) logEvent("! Cannot save schedule state");
  cJSON_Delete(old);
  cJSON_Delete(doc);
}

inline time_t loadLastRun(const String& name) {
  cJSON* doc = readJsonFile(STATE_FILE);
  cJSON* v = cJSON_GetObjectItemCaseSensitive(doc, name.c_str());
  time_t t = cJSON_IsNumber(v) ? (time_t)v->valuedouble : 0;
  cJSON_Delete(doc);
  return t;
}

// Called once a second from loop(). fsMutex is held throughout, so a run that
// ends at once still clears "running" after it was set here.
void checkAndRunSchedules() {
  if (!fsMutex || !xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
  time_t now = time(NULL);
  struct tm local;
  localtime_r(&now, &local);
  long up = uptimeSec();

  for (auto const& [name, doc] : flowCache) {
    cJSON* start = findStartNode(doc);
    cJSON* config = cGet(start, "config");
    if (strcmp(cStr(config, "mode"), "schedule") != 0) continue;

    bool isCron = strcmp(cStr(config, "schedType"), "cron") == 0;
    int interval = cInt(config, "interval", 60);
    if (interval < 1) interval = 1;
    bool isNew = !flowState.count(name);
    FlowState& st = flowState[name];
    bool due = false;

    if (isCron) {
      long minute = (long)(now / 60);
      if (clockValid() && minute != st.cronMinute && cronMatch(cStr(config, "cron"), &local)) {
        st.cronMinute = minute;
        due = true;
      }
    } else {
      if (isNew) {
        st.base = up;
        if (cBool(config, "immediate")) due = true;
        else if (interval >= PERSIST_MIN_INTERVAL) st.savedEpoch = loadLastRun(name);
      }
      if (st.savedEpoch && clockValid()) {
        if (now > st.savedEpoch) st.base = up - (long)(now - st.savedEpoch);
        st.savedEpoch = 0;
      }
      if (up - st.base >= interval) due = true;
    }
    if (!due) continue;
    if (st.running) {  // a period run starts right after the current one ends
      if (isCron) logEvent("! " + name + " skipped: previous run is still active");
      continue;
    }

    stopExecution = false;
    st.base = up;
    st.savedEpoch = 0;
    st.running = startFlowInTask({{String(cStr(start, "id")), "", ""}}, doc, name, true);
    if (!isCron && interval >= PERSIST_MIN_INTERVAL && clockValid()) saveLastRun(name);
  }
  xSemaphoreGiveRecursive(fsMutex);
}

struct WebhookQueueItem {
  String flowName;
  String nodeId;
  String body;
};

std::vector<WebhookQueueItem> webhookQueue;
SemaphoreHandle_t webhookQueueMutex = NULL;

void processWebhookItem(const WebhookQueueItem& item) {
  cJSON* flow = NULL;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    auto it = flowCache.find(item.flowName);
    if (ESP.getFreeHeap() < 30000) logEvent("! Low mem: " + item.flowName);
    else if (it != flowCache.end()) flow = cJSON_Duplicate(it->second, true);
    xSemaphoreGiveRecursive(fsMutex);
  }
  if (!flow) return;

  cJSON* context = cJSON_CreateObject();
  cJSON* ctx = nodeContext(context, item.nodeId);
  cJSON_AddStringToObject(ctx, "body", item.body.c_str());
  cJSON* parsed = cParse(item.body.c_str());
  if (parsed) cJSON_AddItemToObject(ctx, "json", parsed);

  stopExecution = false;
  startFlowFromNodes({{item.nodeId, "", ""}}, flow, item.flowName, context);
  cJSON_Delete(flow);
  cJSON_Delete(context);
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
      processWebhookItem(item);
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
    xTaskCreate(webhookWorkerTask, "webhookWorker", 12288, NULL, 0, NULL);
  }
}

// Queues a webhook for the background worker
bool executeWebhook(const String& flowName, const String& nodeId, const String& body) {
  bool queued = false;
  if (webhookQueueMutex && xSemaphoreTake(webhookQueueMutex, portMAX_DELAY)) {
    if (webhookQueue.size() < 20 && ESP.getFreeHeap() > 40000) {
      webhookQueue.push_back({flowName, nodeId, body});
      queued = true;
    }
    xSemaphoreGive(webhookQueueMutex);
  }
  logEvent(queued ? "<< Webhook: " + flowName : String("! Webhook queue full"));
  return queued;
}

inline String trimSlashes(String p) {
  p.trim();
  while (p.startsWith("/")) p = p.substring(1);
  while (p.endsWith("/")) p = p.substring(0, p.length() - 1);
  return p;
}

// Single entry point for webhooks, used by the web server and by the tunnel.
// uri is "/webhook/<path or node id>". Returns an HTTP status code.
int triggerWebhook(String uri, const String& body) {
  int query = uri.indexOf('?');
  if (query != -1) uri = uri.substring(0, query);
  if (!uri.startsWith("/webhook/")) return 404;
  String path = trimSlashes(uri.substring(9));

  int code = 404;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    for (const auto& ep : webhookEndpoints) {
      if (path == ep.nodeId || path == trimSlashes(ep.path)) {
        code = executeWebhook(ep.flowName, ep.nodeId, body) ? 200 : 503;
        break;
      }
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
  return code;
}

// Reloads all enabled flows from flash
void rebuildWebhookCache() {
  if (!fsMutex || !xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
  for (auto const& [name, doc] : flowCache) cJSON_Delete(doc);
  flowCache.clear();
  webhookEndpoints.clear();

  if (LittleFS.exists("/flows")) {
    File root = LittleFS.open("/flows");
    File file = root.openNextFile();
    while (file) {
      String name = String(file.name());
      if (name.endsWith(".json")) {
        String flowName = name.substring(0, name.length() - 5);
        cJSON* doc = readJsonFile("/flows/" + name);
        cJSON* start = findStartNode(doc);
        cJSON* config = cGet(start, "config");
        if (cBool(config, "enabled")) {
          flowCache[flowName] = doc;
          String mode = cStr(config, "mode");
          if (mode == "webhook") webhookEndpoints.push_back({flowName, cStr(start, "id"), cStr(config, "path")});
          struct tm any = {};
          if (mode == "schedule" && strcmp(cStr(config, "schedType"), "cron") == 0 && cronCheck(cStr(config, "cron"), &any) < 0) {
            logEvent("! " + flowName + ": bad cron expression, it will never run");
          }
        }
        else cJSON_Delete(doc);
      }
      file = root.openNextFile();
    }
    root.close();
  }

  // Forget disabled and deleted flows, so enabling one again starts it afresh
  for (auto it = flowState.begin(); it != flowState.end();) {
    if (flowCache.count(it->first)) ++it;
    else it = flowState.erase(it);
  }
  xSemaphoreGiveRecursive(fsMutex);
}

#endif
