#pragma once

#include <LittleFS.h>
#include <ArduinoJson.h>
#include "config.h"
#include "types.h"
#include "debug.h"

// Initialize LittleFS
bool initStorage() {
    if (!LittleFS.begin(true)) {
        DBG_ERROR("[Storage] LittleFS mount failed");
        return false;
    }
    DBG_INFO("[Storage] LittleFS mounted");
    return true;
}

// Load config from LittleFS
bool loadConfig(AppConfig& cfg) {
    File f = LittleFS.open(CONFIG_FILE, "r");
    if (!f) {
        DBG_WARN("[Config] No config file found, using defaults");
        setDefaultConfig(cfg);
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();

    if (err) {
        DBG_ERROR("[Config] Parse error: %s", err.c_str());
        setDefaultConfig(cfg);
        return false;
    }

    strlcpy(cfg.timezone,  doc["tz"]    | "Europe/London",  sizeof(cfg.timezone));
    strlcpy(cfg.ntpServer, doc["ntp"]   | "pool.ntp.org",   sizeof(cfg.ntpServer));
    strlcpy(cfg.botToken,  doc["bot"]   | "",               sizeof(cfg.botToken));
    strlcpy(cfg.chatId,    doc["chat"]  | "",               sizeof(cfg.chatId));
    cfg.brightness         = doc["bright"]   | 128;
    cfg.lastNotifiedRound  = doc["notRound"] | 0;
    cfg.notificationBits   = doc["notBits"]  | 0;
    cfg.notifiedGpUtc      = (time_t)(doc["notGp"] | 0L);  // absent in configs from 0.6.2 and earlier
    cfg.resultsNotifiedGpUtc = (time_t)(doc["resGp"] | -1L); // -1: upgraded in checkNotifications()
    cfg.season             = doc["season"]   | DEFAULT_SEASON;
    cfg.seasonEndNotified  = doc["seasonEnd"] | 0;
    // Absent in configs from <= 0.9.x: the season they run is not news, a later one is
    cfg.calendarNotified   = doc["calYear"]  | cfg.season;
    cfg.telegramEnabled    = strlen(cfg.botToken) > 0 && strlen(cfg.chatId) > 0;

    DBG_INFO("[Config] Loaded: TZ=%s, Telegram=%s, Brightness=%d, Season=%u",
             cfg.timezone, cfg.telegramEnabled ? "on" : "off", cfg.brightness, cfg.season);
    return true;
}

// Save config to LittleFS
bool saveConfig(const AppConfig& cfg) {
    JsonDocument doc;
    doc["tz"]       = cfg.timezone;
    doc["ntp"]      = cfg.ntpServer;
    doc["bot"]      = cfg.botToken;
    doc["chat"]     = cfg.chatId;
    doc["bright"]   = cfg.brightness;
    doc["notRound"] = cfg.lastNotifiedRound;
    doc["notBits"]  = cfg.notificationBits;
    doc["notGp"]    = (long)cfg.notifiedGpUtc;
    doc["resGp"]    = (long)cfg.resultsNotifiedGpUtc;
    doc["season"]   = cfg.season;
    doc["seasonEnd"] = cfg.seasonEndNotified;
    doc["calYear"]  = cfg.calendarNotified;
    doc["tgOn"]     = cfg.telegramEnabled;

    File f = LittleFS.open(CONFIG_FILE, "w");
    if (!f) {
        DBG_ERROR("[Config] Failed to open %s for write", CONFIG_FILE);
        return false;
    }
    serializeJson(doc, f);
    f.close();
    DBG_VERBOSE("[Config] Saved to %s", CONFIG_FILE);
    return true;
}

// Cache raw schedule JSON to LittleFS
bool cacheSchedule(const String& json) {
    File f = LittleFS.open(RACE_CACHE_FILE, "w");
    if (!f) return false;
    f.print(json);
    f.close();
    DBG_VERBOSE("[Config] Schedule cached (%d bytes)", json.length());
    return true;
}

// Load cached schedule JSON
String loadCachedSchedule() {
    File f = LittleFS.open(RACE_CACHE_FILE, "r");
    if (!f) return "";
    String json = f.readString();
    f.close();
    DBG_INFO("[Config] Loaded cached schedule (%d bytes)", json.length());
    return json;
}

// Save last known good UTC epoch to LittleFS.
// Called after each successful NTP sync so future reboots have a plausible fallback.
bool saveLastKnownTime(time_t t) {
    JsonDocument doc;
    doc["t"] = (long)t;
    File f = LittleFS.open(TIME_CACHE_FILE, "w");
    if (!f) {
        DBG_WARN("[Config] Failed to open %s for write", TIME_CACHE_FILE);
        return false;
    }
    serializeJson(doc, f);
    f.close();
    DBG_VERBOSE("[Config] Last-known time saved: %ld", (long)t);
    return true;
}

// Load last known good UTC epoch from LittleFS.
// Returns 0 if no saved time exists or file is unreadable.
time_t loadLastKnownTime() {
    File f = LittleFS.open(TIME_CACHE_FILE, "r");
    if (!f) return 0;
    JsonDocument doc;
    if (deserializeJson(doc, f)) { f.close(); return 0; }
    f.close();
    time_t t = (time_t)(long)doc["t"];
    DBG_INFO("[Config] Loaded last-known time: %ld", (long)t);
    return t;
}

// Cache results JSON
bool cacheResults(const String& json) {
    File f = LittleFS.open(RESULTS_CACHE_FILE, "w");
    if (!f) return false;
    f.print(json);
    f.close();
    return true;
}

// Load cached results JSON
String loadCachedResults() {
    File f = LittleFS.open(RESULTS_CACHE_FILE, "r");
    if (!f) return "";
    String json = f.readString();
    f.close();
    return json;
}
