#include <cassert>
#include "admin_web_access.h"
#include <iostream>

static void testCredentials() {
    fakeNvs["wifi"]["ssid"] = "Synthetic Network";
    fakeNvs["other"]["history"] = "preserve-me";
    AdminCredentials first;
    assert(first.begin() && first.ready() && first.created());
    std::string password = first.password();
    assert(password.size() == 32);
    for (char c : password) assert((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    AdminCredentials rebooted;
    assert(rebooted.begin() && !rebooted.created());
    assert(password == rebooted.password());
    fakeNvsRemove = false;
    assert(!first.resetForNextBoot());
    fakeNvsRemove = true;
    assert(first.resetForNextBoot());
    assert(password == first.password()); // Active request credentials never change in place.
    AdminCredentials recovered;
    assert(recovered.begin() && recovered.created());
    assert(password != recovered.password());
    assert(fakeNvs["wifi"]["ssid"] == "Synthetic Network");
    assert(fakeNvs["other"]["history"] == "preserve-me");
    assert(recovered.resetForNextBoot());

    fakeNvsOpen = false;
    AdminCredentials openFailure;
    assert(!openFailure.begin() && !openFailure.ready());
    fakeNvsOpen = true;
    fakeNvsWrite = false;
    AdminCredentials writeFailure;
    assert(!writeFailure.begin() && !writeFailure.ready());
    fakeNvsWrite = true;
    fakeNvsCorruptWrites = true;
    AdminCredentials verifyFailure;
    assert(!verifyFailure.begin() && !verifyFailure.ready());
    fakeNvsCorruptWrites = false;
    assert(verifyFailure.resetForNextBoot());
}

static void testButton() {
    AdminButton button;
    assert(button.update(true, 0) == AdminButtonEvent::None);
    assert(button.update(true, 10000) == AdminButtonEvent::None); // Held at boot ignored.
    assert(button.update(false, 10001) == AdminButtonEvent::None);
    assert(button.update(true, 10010) == AdminButtonEvent::None);
    assert(button.update(false, 10020) == AdminButtonEvent::None); // Noise shorter than debounce.
    assert(button.update(false, 10060) == AdminButtonEvent::None);
    assert(button.update(true, 10100) == AdminButtonEvent::None);
    assert(button.update(true, 10130) == AdminButtonEvent::None);
    assert(button.update(false, 10200) == AdminButtonEvent::None);
    assert(button.update(false, 10229) == AdminButtonEvent::None);
    assert(button.update(false, 10230) == AdminButtonEvent::Reveal);
    assert(button.update(false, 10231) == AdminButtonEvent::None);

    uint32_t start = UINT32_MAX - 100;
    assert(button.update(true, start) == AdminButtonEvent::None);
    assert(button.update(true, start + 30) == AdminButtonEvent::None);
    assert(button.update(true, start + 5029) == AdminButtonEvent::None);
    assert(button.update(true, start + 5030) == AdminButtonEvent::ResetArmed);
    assert(button.update(true, start + 9000) == AdminButtonEvent::None); // Never restart with BOOT held.
    assert(button.update(false, start + 10000) == AdminButtonEvent::None);
    assert(button.update(false, start + 10030) == AdminButtonEvent::Reset);
    assert(button.update(false, start + 10031) == AdminButtonEvent::None);
}

static void testRequests() {
    AdminGuardHandler guard;
    assert(guard.isRequestHandlerTrivial()); // Denied bodies/uploads are discarded.
    AsyncWebServerRequest unavailable("/api/config");
    assert(guard.canHandle(&unavailable));
    guard.handleRequest(&unavailable);
    assert(unavailable.status == 503);
    assert(adminCredentials.begin());

    for (const char* url : {"/", "/favicon.ico", "/logo.raw", "/api/info", "/api/schedule", "/api/races"}) {
        AsyncWebServerRequest request(url);
        assert(!guard.canHandle(&request));
        assert(request.authChecks == 0);
        request.verb = HTTP_HEAD;
        assert(guard.canHandle(&request));
        request.verb = HTTP_GET;
        request.length = 1;
        assert(guard.canHandle(&request)); // Public reads do not accept unauthenticated bodies.
    }
    for (const char* url : {"/api/config", "/api/status", "/api/admin", "/api/debug",
                            "/api/telegram/test", "/api/telegram/resend", "/api/telegram/status",
                            "/api/screenshot", "/api/screenshot/status", "/api/screenshot/download",
                            "/update", "/ota/start", "/ota/upload", "/unknown", "/api/schedule/extra"}) {
        AsyncWebServerRequest request(url);
        request.headers["X-F1-Request"] = "1";
        assert(guard.canHandle(&request));
        guard.handleRequest(&request);
        assert(request.status == 401);
        assert(request.realm == "F1 Display");
        request.suppliedPassword = "wrong";
        assert(guard.canHandle(&request));
        request.suppliedPassword = adminCredentials.password();
        assert(!guard.canHandle(&request));
    }
    AsyncWebServerRequest post("/api/config");
    post.verb = HTTP_POST;
    post.suppliedPassword = adminCredentials.password();
    assert(adminRequestDecision(&post) == AdminRequestDecision::Forbidden);
    post.headers["X-F1-Request"] = "1";
    assert(!guard.canHandle(&post));
    post.headers["Transfer-Encoding"] = "chunked";
    assert(adminRequestDecision(&post) == AdminRequestDecision::LengthRequired);
    post.headers.erase("Transfer-Encoding");
    for (const char* origin : {"http://evil.example", "null", "http://f1.local.evil", "http://f1.local:8080"}) {
        post.headers["Origin"] = origin;
        assert(adminRequestDecision(&post) == AdminRequestDecision::Forbidden);
    }
    post.headers["Origin"] = "http://f1.local";
    assert(!guard.canHandle(&post));
    post.headers["Sec-Fetch-Site"] = "cross-site";
    assert(guard.canHandle(&post));
    post.headers["Sec-Fetch-Site"] = "same-site";
    assert(guard.canHandle(&post));
    post.headers["Sec-Fetch-Site"] = "same-origin";
    assert(!guard.canHandle(&post));
    post.length = ADMIN_MAX_POST_BYTES + 1;
    assert(adminRequestDecision(&post) == AdminRequestDecision::TooLarge);

    // Local HTTP pages may omit Fetch Metadata. Native OTA still works through
    // exact same-origin Referer validation, including its state-changing GET.
    AsyncWebServerRequest ota("/ota/start");
    ota.suppliedPassword = adminCredentials.password();
    assert(adminRequestDecision(&ota) == AdminRequestDecision::Forbidden);
    ota.headers["Referer"] = "http://f1.local.evil/update";
    assert(guard.canHandle(&ota));
    ota.headers["Referer"] = "http://f1.local/update";
    assert(!guard.canHandle(&ota));
    ota.path = "/ota/upload";
    ota.verb = HTTP_POST;
    ota.length = ADMIN_MAX_OTA_BYTES;
    assert(!guard.canHandle(&ota));
    ++ota.length;
    assert(adminRequestDecision(&ota) == AdminRequestDecision::TooLarge);
    ota.length = 0;
    ota.hostName = "192.0.2.1:8080";
    ota.headers["Referer"] = "http://192.0.2.1:8080/update";
    assert(!guard.canHandle(&ota));

    adminCredentialsVisible.store(true);
    AsyncWebServerRequest screenshot("/api/screenshot/download");
    screenshot.suppliedPassword = adminCredentials.password();
    assert(adminRequestDecision(&screenshot) == AdminRequestDecision::SecretVisible);
    AsyncWebServerRequest publicInfo("/api/info");
    assert(!guard.canHandle(&publicInfo));
    adminCredentialsVisible.store(false);
    assert(!guard.canHandle(&screenshot));
}

int main() {
    testCredentials();
    testButton();
    testRequests();
    std::cout << "PASS: admin credential persistence/failures, isolated recovery, BOOT debounce/hold/release, "
                 "early authentication, public paths, origin/CSRF checks, body limits and secret-screen guard\n";
}
