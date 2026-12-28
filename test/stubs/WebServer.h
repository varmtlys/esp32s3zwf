#pragma once
#include "Arduino.h"
#include "LittleFS.h"
enum HTTPMethod { HTTP_GET, HTTP_POST, HTTP_DELETE };
enum { BASIC_AUTH };
enum HTTPUploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { HTTPUploadStatus status; String filename; size_t currentSize; uint8_t buf[16]; };
struct Middleware { typedef std::function<bool()> Callback; };

// Same order as the real server: the upload callback runs first, then the
// middleware, then the handler or onNotFound
class WebServer {
public:
  typedef std::function<void()> Handler;
  std::map<std::pair<std::string, int>, std::pair<Handler, Handler>> routes;
  Handler notFound;
  std::function<bool(WebServer&, Middleware::Callback)> middleware;
  std::map<std::string, String> args, headers;
  String path, user, pass, body;
  int code = 0;
  HTTPUpload up;

  void on(const char* u, HTTPMethod m, Handler h, Handler upload = nullptr) { routes[{u, m}] = {h, upload}; }
  void onNotFound(Handler h) { notFound = h; }
  void addMiddleware(std::function<bool(WebServer&, Middleware::Callback)> m) { middleware = m; }
  void collectHeaders(const char**, size_t) {}
  String uri() { return path; }
  String arg(const char* k) { return args[k]; }
  String header(const char* k) { return headers[k]; }
  String hostHeader() { return "192.168.1.5"; }
  bool authenticate(const char* u, const char* p) { return user == u && pass == p; }
  void requestAuthentication(int, const char*) { code = 401; }
  void sendHeader(const char*, const String&, bool = false) {}
  void send(int c, const char*, const String& b) { code = c; body = b; }
  void send_P(int c, const char*, const char* b) { code = c; body = b; }
  void streamFile(File& f, const char*) { code = 200; body = g_fs[f.path]; }
  HTTPUpload& upload() { return up; }

  // test side
  int request(HTTPMethod m, const char* u, const char* data = "", const char* name = "") {
    path = u;
    args = {{"plain", data}, {"name", name}, {"enabled", "true"}};
    code = 0;
    body = "";
    auto r = routes.find({u, m});
    if (r != routes.end() && r->second.second) {
      for (int s = UPLOAD_FILE_START; s <= UPLOAD_FILE_END; s++) { up.status = (HTTPUploadStatus)s; up.currentSize = 16; r->second.second(); }
    }
    middleware(*this, [&] { if (r != routes.end()) r->second.first(); else notFound(); return true; });
    return code;
  }
};
