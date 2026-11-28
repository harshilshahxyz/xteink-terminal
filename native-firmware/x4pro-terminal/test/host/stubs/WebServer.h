#pragma once
#include "Arduino.h"
#include <map>
enum HTTPMethod { HTTP_GET, HTTP_POST };
class WebServer {
 public:
  explicit WebServer(int) {}
  std::map<std::string, String> args;  // test harness fills this
  int lastCode = 0; String lastBody;
  void on(const char*, HTTPMethod, std::function<void()>) {}
  void onNotFound(std::function<void()>) {}
  void begin() {} void stop() {} void handleClient() {}
  bool hasArg(const char* k) { return args.count(k) > 0; }
  String arg(const char* k) { auto it = args.find(k); return it == args.end() ? String() : it->second; }
  void send(int code, const char*, const String& body) { lastCode = code; lastBody = body; }
  void send(int code, const char* t, const char* body) { send(code, t, String(body)); }
};
