#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <atomic>
#include <cstring>
#include "config.h"

static_assert(ADMIN_PASSWORD_LENGTH == 32, "Administrator display/storage expects a 32-character password");

// Credentials are initialized before the server starts and remain immutable
// until reboot. Async handlers never observe an in-place password replacement.
class AdminCredentials {
public:
    bool begin() {
        Preferences prefs;
        bool opened = prefs.begin(ADMIN_NVS_NAMESPACE, false);
        String saved = opened ? prefs.getString("password", "") : String();
        if (validPassword(saved.c_str())) {
            strlcpy(password_, saved.c_str(), sizeof(password_));
            durable_ = true;
            created_ = false;
        } else {
            // Caller enables Wi-Fi RF first so ESP32's RNG has physical entropy.
            uint8_t random[ADMIN_PASSWORD_LENGTH / 2];
            esp_fill_random(random, sizeof(random));
            const char hex[] = "0123456789abcdef";
            for (size_t i = 0; i < sizeof(random); ++i) {
                password_[2 * i] = hex[random[i] >> 4];
                password_[2 * i + 1] = hex[random[i] & 15];
            }
            password_[ADMIN_PASSWORD_LENGTH] = '\0';
            created_ = true;
            durable_ = opened && prefs.putString("password", password_) == ADMIN_PASSWORD_LENGTH &&
                       prefs.getString("password", "") == password_;
        }
        if (opened) prefs.end();
        return durable_;
    }

    const char* password() const { return password_; }
    bool ready() const { return durable_; }
    bool created() const { return created_; }

    // Only this application's administrator key is removed. Wi-Fi, firmware
    // settings and notification history are untouched. Reboot after success.
    bool resetForNextBoot() const {
        Preferences prefs;
        if (!prefs.begin(ADMIN_NVS_NAMESPACE, false)) return false;
        bool ok = !prefs.isKey("password") || prefs.remove("password");
        prefs.end();
        return ok;
    }

private:
    char password_[ADMIN_PASSWORD_LENGTH + 1] = {};
    bool durable_ = false;
    bool created_ = false;

    static bool validPassword(const char* value) {
        if (strlen(value) != ADMIN_PASSWORD_LENGTH) return false;
        for (size_t i = 0; i < ADMIN_PASSWORD_LENGTH; ++i) {
            char c = value[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        }
        return true;
    }
};

enum class AdminButtonEvent { None, Reveal, ResetArmed, Reset };

class AdminButton {
public:
    AdminButtonEvent update(bool pressed, uint32_t nowMs) {
        // Ignore a button still held after flashing/boot until first release.
        if (!armed_) {
            if (!pressed) armed_ = true;
            return AdminButtonEvent::None;
        }
        if (pressed != raw_) {
            raw_ = pressed;
            changedAt_ = nowMs;
        }
        if (raw_ != stable_ && nowMs - changedAt_ >= ADMIN_BUTTON_DEBOUNCE_MS) {
            stable_ = raw_;
            if (stable_) {
                pressedAt_ = nowMs;
                resetSent_ = false;
            } else {
                // Reboot only after release so BOOT is high at restart.
                return resetSent_ ? AdminButtonEvent::Reset : AdminButtonEvent::Reveal;
            }
        }
        if (stable_ && !resetSent_ && nowMs - pressedAt_ >= ADMIN_RESET_HOLD_MS) {
            resetSent_ = true;
            return AdminButtonEvent::ResetArmed;
        }
        return AdminButtonEvent::None;
    }

private:
    bool armed_ = false, raw_ = false, stable_ = false, resetSent_ = false;
    uint32_t changedAt_ = 0, pressedAt_ = 0;
};

static AdminCredentials adminCredentials;
// Shared only for suppressing screenshots while the TFT contains a secret.
static std::atomic<bool> adminCredentialsVisible{false};
