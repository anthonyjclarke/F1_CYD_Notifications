#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <cstring>
#include "config.h"

// Optional web login, stored in NVS (ADMIN_NVS_NAMESPACE: "auth", "password").
// Off by default with password ADMIN_DEFAULT_PASSWORD; both are set in Settings.
// After setup() has read it (setup AP, server start), it is read and changed only
// by web handlers, which all run in the AsyncTCP task - no locking needed.
class AdminAccess {
public:
    void begin() {
        enabled_ = false;
        strlcpy(password_, ADMIN_DEFAULT_PASSWORD, sizeof(password_));
        Preferences prefs;
        if (!prefs.begin(ADMIN_NVS_NAMESPACE, false)) return;  // defaults: open, "Password"
        if (!prefs.isKey("auth")) {
            // First boot, BOOT reset, or 0.10.0's generated password: start open with the default
            prefs.putBool("auth", false);
            prefs.putString("password", ADMIN_DEFAULT_PASSWORD);
        }
        enabled_ = prefs.getBool("auth", false);
        String saved = prefs.getString("password", ADMIN_DEFAULT_PASSWORD);
        if (validPassword(saved.c_str())) strlcpy(password_, saved.c_str(), sizeof(password_));
        prefs.end();
    }

    bool enabled() const { return enabled_; }
    const char* password() const { return password_; }

    // newPassword nullptr/empty keeps the current one. Saved first; memory changes only
    // once NVS holds the new values. False = invalid password or storage failure.
    bool update(bool enable, const char* newPassword) {
        const char* pw = (newPassword && *newPassword) ? newPassword : password_;
        if (!validPassword(pw)) return false;
        Preferences prefs;
        if (!prefs.begin(ADMIN_NVS_NAMESPACE, false)) return false;
        bool ok = prefs.putString("password", pw) == strlen(pw) &&
                  prefs.putBool("auth", enable) == 1;
        prefs.end();
        if (!ok) return false;
        if (pw != password_) strlcpy(password_, pw, sizeof(password_));
        enabled_ = enable;
        return true;
    }

    // BOOT recovery: the next boot starts open with the default password.
    // Only this namespace is touched - Wi-Fi and settings are kept. Restart after success.
    static bool resetForNextBoot() {
        Preferences prefs;
        if (!prefs.begin(ADMIN_NVS_NAMESPACE, false)) return false;
        bool ok = !prefs.isKey("auth") || prefs.remove("auth");
        prefs.end();
        return ok;
    }

    // 8-63 printable ASCII characters: the setup hotspot reuses it (WPA2 limits).
    static bool validPassword(const char* value) {
        size_t n = strlen(value);
        if (n < ADMIN_PASSWORD_MIN || n > ADMIN_PASSWORD_MAX) return false;
        for (size_t i = 0; i < n; ++i) {
            if (value[i] < 0x20 || value[i] > 0x7e) return false;
        }
        return true;
    }

private:
    bool enabled_ = false;
    char password_[ADMIN_PASSWORD_MAX + 1] = {};
};

enum class AdminButtonEvent { None, ResetArmed, Reset };

// BOOT button: hold ADMIN_RESET_HOLD_MS (ResetArmed), then release (Reset).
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
            } else if (resetSent_) {
                // Reboot only after release so BOOT is high at restart.
                return AdminButtonEvent::Reset;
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

static AdminAccess adminAccess;
