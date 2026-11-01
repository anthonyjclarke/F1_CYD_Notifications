#pragma once
#include "Arduino.h"
#include <string>

constexpr int WL_CONNECTED = 3;
constexpr int WIFI_AUTH_OPEN = 0;
class IPAddress {
public:
    uint8_t operator[](size_t index) const {
        const uint8_t address[] = {192, 0, 2, 1};
        return address[index];
    }
};
class FakeWiFi {
public:
    int status() const { return 0; }
    void disconnect() {}
    void begin(const char*, const char*) {}
    IPAddress localIP() const { return {}; }
    int scanNetworks() const { return 0; }
    std::string SSID(int) const { return "SyntheticNetwork"; }
    int RSSI(int) const { return -50; }
    int encryptionType(int) const { return WIFI_AUTH_OPEN; }
};
extern FakeWiFi WiFi;
