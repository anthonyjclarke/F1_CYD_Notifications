#pragma once

// =============================================================
// F1 CYD Notifications - Configuration
// ESP32-2432S028R (2.8" Cheap Yellow Display)
// =============================================================

// --- Firmware identity (read by the web installer tooling) ---
// #define, not constexpr: display_renderer.h formats it with "%s" and the
// tooling reads either form. PROJECT_NAME is frozen - Improv reports it and
// ESP Web Tools offers "Update" only when it matches the manifest name.
#define FIRMWARE_VERSION    "0.11.0-dev"
#define PROJECT_NAME        "F1_CYD_Notifications"
#define PROJECT_DISPLAY_NAME "F1 CYD Notifications"
#define PROJECT_AUTHOR      "Anthony Clarke"
#define PROJECT_REPO_URL    "https://github.com/anthonyjclarke/F1_CYD_Notifications"
#define BOARD_NAME          "ESP32-2432S028R (CYD 2.8\u2033)"   // web UI diagnostics

// --- CYD Pin Mapping (v1/v2) ---
// TFT display pins defined in platformio.ini build_flags
#define PIN_BL          21    // Backlight (PWM)
#define PIN_LED_R        4    // RGB LED
#define PIN_LED_G       16
#define PIN_LED_B       17
#define PIN_LDR         34    // Light dependent resistor
#define PIN_SD_CS        5    // MicroSD CS (CYD expansion / onboard SD slot)
#define PIN_SD_MOSI     23    // MicroSD MOSI
#define PIN_SD_MISO     19    // MicroSD MISO
#define PIN_SD_SCK      18    // MicroSD SCK
#define PIN_SHOT_BTN    27    // Optional screenshot button (active LOW)
#define ADMIN_BUTTON_PIN 0   // BOOT button; press only after the firmware has started

// --- Display ---
#define SCREEN_WIDTH   320
#define SCREEN_HEIGHT  240
#define TFT_ROTATION     1    // Landscape

// --- Backlight PWM ---
#define BL_PWM_CHANNEL   0
#define BL_PWM_FREQ   5000
#define BL_PWM_RES       8    // 8-bit (0-255)

// --- WiFi ---
#define AP_NAME             "F1-Display"   // setup hotspot; shown by the installer page
#define WIFI_AP_NAME        AP_NAME
#define WIFI_TIMEOUT_SEC    0
#define IP_DISPLAY_MS       4000  // Hold IP address on boot screen after WiFi connects
#define MDNS_HOSTNAME       "f1"  // Web UI at http://f1.local; also the DHCP hostname (lowercase, no dots)

// --- Improv-Serial (web installer: WiFi setup + "Update" detection) ---
#define IMPROV_SETUP_ENABLED   1
#define IMPROV_DEVICE_PREFIX   "F1"   // macro: pasted into a string literal

// --- File Paths (LittleFS) ---
#define CONFIG_FILE         "/config.json"
#define RACE_CACHE_FILE     "/races.json"
#define RESULTS_CACHE_FILE  "/results.json"
#define TIME_CACHE_FILE     "/lasttime.json"
#define TELEGRAM_LAST_FILE  "/telegram_last.txt"

// --- F1 Data URLs ---
// The season year is a runtime value (config.json "season"): it advances by itself once
// next year's calendar appears on the schedule feed. %u = season year.
// Schedule source: https://github.com/sportstimes/f1
#define SCHEDULE_URL_FMT    "https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/%u.json"
// Results/standings source: Jolpica F1 API — https://github.com/jolpica/jolpica-f1
#define JOLPICA_URL_FMT     "https://api.jolpi.ca/ergast/f1/%u"
#define DEFAULT_SEASON      2027        // First boot / config without a "season" key (docs/SEASON_ROLLOVER.md)

// --- Timing Constants ---
#define SCHEDULE_REFRESH_MS     (24UL * 60 * 60 * 1000)  // 24 hours
#define RESULTS_RETRY_MS        (30UL * 60 * 1000)       // 30 minutes
#define RESULTS_POLL_AFTER_SEC  (3 * 60 * 60)            // 3 hours after GP
#define RESULTS_GIVE_UP_SEC     (POST_RACE_DAYS * 24 * 60 * 60)  // Stop retrying after post-race window
#define DISPLAY_ROTATE_MS       8000                     // Screen rotation
#define POST_RACE_ROTATE_MS     10000                    // Post-race rotation
#define COUNTDOWN_UPDATE_MS     1000                     // 1 second
#define ON_NOW_ANIMATION_MS     4200UL                   // One car + smoke pass, then advance
#define ON_NOW_FRAME_MS         40UL                     // Up to 25 animation frames/second
#define NOTIFICATION_CHECK_MS   (60UL * 1000)            // 1 minute
#define BRIGHTNESS_CHECK_MS     (10UL * 1000)            // 10 seconds
#define WIFI_CHECK_MS           (30UL * 1000)            // WiFi reconnect check interval
#define TIME_SAVE_MS            (15UL * 60 * 1000)       // Periodic time save to LittleFS
#define TELEGRAM_TIMEOUT_MS     10000                    // Bot API reply timeout (one attempt per send)
#define NEXT_SEASON_POLL_MS     (6UL * 60 * 60 * 1000)   // Off-season: check for next year's calendar

// --- Time Validation ---
// Minimum plausible epoch: 2025-01-01 00:00:00 UTC.
// Any saved or NTP time below this is treated as invalid.
#define MIN_PLAUSIBLE_EPOCH     1735689600UL

// --- Race Week ---
#define COUNTDOWN_WEEK_DAYS     7           // Days before race to start countdown
#define POST_RACE_DAYS          3           // Days to show post-race data
#define NOTIFY_HOURS_BEFORE     1           // Hours before session to notify
#define FORCE_POST_RACE_TEST_DISPLAYS 0     // 1 = force post-race screen rotation for UI testing

// --- Display Colors (RGB565) ---
#define COLOR_BG            TFT_BLACK
#define COLOR_F1_RED        0xF800
#define COLOR_TEXT           TFT_WHITE
#define COLOR_GRID           0x4208     // Dark gray
#define COLOR_HIGHLIGHT      0xFFE0     // Yellow
#define COLOR_COUNTDOWN      TFT_WHITE
#define COLOR_TRACK          0xF800     // Red
#define COLOR_HEADER_BG      0xF800     // F1 Red
#define COLOR_HEADER_TEXT     TFT_WHITE
#define COLOR_SESSION_TEXT    0xCE59    // Light gray
#define COLOR_PODIUM_GOLD    0xFEA0
#define COLOR_PODIUM_SILVER  0xC618
#define COLOR_PODIUM_BRONZE  0xCC60

// --- Limits ---
#define MAX_RACES            3     // Store prev/current/next
#define MAX_SESSIONS         7     // Max sessions per race
#define MAX_STANDINGS        10    // Top 10 standings
#define STANDINGS_TOP_N      8     // Show/fetch Top 8 standings (8 rows fit at 19px rowH, last row at y=193)
#define MAX_PODIUM           5     // Podium positions (top 5 shown on race result screen)

// --- Web Server ---
#define WEB_SERVER_PORT      80

// --- Optional web login (off by default; set up in the web UI Settings tab) ---
#define ADMIN_USERNAME          "admin"
#define ADMIN_NVS_NAMESPACE     "f1-admin"
#define ADMIN_DEFAULT_PASSWORD  "Password"   // until changed in Settings / after BOOT reset
#define ADMIN_PASSWORD_MIN      8U    // WPA2 limits: the setup hotspot reuses it when login is on
#define ADMIN_PASSWORD_MAX      63U
#define ADMIN_BUTTON_DEBOUNCE_MS 30UL
#define ADMIN_RESET_HOLD_MS     5000UL   // hold BOOT, then release: login off + default password
#define ADMIN_MESSAGE_MS        5000UL   // "reset failed" message time
#define ADMIN_MAX_POST_BYTES    2048U
#define ADMIN_MAX_OTA_BYTES     (2UL * 1024 * 1024)

// --- Screenshot Capture ---
#define SCREENSHOT_WEB_ENABLED     1
#define SCREENSHOT_BUTTON_ENABLED  0
#define SCREENSHOT_DEBOUNCE_MS     250
#define SCREENSHOT_DIR             "/shots"
#define SCREENSHOT_STARTUP_CAPTURES 0   // Set to 0 before release builds
