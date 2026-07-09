#include "config.h"
#include "web_ui.h"
#include "engine.h"
#include "vlgr_client.h"
#include "web_server.h"
#include "test_runner.h"

// Initialize globals
WebServer server(80);
WebSocketsServer webSocket(81);
cJSON* flowDoc = NULL;
cJSON* contextDoc = NULL;

char wifi_ssid[32] = "ESP32-WorkFlow";
char wifi_pass[32] = "12345678";
bool apMode = false;
volatile bool stopExecution = false;
String localIP = "0.0.0.0";

// Tunnel globals
String tunnelHost = "domain.com";
uint16_t tunnelPort = 443;
String tunnelProtocol = "https";
bool tunnelEnabled = false;
std::vector<WebhookEndpoint> webhookEndpoints;
SemaphoreHandle_t wsMutex = NULL;
SemaphoreHandle_t fsMutex = NULL;
std::map<String, cJSON*> flowCache;

void loadTunnelConfig() {
  if (LittleFS.exists("/tunnel.json")) {
    File f = LittleFS.open("/tunnel.json", "r");
    cJSON* doc = cParseFile(f);
    f.close();
    if (doc) {
      tunnelEnabled = cBool(doc, "enabled");
      tunnelHost = cStr(doc, "host", "domain.com");
      tunnelPort = cInt(doc, "port", 443);
      tunnelProtocol = cStr(doc, "protocol", "https");
      cJSON_Delete(doc);
    }
  }
}

String getResetReason() {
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

void setup() {
  wsMutex = xSemaphoreCreateRecursiveMutex();
  fsMutex = xSemaphoreCreateRecursiveMutex();
  initWebhookWorker();
  contextDoc = cJSON_CreateObject();
  if (!LittleFS.begin(true)) {
    return;
  }

  // Load WiFi Config
  if (LittleFS.exists("/wifi.json")) {
    File f = LittleFS.open("/wifi.json", "r");
    cJSON* doc = cParseFile(f);
    f.close();
    if (doc) {
      strncpy(wifi_ssid, cStr(doc, "ssid", "ESP32-WorkFlow"), 31);
      strncpy(wifi_pass, cStr(doc, "pass", "12345678"), 31);
      cJSON_Delete(doc);
    }
  }

  WiFi.begin(wifi_ssid, wifi_pass);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 20) { 
    delay(500); 
    retry++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    localIP = WiFi.localIP().toString();
  } else {
    WiFi.softAP("ESP32-WorkFlow-Config", "12345678");
    apMode = true;
  }

  if (!LittleFS.exists("/flows")) LittleFS.mkdir("/flows");
  if (!LittleFS.exists("/tables")) LittleFS.mkdir("/tables");
  
  loadTunnelConfig();

  configTime(0, 0, "pool.ntp.org", "time.google.com");
  broadcastEvent("{\"event\":\"log\",\"msg\":\"⏱ NTP: Syncing time...\"}");

  setupRoutes();
  rebuildWebhookCache();
  server.begin();

  webSocket.begin();
  webSocket.onEvent([](uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  });

  xTaskCreate(vlgrTask, "vlgrTask", 8192, NULL, 1, NULL);

  initTestRunner();
}

unsigned long lastTick = 0;

void loop() {
  server.handleClient();
  webSocket.loop();

  // Proxy logic moved to background task

  // Stats broadcast
  static unsigned long lastStats = 0;
  if (millis() - lastStats > 5000) {
    lastStats = millis();
    String stats = "{\"event\":\"stats\",\"heap\":" + String(ESP.getFreeHeap()) + 
                   ",\"psram\":" + String(ESP.getFreePsram()) + 
                   ",\"fs_used\":" + String(LittleFS.usedBytes()) + 
                   ",\"fs_total\":" + String(LittleFS.totalBytes()) + 
                   ",\"uptime\":" + String(millis()/1000) + 
                   ",\"ip\":\"" + (apMode ? WiFi.softAPIP().toString() : localIP) + 
                   "\",\"ssid\":\"" + String(wifi_ssid) + 
                   "\",\"rssi\":" + String(WiFi.RSSI()) + 
                   ",\"cpu\":" + String(ESP.getCpuFreqMHz()) + 
                   ",\"flash\":" + String(ESP.getFlashChipSize() / (1024 * 1024)) + 
                   ",\"sdk\":\"" + String(ESP.getSdkVersion()) + 
                   "\",\"reset\":\"" + getResetReason() + 
                   "\",\"temp\":" + String(temperatureRead(), 1) + "}";
    broadcastEvent(stats);
  }

  if (millis() - lastTick > 1000) {
    lastTick = millis();
    checkAndRunSchedules();
  }

  checkTestCommands();
}
