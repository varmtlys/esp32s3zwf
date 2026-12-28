#include "config.h"
#include "web_ui.h"
#include "engine.h"
#include "vlgr_client.h"

void applyTimeZone();
void applyTunnelConfig(cJSON* doc);

#include "web_server.h"
#include "test_runner.h"

// Initialize globals
WebServer server(80);
WebSocketsServer webSocket(81);

char wifi_ssid[33] = "";
char wifi_pass[65] = "";
bool apMode = false;
volatile bool stopExecution = false;
String adminPass;
String timeZone;

// Tunnel globals
String tunnelHost = "domain.com";
uint16_t tunnelPort = 443;
String tunnelProtocol = "wss";
String tunnelToken;
String tunnelSubdomain;
String tunnelUrl;
bool tunnelEnabled = false;
volatile bool tunnelReload = false;
std::vector<WebhookEndpoint> webhookEndpoints;
SemaphoreHandle_t wsMutex = NULL;
SemaphoreHandle_t fsMutex = NULL;
std::map<String, cJSON*> flowCache;

void applyTimeZone() {
  configTzTime(timeZone.length() ? timeZone.c_str() : "UTC0", "pool.ntp.org", "time.google.com");
}

void applyTunnelConfig(cJSON* doc) {
  if (!xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
  tunnelEnabled = cBool(doc, "enabled");
  tunnelHost = cStr(doc, "host", "domain.com");
  tunnelPort = cInt(doc, "port", 443);
  tunnelProtocol = strcmp(cStr(doc, "protocol"), "ws") == 0 ? "ws" : "wss";
  tunnelToken = cStr(doc, "token");
  tunnelSubdomain = cStr(doc, "subdomain");
  xSemaphoreGiveRecursive(fsMutex);
}

void loadConfig() {
  cJSON* doc = readJsonFile("/wifi.json");
  strlcpy(wifi_ssid, cStr(doc, "ssid"), sizeof wifi_ssid);
  strlcpy(wifi_pass, cStr(doc, "pass"), sizeof wifi_pass);
  cJSON_Delete(doc);

  doc = readJsonFile("/settings.json");
  adminPass = cStr(doc, "pass");
  timeZone = cStr(doc, "tz");
  cJSON_Delete(doc);

  doc = readJsonFile("/tunnel.json");
  if (doc) applyTunnelConfig(doc);
  cJSON_Delete(doc);
}

const char* getResetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "Power On";
    case ESP_RST_EXT: return "External Pin";
    case ESP_RST_SW: return "Software";
    case ESP_RST_PANIC: return "Panic";
    case ESP_RST_INT_WDT: return "Int. WDT";
    case ESP_RST_TASK_WDT: return "Task WDT";
    case ESP_RST_WDT: return "Other WDT";
    case ESP_RST_DEEPSLEEP: return "Deep Sleep";
    case ESP_RST_BROWNOUT: return "Brownout";
    case ESP_RST_SDIO: return "SDIO";
    default: return "Unknown";
  }
}

void connectWiFi() {
  if (wifi_ssid[0]) {
    WiFi.begin(wifi_ssid, wifi_pass);
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  }
  if (WiFi.status() == WL_CONNECTED) return;
  // Constant background scanning would make the setup network unusable
  WiFi.setAutoReconnect(false);
  WiFi.softAP("ESP32-WorkFlow-Config", "12345678");
  apMode = true;
}

// Called once a second: keeps trying the saved network, for example after a
// power cut when the router boots slower than this device
void keepWiFi() {
  static unsigned long lastTry = millis();
  if (WiFi.status() == WL_CONNECTED) {
    lastTry = millis();
    if (!apMode) return;
    apMode = false;
    WiFi.softAPdisconnect(true);
    WiFi.setAutoReconnect(true);
    logEvent("Wi-Fi connected: " + WiFi.localIP().toString());
  }
  else if (wifi_ssid[0] && millis() - lastTry > 30000 && !(apMode && WiFi.softAPgetStationNum() > 0)) {
    lastTry = millis();
    WiFi.disconnect();
    WiFi.begin(wifi_ssid, wifi_pass);
  }
}

void sendStats() {
  cJSON* s = cJSON_CreateObject();
  cJSON_AddStringToObject(s, "event", "stats");
  cJSON_AddNumberToObject(s, "heap", ESP.getFreeHeap());
  cJSON_AddNumberToObject(s, "psram", ESP.getFreePsram());
  cJSON_AddNumberToObject(s, "fs_used", LittleFS.usedBytes());
  cJSON_AddNumberToObject(s, "fs_total", LittleFS.totalBytes());
  cJSON_AddNumberToObject(s, "uptime", uptimeSec());
  cJSON_AddStringToObject(s, "ip", (apMode ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str());
  cJSON_AddStringToObject(s, "ssid", wifi_ssid);
  cJSON_AddNumberToObject(s, "rssi", WiFi.RSSI());
  cJSON_AddNumberToObject(s, "cpu", ESP.getCpuFreqMHz());
  cJSON_AddNumberToObject(s, "flash", ESP.getFlashChipSize() / (1024 * 1024));
  cJSON_AddStringToObject(s, "sdk", ESP.getSdkVersion());
  cJSON_AddStringToObject(s, "reset", getResetReason());
  cJSON_AddNumberToObject(s, "temp", round(temperatureRead() * 10) / 10);
  broadcastEvent(cSerialize(s));
  cJSON_Delete(s);
}

void setup() {
  Serial.begin(115200);
  wsMutex = xSemaphoreCreateRecursiveMutex();
  fsMutex = xSemaphoreCreateRecursiveMutex();
  while (!LittleFS.begin(true)) {
    Serial.println("! LittleFS: no usable storage, flash the full image again");
    delay(5000);
  }
  if (!LittleFS.exists("/flows")) LittleFS.mkdir("/flows");
  if (!LittleFS.exists("/tables")) LittleFS.mkdir("/tables");

  loadConfig();
  connectWiFi();
  applyTimeZone();

  setupRoutes();
  initWebhookWorker();
  rebuildWebhookCache();
  server.begin();

  webSocket.begin();
  webSocket.enableHeartbeat(15000, 3000, 2);
  webSocket.onEvent([](uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
    if (type == WStype_CONNECTED && String((const char*)payload) != "/?t=" + wsToken) webSocket.disconnect(num);
  });

  xTaskCreate(vlgrTask, "vlgrTask", 8192, NULL, 1, NULL);

  initTestRunner();
}

void loop() {
  static unsigned long lastTick = 0, lastStats = 0;

  server.handleClient();
  if (xSemaphoreTakeRecursive(wsMutex, portMAX_DELAY)) {
    webSocket.loop();
    xSemaphoreGiveRecursive(wsMutex);
  }

  if (millis() - lastStats > 5000) {
    lastStats = millis();
    sendStats();
  }
  if (millis() - lastTick > 1000) {
    lastTick = millis();
    keepWiFi();
    checkAndRunSchedules();
  }

  checkTestCommands();
}
