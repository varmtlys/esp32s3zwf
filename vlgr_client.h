#ifndef VLGR_CLIENT_H
#define VLGR_CLIENT_H

#include "config.h"
#include <WebSocketsClient.h>

#define VLGR_FRAME_HEADER 21

enum {
  VLGR_AUTH     = 0x01,
  VLGR_AUTH_OK  = 0x02,
  VLGR_AUTH_ERR = 0x03,
  VLGR_REGISTER   = 0x04,
  VLGR_REGISTER_OK   = 0x05,
  VLGR_REGISTER_ERR  = 0x06,
  VLGR_HTTP_REQ = 0x07,
  VLGR_HTTP_RES = 0x08,
  VLGR_CLOSE    = 0x09,
  VLGR_ERROR    = 0x0A
};

WebSocketsClient vlgrWS;
WiFiClient vlgrHttp;
uint64_t vlgrTunnelId = 0;
uint32_t vlgrLocalPort = 80;
uint8_t vlgrBuf[4096];

void vlgrWriteFrame(uint8_t type, uint64_t reqId, const uint8_t* payload, uint32_t len) {
  uint8_t hdr[VLGR_FRAME_HEADER] = {0};
  hdr[0] = type;
  memcpy(hdr + 1, &vlgrTunnelId, 8);
  memcpy(hdr + 9, &reqId, 8);
  uint32_t nlen = len;
  memcpy(hdr + 17, &nlen, 4);
  vlgrWS.sendBIN(hdr, VLGR_FRAME_HEADER);
  if (payload && len > 0) vlgrWS.sendBIN(payload, len);
}

uint16_t readU16(const uint8_t* d, int& pos) {
  uint16_t v = (d[pos] << 8) | d[pos + 1]; pos += 2; return v;
}

uint32_t readU32(const uint8_t* d, int& pos) {
  uint32_t v = ((uint32_t)d[pos] << 24) | ((uint32_t)d[pos+1] << 16) | ((uint32_t)d[pos+2] << 8) | d[pos+3];
  pos += 4; return v;
}

void vlgrHandleHttpReq(const uint8_t* payload, uint32_t len, uint64_t reqId) {
  if (!payload || len < 4) return;
  int pos = 0;
  uint16_t methodLen = readU16(payload, pos);
  String method; method.reserve(methodLen);
  for (int i = 0; i < methodLen; i++) method += (char)payload[pos++];
  uint16_t pathLen = readU16(payload, pos);
  String path; path.reserve(pathLen);
  for (int i = 0; i < pathLen; i++) path += (char)payload[pos++];

  if (!vlgrHttp.connected()) {
    vlgrHttp.stop();
    vlgrHttp.setNoDelay(true);
    vlgrHttp.connect("127.0.0.1", vlgrLocalPort);
  }

  if (!vlgrHttp.connected()) {
    uint8_t errBody[] = "{\"error\":\"local connect failed\"}";
    vlgrWriteFrame(VLGR_HTTP_RES, reqId, errBody, sizeof(errBody) - 1);
    return;
  }

  String req = method + " " + path + " HTTP/1.1\r\n";
  uint32_t hdrCount = readU32(payload, pos);
  for (uint32_t i = 0; i < hdrCount; i++) {
    uint16_t kLen = readU16(payload, pos);
    String key; key.reserve(kLen);
    for (int j = 0; j < kLen; j++) key += (char)payload[pos++];
    uint16_t vLen = readU16(payload, pos);
    String val; val.reserve(vLen);
    for (int j = 0; j < vLen; j++) val += (char)payload[pos++];
    req += key + ": " + val + "\r\n";
  }
  uint32_t bodyLen = readU32(payload, pos);
  if (bodyLen > 0) {
    char bl[16]; snprintf(bl, 16, "%u", bodyLen);
    req += String("Content-Length: ") + bl + "\r\n";
  }
  req += "\r\n";
  vlgrHttp.print(req);
  if (bodyLen > 0) vlgrHttp.write(payload + pos, bodyLen);
  vlgrHttp.flush();

  unsigned long start = millis();
  while (!vlgrHttp.available() && millis() - start < 30000) delay(10);
  uint8_t rbuf[2048];
  int totalRead = 0;
  while (vlgrHttp.available() && totalRead < 2047) {
    int r = vlgrHttp.read(rbuf + totalRead, 2047 - totalRead);
    if (r > 0) totalRead += r;
    delay(1);
  }

  uint16_t statusCode = 502;
  int bodyStart = -1;
  for (int i = 0; i < totalRead - 3; i++) {
    if (rbuf[i] == ' ' && statusCode == 502) {
      statusCode = atoi((const char*)(rbuf + i + 1));
    }
    if (rbuf[i] == '\r' && rbuf[i+1] == '\n' && rbuf[i+2] == '\r' && rbuf[i+3] == '\n') {
      bodyStart = i + 4; break;
    }
  }
  if (bodyStart < 0) bodyStart = 0;

  int respBufPos = 0;
  uint8_t respBuf[2048];
  respBuf[0] = (statusCode >> 8) & 0xFF;
  respBuf[1] = statusCode & 0xFF;
  respBufPos += 2;
  respBuf[respBufPos++] = 0;
  respBuf[respBufPos++] = 0;
  respBuf[respBufPos++] = 0;
  respBuf[respBufPos++] = 0;
  uint32_t respBodyLen = totalRead - bodyStart;
  if (respBodyLen > 1500) respBodyLen = 1500;
  respBuf[respBufPos++] = (respBodyLen >> 24) & 0xFF;
  respBuf[respBufPos++] = (respBodyLen >> 16) & 0xFF;
  respBuf[respBufPos++] = (respBodyLen >> 8) & 0xFF;
  respBuf[respBufPos++] = respBodyLen & 0xFF;
  memcpy(respBuf + respBufPos, rbuf + bodyStart, respBodyLen);
  respBufPos += respBodyLen;

  vlgrWriteFrame(VLGR_HTTP_RES, reqId, respBuf, respBufPos);
}

void vlgrEvent(WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_BIN && length >= VLGR_FRAME_HEADER) {
    uint8_t msgType = payload[0];
    uint64_t reqId;
    memcpy(&reqId, payload + 9, 8);
    uint32_t plen;
    memcpy(&plen, payload + 17, 4);
    uint8_t* data = payload + VLGR_FRAME_HEADER;

    if (msgType == VLGR_REGISTER_OK && plen >= 8) {
      memcpy(&vlgrTunnelId, data, 8);
      String url; url.reserve(plen - 8);
      for (uint32_t i = 8; i < plen; i++) url += (char)data[i];
      broadcastEvent("{\"event\":\"log\",\"msg\":\"VGR tunnel: " + url + "\"}");
    }
    else if (msgType == VLGR_HTTP_REQ) {
      vlgrHandleHttpReq(data, plen, reqId);
    }
    else if (msgType == VLGR_CLOSE || msgType == VLGR_ERROR) {
      vlgrWS.disconnect();
    }
  }
  else if (type == WStype_DISCONNECTED) {
    vlgrTunnelId = 0;
  }
}

void vlgrConnect() {
  if (!tunnelEnabled || WiFi.status() != WL_CONNECTED) return;
  vlgrWS.loop();
  if (vlgrWS.isConnected()) return;

  static unsigned long lastConnectAttempt = 0;
  if (millis() - lastConnectAttempt < 5000) return;
  lastConnectAttempt = millis();

  String proto = "wss://";
  if (tunnelProtocol == "ws" || tunnelProtocol == "http") proto = "ws://";
  String addr = proto + tunnelHost + ":" + String(tunnelPort) + "/";
  vlgrWS.setReconnectInterval(5000);
  vlgrWS.onEvent(vlgrEvent);
  vlgrWS.begin(addr, "");

  uint8_t authPayload[32] = {0};
  strncpy((char*)authPayload, "vlgr-token", 31);
  vlgrWriteFrame(VLGR_AUTH, 0, authPayload, strlen("vlgr-token"));

  uint16_t port = 80;
  uint8_t regPayload[66] = {0};
  memcpy(regPayload, &port, 2);
  vlgrWriteFrame(VLGR_REGISTER, 0, regPayload, 66);
}

void vlgrTask(void* parameter) {
  while (true) {
    vlgrConnect();
    delay(100);
  }
}

#endif
