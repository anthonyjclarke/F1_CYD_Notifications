#include <cassert>
#include "admin_web_access.h"
#include <iostream>

static void testAccessStore() {
    fakeNvs["wifi"]["ssid"] = "Synthetic Network";
    fakeNvs["other"]["history"] = "preserve-me";

    // First boot: login off, default password, defaults persisted.
    AdminAccess first;
    first.begin();
    assert(!first.enabled());
    assert(std::string(first.password()) == ADMIN_DEFAULT_PASSWORD);
    assert(fakeNvs[ADMIN_NVS_NAMESPACE]["auth"] == "0");

    // Upgrade from 0.10.0: generated password but no "auth" key -> open + default.
    fakeNvs[ADMIN_NVS_NAMESPACE].clear();
    fakeNvs[ADMIN_NVS_NAMESPACE]["password"] = "0123456789abcdef0123456789abcdef";
    AdminAccess upgraded;
    upgraded.begin();
    assert(!upgraded.enabled());
    assert(std::string(upgraded.password()) == ADMIN_DEFAULT_PASSWORD);

    // Password rules: 8-63 printable ASCII.
    assert(AdminAccess::validPassword("Password"));
    assert(!AdminAccess::validPassword("short12"));
    assert(!AdminAccess::validPassword(std::string(64, 'a').c_str()));
    assert(AdminAccess::validPassword(std::string(63, 'a').c_str()));
    assert(!AdminAccess::validPassword("tab\there!"));

    // Enable with the current password, then change it; both survive a reboot.
    assert(upgraded.update(true, nullptr));
    assert(upgraded.enabled() && std::string(upgraded.password()) == ADMIN_DEFAULT_PASSWORD);
    assert(upgraded.update(true, "New pass 99"));
    AdminAccess rebooted;
    rebooted.begin();
    assert(rebooted.enabled() && std::string(rebooted.password()) == "New pass 99");
    assert(!rebooted.update(false, "short"));                 // invalid: nothing changes
    assert(rebooted.enabled() && std::string(rebooted.password()) == "New pass 99");

    // Storage failure leaves memory unchanged.
    fakeNvsWrite = false;
    assert(!rebooted.update(false, nullptr));
    assert(rebooted.enabled());
    fakeNvsWrite = true;

    // BOOT reset: next boot is open with the default; other namespaces untouched.
    fakeNvsRemove = false;
    assert(!AdminAccess::resetForNextBoot());
    fakeNvsRemove = true;
    assert(AdminAccess::resetForNextBoot());
    AdminAccess recovered;
    recovered.begin();
    assert(!recovered.enabled() && std::string(recovered.password()) == ADMIN_DEFAULT_PASSWORD);
    assert(fakeNvs["wifi"]["ssid"] == "Synthetic Network");
    assert(fakeNvs["other"]["history"] == "preserve-me");

    // NVS unavailable: open with the default, in memory only.
    fakeNvsOpen = false;
    AdminAccess noStorage;
    noStorage.begin();
    assert(!noStorage.enabled() && std::string(noStorage.password()) == ADMIN_DEFAULT_PASSWORD);
    assert(!noStorage.update(true, nullptr) && !noStorage.enabled());
    fakeNvsOpen = true;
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
    assert(button.update(false, 10230) == AdminButtonEvent::None); // Short press does nothing.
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

static const char* const kManaged[] = {
    "/api/config", "/api/status", "/api/admin", "/api/access", "/api/debug",
    "/api/telegram/test", "/api/telegram/resend", "/api/telegram/status",
    "/api/screenshot", "/api/screenshot/status", "/api/screenshot/download",
    "/update", "/ota/start", "/ota/upload", "/unknown", "/api/schedule/extra"};

static void testRequests() {
    AdminGuardHandler guard;
    assert(guard.isRequestHandlerTrivial()); // Denied bodies/uploads are discarded.
    fakeNvs[ADMIN_NVS_NAMESPACE].clear();
    adminAccess.begin();

    for (const char* url : {"/", "/favicon.ico", "/logo.raw", "/api/info", "/api/schedule", "/api/races"}) {
        AsyncWebServerRequest request(url);
        assert(!guard.canHandle(&request));
        assert(request.authChecks == 0);
    }

    // Login off (default): management needs no credentials.
    for (const char* url : kManaged) {
        AsyncWebServerRequest request(url);
        request.headers["X-F1-Request"] = "1";
        assert(!guard.canHandle(&request));
        assert(request.authChecks == 0);
    }

    // Login on: digest challenge, wrong password refused, right one allowed; public stays public.
    assert(adminAccess.update(true, "Garage door 7"));
    for (const char* url : kManaged) {
        AsyncWebServerRequest request(url);
        request.headers["X-F1-Request"] = "1";
        assert(guard.canHandle(&request));
        guard.handleRequest(&request);
        assert(request.status == 401);
        assert(request.realm == "F1 Display");
        request.suppliedPassword = ADMIN_DEFAULT_PASSWORD;
        assert(guard.canHandle(&request));
        request.suppliedPassword = "Garage door 7";
        assert(!guard.canHandle(&request));
    }
    AsyncWebServerRequest publicInfo("/api/info");
    assert(!guard.canHandle(&publicInfo));

    // Origin/CSRF and size checks apply with login on or off.
    for (bool loginOn : {true, false}) {
        assert(adminAccess.update(loginOn, nullptr));
        AsyncWebServerRequest post("/api/config");
        post.verb = HTTP_POST;
        post.suppliedPassword = adminAccess.password();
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
        post.headers["Sec-Fetch-Site"] = "same-origin";
        assert(!guard.canHandle(&post));
        post.length = ADMIN_MAX_POST_BYTES + 1;
        assert(adminRequestDecision(&post) == AdminRequestDecision::TooLarge);

        // Native OTA: exact same-origin Referer, including its state-changing GET.
        AsyncWebServerRequest ota("/ota/start");
        ota.suppliedPassword = adminAccess.password();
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
    }
}

int main() {
    testAccessStore();
    testButton();
    testRequests();
    std::cout << "PASS: web login defaults/upgrade, password rules, persistence/failures, BOOT reset, "
                 "button debounce/hold/release, login off/on decisions, public paths, origin/CSRF checks "
                 "and body limits\n";
}
