#pragma once

#include <WiFiManager.h>
#include <ESPmDNS.h>
#include "config.h"
#include "types.h"
#include "debug.h"
#include "config_manager.h"
#include "network/improv_setup.h"
#include "admin_access.h"
#include "display_renderer.h"

// Custom WiFiManager parameters
static WiFiManagerParameter* wmTzParam    = nullptr;

// Pointer to config for save callback
static AppConfig* _wmConfigPtr = nullptr;

void wmSaveParamsCallback() {
    if (!_wmConfigPtr) return;
    if (wmTzParam)   strlcpy(_wmConfigPtr->timezone, wmTzParam->getValue(),  sizeof(_wmConfigPtr->timezone));
    _wmConfigPtr->telegramEnabled =
        strlen(_wmConfigPtr->botToken) > 0 && strlen(_wmConfigPtr->chatId) > 0;
    saveConfig(*_wmConfigPtr);
    DBG_INFO("[WiFi] Params saved from captive portal");
}

// Setup WiFi using WiFiManager captive portal
bool setupWiFi(AppConfig& cfg) {
    _wmConfigPtr = &cfg;

    if (!WiFi.mode(WIFI_STA)) {
        DBG_ERROR("[WiFi] Could not initialize WiFi");
        ESP.restart();
        return false;
    }
    adminAccess.begin();
    DBG_INFO("[Admin] Web login %s", adminAccess.enabled() ? "on" : "off");

    WiFiManager wm;
    wm.setDebugOutput(false);  // Its debug paths can print the setup AP password.
    wm.setConfigPortalTimeout(WIFI_TIMEOUT_SEC);
    wm.setAPCallback([](WiFiManager*) {
        drawStatusMessage("Join WiFi: " WIFI_AP_NAME);
    });
    // Never copy saved Telegram secrets into a provisioning page. Parameters
    // are edited through the web UI after Wi-Fi is established.

    // Add custom parameters
    wmTzParam   = new WiFiManagerParameter("tz",   "Timezone (IANA)", cfg.timezone, 48);

    wm.addParameter(wmTzParam);

    wm.setSaveParamsCallback(wmSaveParamsCallback);
    wm.setHostname(MDNS_HOSTNAME);  // Router lists the device as "f1" (e.g. f1.localdomain)

    DBG_INFO("[WiFi] Starting WiFiManager (AP: %s, timeout: %ds)", WIFI_AP_NAME, WIFI_TIMEOUT_SEC);
#if IMPROV_SETUP_ENABLED
    // Non-blocking portal so Improv (web installer "Configure WiFi") is served
    // alongside the captive portal on a device with no WiFi.
    wm.setConfigPortalBlocking(false);
#endif
    // Open hotspot unless web login is on - then it shares the login password.
    bool connected = wm.autoConnect(WIFI_AP_NAME,
                                    adminAccess.enabled() ? adminAccess.password() : nullptr);
#if IMPROV_SETUP_ENABLED
    while (!connected && wm.getConfigPortalActive()) {
        if (wm.process()) { connected = true; break; }
        improvTick();  // restarts once Improv credentials connect
        delay(5);
    }
#endif

    // Clean up
    delete wmTzParam;   wmTzParam = nullptr;
    _wmConfigPtr = nullptr;

    if (connected) {
        DBG_INFO("[WiFi] Connected. IP: %s, RSSI: %d dBm",
                 WiFi.localIP().toString().c_str(), WiFi.RSSI());
        // mDNS re-announces by itself after a WiFi reconnect (IDF mdns handles netif events)
        if (MDNS.begin(MDNS_HOSTNAME)) {
            MDNS.addService("http", "tcp", 80);
            DBG_INFO("[WiFi] mDNS: http://%s.local", MDNS_HOSTNAME);
        } else {
            DBG_WARN("[WiFi] mDNS start failed - use the IP address");
        }
    } else {
        DBG_ERROR("[WiFi] Failed to connect - restarting");
        ESP.restart();
    }
    return connected;
}
