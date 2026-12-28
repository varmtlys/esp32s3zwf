// Compiles the real firmware headers against test/stubs
#pragma once
#include "engine.h"

WebServer server;
WebSocketsServer webSocket;
volatile bool stopExecution = false;
SemaphoreHandle_t wsMutex = (void*)1, fsMutex = (void*)1;
char wifi_ssid[33], wifi_pass[65];
bool apMode = false;
String adminPass, timeZone;
String tunnelHost = "example.com", tunnelProtocol = "wss", tunnelToken, tunnelSubdomain, tunnelUrl;
uint16_t tunnelPort = 443;
bool tunnelEnabled = false;
volatile bool tunnelReload = false;
std::vector<WebhookEndpoint> webhookEndpoints;
std::map<String, cJSON*> flowCache;

void setUp(void) {}
void tearDown(void) {}
