// =============================================================
// F1 CYD Notifications
// ESP32-2432S028R (2.8" Cheap Yellow Display)
//
// Displays F1 race schedule, countdown timers, and post-race
// results. Sends Telegram notifications for race events.
// =============================================================

#include <Arduino.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include "config.h"
#include "debug.h"
#include "network/improv_setup.h"
#include "types.h"
#include "config_manager.h"
#include "time_utils.h"
#include "f1_data.h"
#include "display_renderer.h"
#include "display_states.h"
#include "wifi_setup.h"
#include "telegram_handler.h"
#include "screenshot_capture.h"
#include "web_server.h"
#include "f1_logo.h"

// --- Global State ---
AppConfig appConfig;

// --- Timing (millis-based, non-blocking) ---
unsigned long lastScheduleFetch   = 0;
unsigned long lastResultsPoll     = 0;
unsigned long lastNotificationChk = 0;
unsigned long lastBrightnessChk   = 0;
unsigned long lastWiFiCheck       = 0;
unsigned long lastTimeSave        = 0;
unsigned long lastSeasonFinalPoll = 0;
unsigned long lastNextSeasonCheck = 0;
bool seasonFinalPolled            = false;  // first off-season poll runs straight away
bool nextSeasonChecked            = false;
bool resultsPollActive            = false;
bool bootUsedFallbackTime         = false;  // NTP failed in setup(); re-parse once it syncs

static AdminButton adminButton;
static uint32_t adminScreenStarted = 0;
static bool startupIntroPending = false;

static void showAdminCredentials(bool resetPending = false) {
    adminCredentialsVisible.store(true);
    adminScreenStarted = millis();
    raceAnimation.stop();
    drawAdminAccessScreen(adminCredentials.password(), adminCredentials.ready(), resetPending);
}

static void serviceAdminButton() {
    AdminButtonEvent event = adminButton.update(digitalRead(ADMIN_BUTTON_PIN) == LOW, millis());
    if (event == AdminButtonEvent::Reset) {
        if (adminCredentials.resetForNextBoot()) {
            DBG_INFO("[Admin] Administrator credential reset requested locally; restarting");
            ESP.restart();
        } else {
            DBG_ERROR("[Admin] Administrator credential reset failed");
            showAdminCredentials();
            drawStatusMessage("Password reset failed", 88);
        }
    } else if (event == AdminButtonEvent::Reveal || event == AdminButtonEvent::ResetArmed) {
        showAdminCredentials(event == AdminButtonEvent::ResetArmed);
    }
    if (adminCredentialsVisible.load() && millis() - adminScreenStarted >= ADMIN_REVEAL_MS) {
        if (startupIntroPending || startupDisplayActive) {
            startStartupDisplay();
            startupIntroPending = false;
        } else {
            lastDisplayChange = millis();
            requestRedraw();
            updateDisplay(getCurrentRace());
        }
        // Above draw clears all credentials before captures are allowed again.
        adminCredentialsVisible.store(false);
    }
}

// --- RGB LED ---
void initLED() {
    pinMode(PIN_LED_R, OUTPUT);
    pinMode(PIN_LED_G, OUTPUT);
    pinMode(PIN_LED_B, OUTPUT);
    // CYD LED is active LOW
    digitalWrite(PIN_LED_R, HIGH);
    digitalWrite(PIN_LED_G, HIGH);
    digitalWrite(PIN_LED_B, HIGH);
}

void setLED(bool r, bool g, bool b) {
    digitalWrite(PIN_LED_R, !r);
    digitalWrite(PIN_LED_G, !g);
    digitalWrite(PIN_LED_B, !b);
}

// --- Fetch post-race data with per-step TFT status messages ---
bool fetchPostRaceDataWithStatus(uint8_t round) {
    resultsRound = 0;  // podium/standings are overwritten piecemeal - invalid until all succeed
    finalSeason = 0;
    drawStatusMessage("Fetching race result...");
    bool resultsOk = fetchRaceResults(scheduleSeason, round);

    drawStatusMessage("Fetching driver standings...");
    bool driversOk = fetchDriverStandings(scheduleSeason);

    drawStatusMessage("Fetching constructor standings...");
    bool constructorsOk = fetchConstructorStandings(scheduleSeason);

    bool ok = resultsOk && driversOk && constructorsOk;
    if (ok) {
        resultsRound = round;
        resultsSeason = scheduleSeason;
    }
    DBG_INFO("[Main] Post-race fetch: podium=%s drivers=%s constructors=%s",
             resultsOk ? "ok" : "fail",
             driversOk ? "ok" : "fail",
             constructorsOk ? "ok" : "fail");
    return ok;
}

// --- End-of-season data: final race podium + final standings for one season ---
// round 0 = the season's last race. When that is the loaded season's final round, the
// podium also counts as that race's result (results Telegram, web UI).
bool fetchSeasonFinalWithStatus(uint16_t year, uint8_t round) {
    resultsRound = 0;
    finalSeason = 0;
    drawStatusMessage("Fetching final race result...");
    bool raceOk = fetchRaceResults(year, round, &finalRace);

    drawStatusMessage("Fetching final standings...");
    bool driversOk = raceOk && fetchDriverStandings(year, finalRace.round);
    bool constructorsOk = driversOk && fetchConstructorStandings(year, finalRace.round);

    bool ok = raceOk && driversOk && constructorsOk;
    if (ok) {
        finalSeason = year;
        resultsRound = finalRace.round;
        resultsSeason = year;
    }
    DBG_INFO("[Main] %u final results: %s (champion %s)", year, ok ? "ready" : "not yet",
             ok && driverStandingsCount ? driverStandings[0].code : "-");
    return ok;
}

// Off-season: load the completed season's final results. After the last GP, waits for
// RESULTS_POLL_AFTER_SEC like the normal results poll, then retries every 30 min.
void checkSeasonFinalPolling() {
    uint16_t year = offSeasonYear();
    if (year == 0 || hasSeasonFinal(year)) return;

    uint8_t round = 0;  // previous season: Jolpica's "last" race
    if (year == scheduleSeason) {
        // Loaded season just ended: ask for its final round by number, so a "last" that
        // still points at the penultimate race (results not in yet) can't pass as final.
        const SeasonRace& last = seasonRaces[seasonCount - 1];
        if ((long)(nowUTC() - last.gpTimeUtc) < RESULTS_POLL_AFTER_SEC) return;
        round = last.round;
    }

    if (seasonFinalPolled && millis() - lastSeasonFinalPoll < RESULTS_RETRY_MS) return;
    seasonFinalPolled = true;
    lastSeasonFinalPoll = millis();
    if (WiFi.status() != WL_CONNECTED) return;

    DBG_INFO("[Main] Off-season — fetching %u final results", year);
    fetchSeasonFinalWithStatus(year, round);
    requestRedraw();  // also clears the status line on failure
}

// Off-season: poll the schedule feed for next year's calendar. When it appears it becomes
// the active season (persisted), and the display counts down to its opening round.
void checkNextSeasonSchedule(AppConfig& cfg) {
    if (!scheduleSeasonFinished()) return;
    // Switch only once this season is wrapped up: final results loaded and, with Telegram on,
    // the final race result + season summary sent (both are for races[1], which the switch
    // replaces). After 3 days switch regardless - by then Jolpica's "last" race, used to
    // reload the previous season after a reboot, is surely the finale.
    bool wrappedUp = hasSeasonFinal(scheduleSeason) &&
                     (!cfg.telegramEnabled || cfg.seasonEndNotified >= scheduleSeason);
    if (!wrappedUp &&
        (long)(nowUTC() - seasonRaces[seasonCount - 1].gpTimeUtc) < RESULTS_GIVE_UP_SEC) return;
    if (nextSeasonChecked && millis() - lastNextSeasonCheck < NEXT_SEASON_POLL_MS) return;
    nextSeasonChecked = true;
    lastNextSeasonCheck = millis();
    if (WiFi.status() != WL_CONNECTED) return;

    if (fetchNextSeasonSchedule()) {
        cfg.season = scheduleSeason;
        saveConfig(cfg);
        lastScheduleFetch = millis();
        requestRedraw();
    }
}

// --- Post-Race Data Polling ---
void checkResultsPolling() {
    // Off-season results come from checkSeasonFinalPolling()
    if (offSeasonYear() != 0) {
        resultsPollActive = false;
        return;
    }
    time_t now = nowUTC();

    // Use the most recently completed race: current if its GP has passed, else previous.
    // This handles the overlap where we're in race-week for the next race but still
    // within the results window for the race just gone.
    RaceData& raceForResults = (now >= getCurrentRace().gpTimeUtc) ? getCurrentRace() : getPrevRace();
    long secsAfterGP = now - raceForResults.gpTimeUtc;

    // Start polling after GP + 3 hours
    if (secsAfterGP >= RESULTS_POLL_AFTER_SEC &&
        secsAfterGP < RESULTS_GIVE_UP_SEC &&
        !hasResultsFor(raceForResults)) {
        if (!resultsPollActive) {
            DBG_INFO("[Main] Results polling activated for R%d (%.1fh after GP)",
                     raceForResults.round, secsAfterGP / 3600.0f);
        }
        resultsPollActive = true;
    } else {
        resultsPollActive = false;
    }

    if (resultsPollActive &&
        millis() - lastResultsPoll >= RESULTS_RETRY_MS) {
        lastResultsPoll = millis();
        DBG_INFO("[Main] Polling for race results (R%d)...", raceForResults.round);
        if (fetchPostRaceDataWithStatus(raceForResults.round)) {
            resultsPollActive = false;
            requestRedraw();
        }
    }
}

// --- WiFi Reconnect ---
// Monitors WiFi connectivity. When a drop is detected, WiFi.reconnect() is called.
// On reconnection, an NTP resync is triggered so the clock is corrected promptly
// rather than waiting up to an hour for ezTime's automatic re-sync interval.
void checkWiFiReconnect() {
    static bool wifiWasConnected = true;  // Assume connected — setup() blocked until connected
    bool connected = (WiFi.status() == WL_CONNECTED);

    if (!connected && wifiWasConnected) {
        DBG_WARN("[WiFi] Connection lost — attempting reconnect");
        WiFi.reconnect();
    } else if (connected && !wifiWasConnected) {
        DBG_INFO("[WiFi] Reconnected. IP: %s", WiFi.localIP().toString().c_str());
        resyncNTP();
    }
    wifiWasConnected = connected;
}

// --- Post-Race Schedule Updates ---
// GP finished: re-parse the cached schedule so a next race already inside the countdown
// window becomes current now (combined rotation) instead of at the next 24h refresh -
// parseSchedule() only advances once the GP has run.
// Post-race window ended: refresh the schedule so races[1] advances to the next upcoming
// race and the race-week countdown activates without waiting 24h.
void checkPostRaceExpiry() {
    static bool wasInPostRace = false;
    static time_t reparsedForGp = 0;
    RaceData& race = getCurrentRace();

    if (race.gpTimeUtc > 0 && nowUTC() >= gpFinishedUtc(race.gpTimeUtc) &&
        reparsedForGp != race.gpTimeUtc) {
        reparsedForGp = race.gpTimeUtc;
        uint8_t roundBefore = race.round;
        if (loadScheduleFromCache() && getCurrentRace().round != roundBefore) {
            DBG_INFO("[Main] GP finished — R%d now current (combined rotation)",
                     getCurrentRace().round);
            wasInPostRace = false;  // R(n) post-race now shows inside the combined rotation
            requestRedraw();
            return;
        }
    }

    long secsAfterGP = (long)(nowUTC() - race.gpTimeUtc);
    int daysAfterGP = (int)(secsAfterGP / 86400);
    bool inPostRace = (race.gpTimeUtc > 0 && nowUTC() >= gpFinishedUtc(race.gpTimeUtc) &&
                       daysAfterGP < POST_RACE_DAYS);

    if (wasInPostRace && !inPostRace) {
        DBG_INFO("[Main] Post-race window ended — refreshing schedule for next race");
        if (fetchSchedule()) {
            requestRedraw();
            lastScheduleFetch = millis();
        }
    }
    wasInPostRace = inPostRace;
}

// --- NTP Recovery ---
// After a boot on the saved fallback clock (or none), the schedule was parsed against
// that time. Re-pick prev/current/next once real NTP time arrives.
void checkNtpRecovery() {
    if (!bootUsedFallbackTime || !ntpHasSynced()) return;
    bootUsedFallbackTime = false;
    DBG_INFO("[Main] NTP synced after fallback boot — re-parsing schedule");
    if (loadScheduleFromCache()) {
        requestRedraw();
    }
}

// --- Schedule Refresh ---
void checkScheduleRefresh() {
    if (millis() - lastScheduleFetch >= SCHEDULE_REFRESH_MS) {
        lastScheduleFetch = millis();
        DBG_INFO("[Main] 24h schedule refresh triggered");
        if (fetchSchedule()) {
            requestRedraw();
        }
    }
}

// =============================================================
// SETUP
// =============================================================
void setup() {
    Serial.begin(115200);
    // Web installer over USB: answers ESP Web Tools from here on. See improv_setup.h.
    improvBegin();
    delay(500);
    DBG_INFO("=== F1 CYD Notifications v%s ===", FIRMWARE_VERSION);
    DBG_INFO("Running from %s", esp_ota_get_running_partition()->label);
    DBG_INFO("[Main] Debug level: %d", debugLevel);

    // 1. Init display
    DBG_INFO("[Main] 1/12 Initializing display");
    initDisplay();

    // 2. Init screenshot capture (must be ready before startup captures)
    DBG_INFO("[Main] 2/12 Initializing screenshot capture");
#if SCREENSHOT_BUTTON_ENABLED
    initScreenshotCapture(PIN_SD_CS, PIN_SHOT_BTN);
#else
    initScreenshotCapture(PIN_SD_CS, -1);
#endif

    // 3. Show splash
    DBG_INFO("[Main] 3/12 Drawing splash screen");
    drawSplashScreen();
#if SCREENSHOT_STARTUP_CAPTURES
    captureScreenshotNow("boot_splash");
#endif

    // 4. Init LED
    DBG_INFO("[Main] 4/12 Initializing LED");
    initLED();
    pinMode(ADMIN_BUTTON_PIN, INPUT_PULLUP);
    setLED(false, false, true);  // Blue = connecting

    // 5. Init LittleFS and load config
    DBG_INFO("[Main] 5/12 Mounting filesystem and loading config");
    initStorage();
    loadConfig(appConfig);

    // 6. Apply brightness
    DBG_INFO("[Main] 6/12 Applying brightness: %d", appConfig.brightness);
    updateBrightness(appConfig.brightness);

    // 7. Connect WiFi (blocks until connected or restarts)
    DBG_INFO("[Main] 7/12 Starting WiFi");
    setupWiFi(appConfig);
    setLED(false, true, false);  // Green = connected
    drawIPAddress(WiFi.localIP().toString().c_str());
#if SCREENSHOT_STARTUP_CAPTURES
    captureScreenshotNow("boot_wifi_ip");
#endif
    delay(IP_DISPLAY_MS);  // One-off boot hold (setup only) so the IP can be read

    // 8. Sync NTP time
    DBG_INFO("[Main] 8/12 Syncing NTP time (TZ: %s)", appConfig.timezone);
    drawStatusMessage("Syncing time...");
#if SCREENSHOT_STARTUP_CAPTURES
    captureScreenshotNow("boot_sync_time");
#endif
    if (!initTime(appConfig.timezone, appConfig.ntpServer)) {
        DBG_WARN("[Main] Time sync failed - continuing without NTP");
        bootUsedFallbackTime = true;
    }

    // 9. Fetch F1 schedule
    scheduleSeason = appConfig.season;
    DBG_INFO("[Main] 9/12 Fetching F1 schedule (%u season)", scheduleSeason);
    drawStatusMessage("Loading F1 schedule...");
#if SCREENSHOT_STARTUP_CAPTURES
    captureScreenshotNow("boot_loading_schedule");
#endif
    if (!fetchSchedule()) {
        DBG_WARN("[Main] Schedule fetch failed, trying cache");
        if (!loadScheduleFromCache()) {
            DBG_ERROR("[Main] No schedule data available");
            drawStatusMessage("No schedule data available");
#if SCREENSHOT_STARTUP_CAPTURES
            captureScreenshotNow("boot_no_schedule_data");
#endif
            delay(2000);
        }
    }
    lastScheduleFetch = millis();

#if FORCE_POST_RACE_TEST_DISPLAYS
    DBG_INFO("[Main] Test mode enabled: forcing post-race displays and prefetching post-race data");
    fetchPostRaceDataWithStatus(getCurrentRace().round);
#else
    // If we're already in the post-race results window on boot, fetch immediately rather
    // than waiting RESULTS_RETRY_MS (30 min) for the first poll to trigger.
    // Use the most recently completed race — this handles the race-week overlap where
    // the NEXT race is within COUNTDOWN_WEEK_DAYS but results for the PREVIOUS race
    // are still due (e.g. boot on day 2 after R1 when R2 is 5 days away).
    // Off-season results are fetched by checkSeasonFinalPolling() on the first loop pass.
    if (offSeasonYear() == 0) {
        time_t now = nowUTC();
        RaceData& raceForResults = (now >= getCurrentRace().gpTimeUtc) ? getCurrentRace() : getPrevRace();
        long secsAfterGP = (long)(now - raceForResults.gpTimeUtc);
        if (secsAfterGP >= RESULTS_POLL_AFTER_SEC && secsAfterGP < RESULTS_GIVE_UP_SEC) {
            DBG_INFO("[Main] Post-race window at boot — fetching results for R%d", raceForResults.round);
            if (fetchPostRaceDataWithStatus(raceForResults.round)) {
                DBG_INFO("[Main] Post-race data ready");
            } else {
                DBG_WARN("[Main] Post-race fetch failed — will retry in loop");
            }
            lastResultsPoll = millis();  // Suppress duplicate poll for 30 min
        }
    }
#endif

    // 10. Telegram (stateless HTTPS sends - nothing to initialise)
    DBG_INFO("[Main] 10/12 Telegram: %s", appConfig.telegramEnabled ? "enabled" : "disabled");

    // 11. Start web server + OTA
    DBG_INFO("[Main] 11/12 Starting web server");
    setupWebServer(appConfig);

    // 12. Play the title/credits intro after all blocking boot fetches.
    setLED(false, false, false);  // LED off
    DBG_INFO("[Main] 12/12 Starting title and credits animation");
    if (adminCredentials.created() || !adminCredentials.ready()) {
        startupIntroPending = true;
        showAdminCredentials();
    } else {
        startStartupDisplay();
    }

    DBG_INFO("[Main] Setup complete");
    DBG_INFO("[Main] Free heap: %u bytes", ESP.getFreeHeap());
    DBG_INFO("[Main] IP: %s", WiFi.localIP().toString().c_str());
}

// =============================================================
// LOOP
// =============================================================
void loop() {
    // Web installer over USB: device info, WiFi changes. Must run at least every ~1s.
    improvTick();

    // ezTime maintenance (NTP re-sync)
    events();

    serviceAdminButton();
    // Credentials temporarily own the TFT; all rendering stays in this context.
    if (!adminCredentialsVisible.load()) updateDisplay(getCurrentRace());

#if SCREENSHOT_STARTUP_CAPTURES
    static bool bootReadyCaptured = false;
    if (!startupIntroPending && !startupDisplayActive && !adminCredentialsVisible.load() && !bootReadyCaptured) {
        captureScreenshotNow("boot_ready");
        bootReadyCaptured = true;
    }
#endif

    // Screenshot triggers and queued capture execution
    pollScreenshotButton();
    handleScreenshotRequests();

    // Keep servicing serial, time, screenshots and OTA during the intro.
    // Defer synchronous runtime network jobs until its pass has finished.
    if (startupDisplayActive || adminCredentialsVisible.load()) {
        ElegantOTA.loop();
        yield();
        return;
    }

    // Periodic tasks (all non-blocking, millis-based)

    // Notification check - every minute (saves config itself when a bit changes)
    if (millis() - lastNotificationChk >= NOTIFICATION_CHECK_MS) {
        lastNotificationChk = millis();
        checkNotifications(getCurrentRace(), appConfig);
        checkSeasonNotifications(appConfig);
    }

    // Web UI Telegram Test / Resend, queued by the web server
    handleTelegramRequests(appConfig);

    // Post-race results polling
    checkResultsPolling();

    // Off-season: final results, end-of-season message, next year's calendar
    checkSeasonFinalPolling();
    checkNextSeasonSchedule(appConfig);

    // GP finished / post-race expiry — re-pick the current race straight away
    checkPostRaceExpiry();

    // Re-parse the schedule once NTP syncs after a fallback-clock boot
    checkNtpRecovery();

    // Timezone / NTP server changed in the web UI
    applyTimeConfigChange();

    // Schedule refresh - every 24 hours
    checkScheduleRefresh();

    // WiFi reconnect + NTP resync — every 30 seconds
    if (millis() - lastWiFiCheck >= WIFI_CHECK_MS) {
        lastWiFiCheck = millis();
        checkWiFiReconnect();
    }

    // Periodic time save — every 15 minutes, only after a real NTP sync.
    // Guards against re-saving a stale fallback time on repeated failed boots.
    if (millis() - lastTimeSave >= TIME_SAVE_MS) {
        lastTimeSave = millis();
        if (ntpHasSynced() && nowUTC() > MIN_PLAUSIBLE_EPOCH) {
            saveLastKnownTime(nowUTC());
        }
    }

    // Brightness update - every 10 seconds
    if (millis() - lastBrightnessChk >= BRIGHTNESS_CHECK_MS) {
        lastBrightnessChk = millis();
        updateBrightness(appConfig.brightness);
    }

    // ElegantOTA loop handler
    ElegantOTA.loop();

    yield();
}
