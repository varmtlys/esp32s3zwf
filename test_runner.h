#ifndef TEST_RUNNER_H
#define TEST_RUNNER_H

#include "config.h"
#include "engine.h"
#include <Arduino.h>
#include <base64.h>

static int tr_passed = 0;
static int tr_failed = 0;

static void tr_report(const char* name, bool pass, const char* msg) {
  if (pass) tr_passed++; else tr_failed++;
  Serial.print("{\"test\":\"");
  Serial.print(name);
  Serial.print("\",\"status\":\"");
  Serial.print(pass ? "pass" : "fail");
  Serial.print("\",\"msg\":\"");
  Serial.print(msg);
  Serial.println("\"}");
}

static void tr_suite_begin(const char* name) {
  tr_passed = 0; tr_failed = 0;
  Serial.print("{\"suite\":\"");
  Serial.print(name);
  Serial.println("\",\"state\":\"begin\"}");
}

static void tr_suite_end(const char* name) {
  Serial.print("{\"suite\":\"");
  Serial.print(name);
  Serial.print("\",\"total\":");
  Serial.print(tr_passed + tr_failed);
  Serial.print(",\"passed\":");
  Serial.print(tr_passed);
  Serial.print(",\"failed\":");
  Serial.print(tr_failed);
  Serial.println("}");
}

#define TR_CHECK(name, cond, msg) tr_report(name, cond, msg)

static void tr_unit_tests() {
  tr_suite_begin("unit");

  TR_CHECK("sanitize_trim", sanitizeTableName("  test  ") == "test", "trim whitespace");
  TR_CHECK("sanitize_slash", sanitizeTableName("a/b/c") == "abc", "strip /");
  TR_CHECK("sanitize_dotdot", sanitizeTableName("../etc/passwd") == "etcpasswd", "strip .. and /");

  TR_CHECK("arith_add", evaluateArithmetic("2+3") == 5.0f, "2+3=5");
  TR_CHECK("arith_prec", evaluateArithmetic("2+3*4") == 14.0f, "mul before add");
  TR_CHECK("arith_div", evaluateArithmetic("8/2") == 4.0f, "8/2=4");
  TR_CHECK("arith_divzero", evaluateArithmetic("5/0") == 0.0f, "div by zero -> 0");

  struct tm t = {};
  t.tm_min = 0; t.tm_hour = 12; t.tm_mday = 15; t.tm_mon = 5; t.tm_wday = 2;
  t.tm_year = 2025 - 1900;
  TR_CHECK("cron_wildcard", cronMatch("* * * * *", &t), "matches any time");
  TR_CHECK("cron_exact", cronMatch("0 12 15 6 2", &t), "exact field match");
  TR_CHECK("cron_mismatch", !cronMatch("1 12 15 6 2", &t), "mismatch minute");
  t.tm_wday = 0;
  TR_CHECK("cron_sunday7", cronMatch("0 12 * * 7", &t), "7 maps to Sunday(0)");
  TR_CHECK("cron_step", cronMatch("*/5 12 * * *", &t) && !cronMatch("7/5 12 * * *", &t), "steps");

  tr_suite_end("unit");
}

static void tr_fs_tests() {
  tr_suite_begin("fs");

  const char* tf = "/_test_runner_.json";

  bool wr = false;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    File f = LittleFS.open(tf, "w");
    if (f) { wr = (f.print("{\"v\":1}") > 0); f.close(); }
    xSemaphoreGiveRecursive(fsMutex);
  }
  TR_CHECK("fs_write", wr, "write temp file");

  bool rd = false;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    if (LittleFS.exists(tf)) {
      File f = LittleFS.open(tf, "r");
      String s = f.readString();
      f.close();
      rd = (s.indexOf("\"v\":1") != -1);
    }
    xSemaphoreGiveRecursive(fsMutex);
  }
  TR_CHECK("fs_read", rd, "read back temp file");

  bool del = false;
  if (fsMutex && xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) {
    LittleFS.remove(tf);
    del = !LittleFS.exists(tf);
    xSemaphoreGiveRecursive(fsMutex);
  }
  TR_CHECK("fs_delete", del, "delete temp file");

  tr_suite_end("fs");
}

static void tr_sys_tests() {
  tr_suite_begin("sys");

  size_t heap = ESP.getFreeHeap();
  TR_CHECK("heap_30k", heap >= 30000, ("free heap: " + String(heap)).c_str());

  size_t psram = ESP.getFreePsram();
  TR_CHECK("psram_avail", psram > 0, ("PSRAM: " + String(psram) + " bytes").c_str());

  bool wifiOk = (WiFi.status() == WL_CONNECTED) || apMode;
  String wifiMsg = apMode ? "AP mode" : "STA connected RSSI=" + String(WiFi.RSSI());
  TR_CHECK("wifi_up", wifiOk, wifiMsg.c_str());

  time_t now; time(&now);
  bool timeOk = (now > 1719705600);
  struct tm* tmNow = localtime(&now);
  char tbuf[32];
  strftime(tbuf, 32, "%Y-%m-%d %H:%M", tmNow);
  TR_CHECK("ntp_synced", timeOk, ("time: " + String(tbuf)).c_str());

  TR_CHECK("fs_mounted", LittleFS.exists("/"), "LittleFS / mounted");
  TR_CHECK("flows_dir", LittleFS.exists("/flows"), "/flows exists");
  TR_CHECK("tables_dir", LittleFS.exists("/tables"), "/tables exists");

  tr_suite_end("sys");
}

struct HttpTestParams {
  const char* method;
  const char* path;
  int expectedStatus;
};
static volatile bool tr_http_done = false;
static volatile int tr_http_status = 0;
static String tr_http_body;
static HttpTestParams tr_http_params;

static void tr_http_task(void* param) {
  HttpTestParams* p = (HttpTestParams*)param;
  WiFiClient c;
  if (c.connect("127.0.0.1", 80)) {
    String req = String(p->method) + " " + p->path + " HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                 "Authorization: Basic " + base64::encode("admin:" + adminPass) + "\r\nConnection: close\r\n\r\n";
    c.print(req);
    c.flush();
    unsigned long start = millis();
    while (!c.available() && millis() - start < 5000) delay(10);
    String resp;
    while (c.available()) { resp += (char)c.read(); delay(1); }
    c.stop();
    int end1 = resp.indexOf("\r\n");
    if (end1 > 0) {
      int sp1 = resp.indexOf(' ');
      if (sp1 > 0) {
        int sp2 = resp.indexOf(' ', sp1 + 1);
        if (sp2 < 0) sp2 = end1;
        tr_http_status = resp.substring(sp1 + 1, sp2).toInt();
      }
    }
    int bodyPos = resp.indexOf("\r\n\r\n");
    if (bodyPos > 0) tr_http_body = resp.substring(bodyPos + 4);
  }
  tr_http_done = true;
  vTaskDelete(NULL);
}

static void tr_http_one(const char* name, const char* method, const char* path, int expectedStatus) {
  tr_http_done = false;
  tr_http_status = 0;
  tr_http_body = "";
  tr_http_params = {method, path, expectedStatus};
  xTaskCreate(tr_http_task, "httpt", 4096, (void*)&tr_http_params, 1, NULL);
  unsigned long t0 = millis();
  while (!tr_http_done && millis() - t0 < 10000) {
    server.handleClient();
    delay(5);
  }
  bool pass = tr_http_done && tr_http_status == expectedStatus;
  String msg = String(method) + " " + path + " => " + tr_http_status + " (expected " + expectedStatus + ")";
  TR_CHECK(name, pass, msg.c_str());
}

static void tr_http_tests() {
  tr_suite_begin("http");

  tr_http_one("http_root", "GET", "/", 200);
  tr_http_one("http_status", "GET", "/api/status", 200);
  tr_http_one("http_tunnel_cfg", "GET", "/api/tunnel/config", 200);
  tr_http_one("http_404", "GET", "/nonexistent_path_xyz", apMode ? 302 : 404);
  tr_http_one("http_webhook_404", "GET", "/webhook/nonexistent_path_xyz", 404);

  tr_suite_end("http");
}

static void tr_tunnel_tests() {
  tr_suite_begin("tunnel");

  TR_CHECK("tunnel_host_set", tunnelHost.length() > 0 && tunnelHost != "", ("host: " + tunnelHost).c_str());
  TR_CHECK("tunnel_port_valid", tunnelPort > 0 && tunnelPort < 65536, ("port: " + String(tunnelPort)).c_str());
  bool protoOk = (tunnelProtocol == "ws" || tunnelProtocol == "wss");
  TR_CHECK("tunnel_proto_valid", protoOk, ("proto: " + tunnelProtocol).c_str());

  Serial.print("{\"test\":\"tunnel_ready\",\"status\":\"info\",\"msg\":\"");
  Serial.print("enabled=" + String(tunnelEnabled ? "yes" : "no") + " target=" + tunnelProtocol + "://" + tunnelHost + ":" + String(tunnelPort));
  Serial.println("\"}");

  tr_suite_end("tunnel");
}

static void tr_all_tests() {
  Serial.println("{\"event\":\"test_all_begin\",\"heap\":" + String(ESP.getFreeHeap()) + "}");
  tr_unit_tests();
  tr_fs_tests();
  tr_sys_tests();
  tr_http_tests();
  tr_tunnel_tests();
  Serial.println("{\"event\":\"test_all_end\",\"heap\":" + String(ESP.getFreeHeap()) + "}");
}

void initTestRunner() {
  Serial.println("{\"event\":\"test_runner\",\"msg\":\"ready\"}");
  Serial.println("{\"event\":\"test_runner\",\"msg\":\"commands: test, test unit, test fs, test sys, test http, test tunnel\"}");
}

void checkTestCommands() {
  if (Serial.available() <= 0) return;  // -1 when the port is not open
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if      (cmd == "test" || cmd == "test all")   tr_all_tests();
  else if (cmd == "test unit")                   tr_unit_tests();
  else if (cmd == "test fs")                     tr_fs_tests();
  else if (cmd == "test sys")                    tr_sys_tests();
  else if (cmd == "test http")                   tr_http_tests();
  else if (cmd == "test tunnel")                 tr_tunnel_tests();
  else if (cmd == "reset-pass") {  // needs physical access: the way back in after a forgotten password
    adminPass = "";
    Serial.println(saveSettings() ? "Password removed" : "Write failed");
  }
  else if (cmd == "test help" || cmd == "help") {
    Serial.println("test | test unit | test fs | test sys | test http | test tunnel | reset-pass");
  }
}

#endif
