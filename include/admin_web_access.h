#pragma once

#include <ESPAsyncWebServer.h>
#include "admin_access.h"

enum class AdminRequestDecision { Allow, Authenticate, Forbidden, TooLarge, LengthRequired };

static bool isPublicRequest(AsyncWebServerRequest* request) {
    if (request->method() != HTTP_GET || request->contentLength() != 0 ||
        request->header("Transfer-Encoding").length()) return false;
    const String& path = request->url();
    return path == "/" || path == "/favicon.ico" || path == "/logo.raw" || path == "/api/info" ||
           path == "/api/schedule" || path == "/api/races";
}

static AdminRequestDecision adminRequestDecision(AsyncWebServerRequest* request) {
    if (isPublicRequest(request)) return AdminRequestDecision::Allow;

    // Always (login on or off): block cross-site pages from driving settings or OTA,
    // including OTA's state-changing GET /ota/start. Non-browser clients send the marker.
    bool changesState = request->method() != HTTP_GET || request->url().startsWith("/ota/");
    String origin = request->header("Origin");
    String site = request->header("Sec-Fetch-Site");
    String referer = request->header("Referer");
    String ownOrigin = "http://" + request->host();
    if ((origin.length() && origin != ownOrigin) ||
        (site.length() && site != "same-origin" && site != "none") ||
        (referer.length() && !referer.startsWith(ownOrigin + "/")))
        return AdminRequestDecision::Forbidden;
    bool sameOriginBrowser = origin == ownOrigin || site == "same-origin" ||
                             referer.startsWith(ownOrigin + "/");
    if (changesState && !sameOriginBrowser && request->header("X-F1-Request") != "1")
        return AdminRequestDecision::Forbidden;

    // The length budget must be enforceable before any upload/body callback.
    if (request->header("Transfer-Encoding").length()) return AdminRequestDecision::LengthRequired;
    size_t limit = request->url().startsWith("/ota/") ? ADMIN_MAX_OTA_BYTES : ADMIN_MAX_POST_BYTES;
    if (request->contentLength() > limit) return AdminRequestDecision::TooLarge;

    if (adminAccess.enabled() &&
        !request->authenticate(ADMIN_USERNAME, adminAccess.password(), "F1 Display"))
        return AdminRequestDecision::Authenticate;
    return AdminRequestDecision::Allow;
}

// Register FIRST. canHandle() runs when headers are complete, before request
// bodies or file uploads are dispatched. Late middleware alone cannot guard OTA.
class AdminGuardHandler : public AsyncWebHandler {
public:
    bool canHandle(AsyncWebServerRequest* request) const override {
        return adminRequestDecision(request) != AdminRequestDecision::Allow;
    }
    bool isRequestHandlerTrivial() const override { return true; }
    void handleRequest(AsyncWebServerRequest* request) override {
        switch (adminRequestDecision(request)) {
            case AdminRequestDecision::Authenticate:
                request->requestAuthentication("F1 Display", true);
                break;
            case AdminRequestDecision::TooLarge:
                request->send(413, "text/plain", "Request too large");
                break;
            case AdminRequestDecision::LengthRequired:
                request->send(411, "text/plain", "Send a request with Content-Length");
                break;
            default:
                request->send(403, "text/plain", "Management requests must originate from this device page");
                break;
        }
    }
};
