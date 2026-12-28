#ifndef VLGR_CLIENT_H
#define VLGR_CLIENT_H

#include "config.h"
#include "engine.h"
#include <WebSocketsClient.h>
#include <string>

// Wire format (vlgr/internal/protocol): one WebSocket message is one frame,
// all numbers are big-endian:
// [type u8][tunnel id u64][request id u64][payload length u32][payload]
enum {
  VLGR_AUTH         = 0x01,
  VLGR_AUTH_OK      = 0x02,
  VLGR_AUTH_ERR     = 0x03,
  VLGR_REGISTER     = 0x04,
  VLGR_REGISTER_OK  = 0x05,
  VLGR_REGISTER_ERR = 0x06,
  VLGR_HTTP_REQ     = 0x07,
  VLGR_HTTP_RES     = 0x08,
  VLGR_CLOSE        = 0x09,
  VLGR_ERROR        = 0x0A
};
#define VLGR_ENDPOINT "/_tunnel"
#define VLGR_STREAMED_BODY 0xFFFFFFFF  // body follows in separate frames

WebSocketsClient vlgrWS;
bool vlgrStarted = false;
bool vlgrDrop = false;  // disconnect after loop(): not safe from inside its callback

void putBE(std::string& out, uint64_t v, int bytes) {
  for (int i = bytes - 1; i >= 0; i--) out += (char)(v >> (8 * i));
}

void vlgrSend(uint8_t type, uint64_t tunnelId, uint64_t reqId, const std::string& payload) {
  std::string frame(1, (char)type);
  putBE(frame, tunnelId, 8);
  putBE(frame, reqId, 8);
  putBE(frame, payload.size(), 4);
  frame += payload;
  vlgrWS.sendBIN((const uint8_t*)frame.data(), frame.size());
}

// Reads untrusted data; ok turns false once it runs past the end
struct VlgrReader {
  const uint8_t* p;
  size_t left;
  bool ok = true;

  VlgrReader(const uint8_t* data, size_t len) : p(data), left(len) {}
  bool skip(size_t n) {
    if (!ok || n > left) { ok = false; return false; }
    p += n; left -= n;
    return true;
  }
  uint64_t num(int bytes) {
    uint64_t v = 0;
    if (!skip(bytes)) return 0;
    for (int i = bytes; i > 0; i--) v = (v << 8) | p[-i];
    return v;
  }
  String str(size_t n) {
    String s;
    if (!skip(n)) return s;
    s.reserve(n);
    for (size_t i = n; i > 0; i--) s += (char)*(p - i);
    return s;
  }
};

// Only webhooks are reachable through the tunnel. The request goes straight to
// triggerWebhook(), never to the local web server and its admin API.
void vlgrHandleRequest(VlgrReader r, uint64_t tunnelId, uint64_t reqId) {
  r.skip(r.num(2));  // method
  String path = r.str(r.num(2));
  for (uint32_t keys = r.num(4); keys > 0 && r.ok; keys--) {
    r.skip(r.num(2));
    for (uint32_t values = r.num(4); values > 0 && r.ok; values--) r.skip(r.num(2));
  }
  uint32_t bodyLen = r.num(4);

  int code = 400;
  if (bodyLen == VLGR_STREAMED_BODY) code = 413;
  else {
    String body = r.str(bodyLen);
    if (r.ok) code = triggerWebhook(path, body);
  }
  std::string text = code == 200 ? "OK" : code == 404 ? "No match found" : code == 503 ? "Busy" : code == 413 ? "Body too large" : "Bad request";
  std::string res;
  putBE(res, code, 2);
  putBE(res, 0, 4);  // no headers
  putBE(res, text.size(), 4);
  vlgrSend(VLGR_HTTP_RES, tunnelId, reqId, res + text);
}

void vlgrSetUrl(const String& url) {
  if (!xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY)) return;
  bool changed = tunnelUrl != url;
  tunnelUrl = url;
  xSemaphoreGiveRecursive(fsMutex);
  if (!changed) return;
  logEvent(url.length() ? "VLGR tunnel: " + url : String("! VLGR: disconnected"));
  cJSON* o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "event", "tunnel");
  cJSON_AddStringToObject(o, "url", url.c_str());
  broadcastEvent(cSerialize(o));
  cJSON_Delete(o);
}

void vlgrEvent(WStype_t type, uint8_t* data, size_t length) {
  if (type == WStype_CONNECTED) {
    xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY);
    std::string token = tunnelToken.c_str();
    xSemaphoreGiveRecursive(fsMutex);
    std::string auth;
    putBE(auth, token.size(), 2);
    vlgrSend(VLGR_AUTH, 0, 0, auth + token);
    return;
  }
  if (type == WStype_DISCONNECTED) { vlgrSetUrl(""); return; }
  if (type != WStype_BIN) return;

  VlgrReader r(data, length);
  uint8_t msg = r.num(1);
  uint64_t tunnelId = r.num(8);
  uint64_t reqId = r.num(8);
  uint32_t len = r.num(4);
  if (!r.ok || len > r.left) return;
  r.left = len;

  switch (msg) {
    case VLGR_AUTH_OK: {
      xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY);
      std::string sub = tunnelSubdomain.c_str();
      xSemaphoreGiveRecursive(fsMutex);
      std::string reg;
      putBE(reg, 80, 2);
      if (!sub.empty()) { putBE(reg, sub.size(), 1); reg += sub; }
      vlgrSend(VLGR_REGISTER, 0, 0, reg);
      break;
    }
    case VLGR_REGISTER_OK: {
      String url = r.str(r.num(1));
      if (r.ok) { vlgrWS.setReconnectInterval(5000); vlgrSetUrl(url); }
      break;
    }
    case VLGR_HTTP_REQ:
      vlgrHandleRequest(r, tunnelId, reqId);
      break;
    case VLGR_AUTH_ERR:
    case VLGR_REGISTER_ERR:
      // Wrong token or taken subdomain: retrying every 5 s would not help
      logEvent("! VLGR: " + r.str(len));
      vlgrWS.setReconnectInterval(30000);
      vlgrDrop = true;
      break;
    case VLGR_CLOSE:
    case VLGR_ERROR:
      vlgrDrop = true;
      break;
  }
}

void vlgrStep() {
  if (tunnelReload) {
    tunnelReload = false;
    if (vlgrStarted) vlgrWS.disconnect();
    vlgrStarted = false;
  }
  if (!tunnelEnabled || WiFi.status() != WL_CONNECTED) return;
  if (!vlgrStarted) {
    xSemaphoreTakeRecursive(fsMutex, portMAX_DELAY);
    String host = tunnelHost;
    bool plain = tunnelProtocol == "ws";
    uint16_t port = tunnelPort;
    xSemaphoreGiveRecursive(fsMutex);
    vlgrWS.onEvent(vlgrEvent);
    vlgrWS.setReconnectInterval(5000);
    vlgrWS.enableHeartbeat(30000, 10000, 2);
    if (plain) vlgrWS.begin(host, port, VLGR_ENDPOINT, "");
    else vlgrWS.beginSSL(host, port, VLGR_ENDPOINT, "", "");
    vlgrStarted = true;
  }
  vlgrWS.loop();
  if (vlgrDrop) {
    vlgrDrop = false;
    vlgrWS.disconnect();
  }
}

void vlgrTask(void* parameter) {
  while (true) {
    vlgrStep();
    delay(20);
  }
}

#endif
