#pragma once
#include "Arduino.h"
#include <map>

enum { HTTP_GET = 1, HTTP_POST = 2, HTTP_HEAD = 4, HTTP_OPTIONS = 8 };
class AsyncWebServerRequest {
public:
    String path, hostName = "f1.local", suppliedPassword, suppliedUser = "admin";
    std::map<std::string, String> headers;
    int verb = HTTP_GET, status = 0;
    size_t length = 0;
    String realm;
    mutable int authChecks = 0;
    explicit AsyncWebServerRequest(const char* url) : path(url) {}
    int method() const { return verb; }
    const String& url() const { return path; }
    String host() const { return hostName; }
    size_t contentLength() const { return length; }
    String header(const char* name) const {
        auto found = headers.find(name);
        return found == headers.end() ? String() : found->second;
    }
    bool authenticate(const char* user, const char* password, const char*) const {
        ++authChecks;
        return suppliedUser == user && suppliedPassword == password;
    }
    void requestAuthentication(const char* value, bool digest) {
        assert(digest);
        status = 401;
        realm = value;
    }
    void send(int code, const char*, const char*) { status = code; }
};
class AsyncWebHandler {
public:
    virtual ~AsyncWebHandler() = default;
    virtual bool canHandle(AsyncWebServerRequest*) const { return false; }
    virtual bool isRequestHandlerTrivial() const { return false; }
    virtual void handleRequest(AsyncWebServerRequest*) {}
};
