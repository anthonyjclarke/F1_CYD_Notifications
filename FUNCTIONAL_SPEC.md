# F1 CYD Notifications: Functional and Operational Specification

## 1. Purpose and Scope
This document specifies the current implemented behavior of the F1 CYD Notifications firmware for ESP32-2432S028R (CYD), based on the code in this repository.

The device:
- Connects to Wi-Fi and syncs time via NTP.
- Fetches and caches Formula 1 schedule data.
- Renders race countdown/schedule/results on TFT display.
- Optionally sends Telegram notifications, with Web UI test and resend controls.
- Exposes a local web UI for configuration, status, schedule view, debug control, and OTA update.

## 2. Functional Specification

### 2.1 Boot and Initialization Flow
On boot, the firmware performs this sequence:
1. Initialize serial logging.
2. Initialize TFT.
3. Initialize screenshot subsystem (MicroSD + optional button trigger).
4. Render splash screen.
5. Initialize RGB status LED (active-low).
6. Mount LittleFS and load config from `/config.json` (or defaults if missing/invalid).
7. Apply configured brightness.
8. Load the web login setting from NVS (`f1-admin`; off with password `Password` by default). Connect Wi-Fi via WiFiManager (`F1-Display`, timeout from `WIFI_TIMEOUT_SEC`); the setup AP is open, or uses the login password when login is on. The portal accepts Wi-Fi and timezone; Telegram is configured in Settings. Reboots on connection failure.
9. Sync NTP/timezone (`initTime`).
10. Fetch F1 schedule from network; fallback to cached schedule from `/races.json`.
11. Report Telegram enablement (sends use stateless HTTPS; no client initialization).
12. Start Async web server + ElegantOTA.
13. Clear the status LED, then show the title and credits intro after all boot data fetches: `F1 CYD Notifications` and firmware version above the existing car-and-smoke strip; creator Anthony Clarke and data sources sportstimes / Jolpica below it. Play one `ON_NOW_ANIMATION_MS` pass (4.2 seconds) before entering the normal display phase automatically.

The intro renders cooperatively in the main loop using the existing animation cadence and scanline buffer. Serial Improv, time maintenance, screenshots and OTA continue to be serviced; synchronous runtime network jobs wait until the intro ends. Normal rotation starts with a full redraw and a fresh interval. A live session then receives its own complete animation pass. The existing Wi-Fi/IP splash and boot status messages remain before the intro.

Improv serial provisioning uses a fixed 128-byte receive buffer and accepts RPC payloads of 2–118 bytes. Nested Wi-Fi settings require a 1–32-byte SSID and 0–64-byte password, exact lengths and no embedded NULs. Invalid lengths/checksums are rejected before dispatch. A partial frame expires after a one-second gap between serviced bytes; later requests can start a fresh frame. Existing installer newline and consecutive-reply patches remain active. Wi-Fi connection attempts and scans are still synchronous.

### 2.2 Data Sources and Race Model
- Schedule source: `https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/<year>.json`
- Results/standings source: `https://api.jolpi.ca/ergast/f1/<year>`
- `<year>` is the active season (`season` in `/config.json`, default `DEFAULT_SEASON`). Rollover walkthrough: `docs/SEASON_ROLLOVER.md`.

Schedule parse behavior:
- Loads race fields: name, location, round, slug, sessions.
- Finds current race anchor as first race where `gp + POST_RACE_DAYS > now`.
- Stores 3 races in RAM: previous/current-next/next-after.
- Builds compact upcoming race list (up to 25 rounds) for web season table.
- If the current race's GP has finished (start + 2 h) and the next race is already within the countdown window, advances the current anchor to support combined race-week + previous-results rotation. The cached schedule is re-parsed when the GP finishes so this happens straight away.
- After a boot on the saved fallback clock, the schedule is re-parsed once NTP syncs.
- If every GP has run, the last race stays current and the season is complete.
- Next season: once the active season is complete, its final results are loaded and (with Telegram on) the summary is sent — or 3 days after the final GP — the device requests `<year + 1>.json` every 6 hours. A 404 means not yet published. A file whose first race has a GP time becomes the active season: it is cached, parsed and saved to `/config.json`.

Session modeling:
- Supports FP1/FP2/FP3, Sprint Qualifying, Sprint, Qualifying, Race.
- Sprint weekends include: FP1, Sprint Qualifying, Sprint, Qualifying, Race.
- Standard weekends include: FP1, FP2, FP3, Qualifying, Race.

### 2.3 Display Behavior
Display phases:
- `IDLE`: outside race week, shows countdown to first session.
- `RACE_WEEK_*`: starts when first session is within 7 days.
- `POST_RACE_*`: starts at the nominal GP finish (start + 2 hours); expires `POST_RACE_DAYS` days after GP start.
- `SEASON_*` (off-season): from the final GP's nominal finish until the next season's opener is within 7 days. Takes priority over the phases above.

Display states:
- Countdown
- Schedule table
- Event details
- Race result top 5
- Driver standings
- Constructor standings
- Next race countdown in pure post-race rotation
- World Champions (driver and constructor champion, points, wins)
- Next season: "calendar not yet published", or days to the opener's first practice

Rotation behavior:
- Race week states rotate every 8s.
- Post-race states rotate every 10s.
- Off-season with final results loaded rotates every 10s: World Champions → final race result → final driver standings → final constructor standings → next season. Without final results only the next-season screen shows; it redraws only when its day count changes.
- Countdown digits refresh every 1s with partial redraw to reduce flicker.
- During active F1 sessions (FP1, FP2, FP3, Qualifying, Sprint Qualifying, Sprint, Race), countdown automatically switches to the "On Now" display. A 70 × 28 car accelerates left to right with trailing smoke, then advances to event details after `ON_NOW_ANIMATION_MS` (4.2 seconds). It repeats on the next live-countdown visit. Frames are serviced by the main loop at up to 25 fps, without animation delays or heap allocation; synchronous network jobs can still pause rendering.
- Startup and live-session animation share the same car asset, with bright red bodywork, yellow detailing and contrasting wheel/helmet details for visibility on black.
- Running-session detection covers sessions crossing local midnight. Phase changes cancel an in-progress animation; redraws preserve its elapsed time.
- Screen advancement is automatic. Touch input and manual advancement have been removed at the user's request.
- If previous-race results are available during race week, race-week rotation includes winner, driver standings, and constructor standings screens after the standard countdown/event/schedule screens.

### 2.4 Brightness Control
- Brightness range: `0..255`.
- `0` = auto mode using LDR (`analogRead(PIN_LDR)` mapped to 20..255).
- Non-zero = fixed PWM brightness.
- Brightness reapplied every 10 seconds and immediately on web config update.

### 2.5 Telegram Notification Logic
Telegram is active only if:
- `telegramEnabled == true`
- bot token configured
- chat ID configured
- `telegramEnabled` is derived from both token and chat ID being non-empty.

Notification types:
- Race-week message (first notification check during race-week window).
- Pre-session messages (1 hour before): Qualifying, Sprint Qualifying, Sprint, Race.
- Results message after post-race data becomes available.
- End-of-season summary: final race winner, World Champion, top three drivers and constructors, and the next calendar if already published.
- Next season calendar published: race and sprint count, opener and finale dates.
- Web UI test message via `POST /api/telegram/test`.
- Last-message resend via `POST /api/telegram/resend`.

Credential update behavior:
- `POST /api/config` detects token/chat changes.
- If both fields are configured, it queues a confirmation test message, sent from `loop()`.
- If Telegram is no longer configured, sends stop (there is no running client to clear).

Deduplication/state:
- Per-race bitmask (`notificationBits`) prevents duplicates; each bit is saved to `/config.json` straight after its message is sent.
- Bitmask belongs to the race whose GP time is `notifiedGpUtc` (`notGp`); it resets only when a later race becomes current.
- The results message is tracked separately by the GP time of the race it was for (`resGp`), so previous-race results sent in the combined window don't suppress the current race's.
- The end-of-season summary and calendar message are tracked by year (`seasonEnd`, `calYear`). Configs without `calYear` treat their saved season as already announced.
- No notifications are sent until NTP has synced (`ntpHasSynced()`).
- Each send is one HTTPS POST with `parse_mode=Markdown`; an HTTP 400 is resent once as plain text.
- The last successfully sent Telegram message is persisted separately at `/telegram_last.txt`.
- `Resend last` resends only that saved successful message; it does not reconstruct missed event notifications.

### 2.6 Post-Race Data Polling
- Polling starts at GP + 3 hours.
- Poll interval: every 30 minutes.
- Polling stops when:
  - all post-race data fetches succeed, or
  - GP + `RESULTS_GIVE_UP_SEC` is exceeded.

Off-season instead (`checkResultsPolling()` stands down):
- After the final GP + 3 hours (or on boot), fetch that season's final race by round number, then driver and constructor standings, which must be after that round. Retry every 30 minutes.
- Once the next season is loaded, the previous season is fetched as Jolpica's `last` race.

Fetched post-race datasets:
- Race result top `MAX_PODIUM` for race round.
- Driver standings top `STANDINGS_TOP_N` with current points tally.
- Constructor standings top `STANDINGS_TOP_N` with current points tally.

### 2.7 Web UI and HTTP API
Server:
- Async web server on port `80`.
- Reachable as `http://f1.local` via mDNS (`MDNS_HOSTNAME`, `_http._tcp` service advertised); the same name is set as the DHCP hostname.
- Root UI is embedded in firmware (`INDEX_HTML` in PROGMEM).
- ElegantOTA mounted at `/update`.

Web login is optional and off by default. When on (Settings → Security, `POST /api/access`), settings, diagnostics, screenshots, Telegram actions and OTA require username `admin` and the configured password (8–63 characters, default `Password`); schedule viewing stays public. The change applies immediately, including ElegantOTA's own authentication. An early handler guard runs at header completion before body/upload callbacks. Whether or not login is on, state changes require same-origin evidence or the explicit non-browser request marker, transfer-encoded bodies are rejected, and declared bodies are bounded to 2,048 bytes for management or 2 MiB for OTA. See `docs/ADMIN_ACCESS.md`.

Holding BOOT for five seconds shows a reset prompt; release turns login off, restores the default password (removes `f1-admin/auth`) and restarts. Stored Wi-Fi, firmware settings and notification history are preserved. A short press does nothing.

Endpoints:
- `GET /` web UI.
- `GET /favicon.ico` empty public icon response.
- `GET /api/info` minimal public firmware/time status for schedule viewers.
- `GET /api/admin` access probe for management tabs (prompts for sign-in when login is on).
- `POST /api/access` set web login on/off (`auth=1|0`) and optionally a new `password`.
- `GET /logo.raw` RGB565 F1 logo bytes.
- `GET /api/config` current config JSON, including `auth` (web login on/off).
- `POST /api/config` update timezone, NTP, Telegram credentials, brightness; saves config; applies brightness; a changed timezone/NTP server is applied by the main loop (no NTP wait); queues a Telegram confirmation message when credentials change (`telegramTestQueued`).
- `GET /api/telegram/status` Telegram configured, saved last message, `pending` and `lastResult` (-1 none, 0 failed, 1 sent) of the queued web request.
- `POST /api/telegram/test` queue a Telegram verification message (`202`).
- `POST /api/telegram/resend` queue a resend of the last successfully sent Telegram message (`202`).
- `GET /api/status` heap, uptime, IP, LDR, plus the Hardware & Diagnostics fields: firmware version, build time, running partition, Arduino core / IDF, board, chip, flash size, device name, MAC, SD state, WiFi SSID/RSSI, NTP sync state and server, local time, last reset reason, minimum heap / largest block, LittleFS usage, current race, cached results round, active `season` and `offSeason` year (0 in season).
- `GET /api/schedule` current race sessions with local day/time and UTC.
- `GET /api/races` compact season list (every round, past and future), with `season` and `standingsSeason`.
- `GET /api/debug` get runtime debug level.
- `POST /api/debug` set runtime debug level (0-4).
- `POST /api/screenshot` queue screenshot capture (SD or RAM depending on SD availability).
- `GET /api/screenshot/status` poll capture state: `{sd_ready, ram_ready, busy, lastPath, lastError}`.
- `GET /api/screenshot/download?file=<name>` download named BMP from SD.
- `GET /api/screenshot/download?ram=1` download RAM-captured BMP.

Schedule tab, season panel (titled with the active year):
- Four tabs: Calendar (upcoming rounds), Completed races (with winner), Driver standings, Constructor standings.
- Winners and standings are fetched by the browser directly from Jolpica (`/<year>/results/1.json`, `/<year>/driverStandings.json`, `/<year>/constructorStandings.json`; CORS-enabled). Standings use `standingsSeason`: the season just completed until the new one starts. The device makes no request for them.
- Standings tables list the full field (position, name, team, wins, points) with a footnote giving the round they are after; they reload on Refresh. A failed fetch shows "Load failed" in that table only.

### 2.8 Screenshot Capture
- Saves TFT captures as 24-bit BMP files to SD folder `/shots` when SD card is present.
- Falls back to RAM buffer capture when no SD card is available.
- Trigger sources:
  - Web endpoint (`POST /api/screenshot`) — uses request-queue model; actual capture runs in main loop
  - Optional physical button (`PIN_SHOT_BTN`, active LOW, debounce)
  - Optional startup capture points controlled by `SCREENSHOT_STARTUP_CAPTURES`
- Web UI polls `GET /api/screenshot/status` (250 ms interval) after queuing until `busy` clears, then presents a download link using `lastPath`.
- Naming behavior:
  - Time synced: `shot_YYYYMMDD_HHMMSS.bmp` (user timezone)
  - Time unsynced: `shot_unsynced_XXXXXX.bmp`
- Note: TFT_eSPI `pushImage` with PROGMEM data on ESP32 must not use a transparency key colour — ESP32 SPI byte-swap causes the key comparison to fail. Images intended for black backgrounds use `0x0000` background pixels instead.

## 3. Operational Specification

### 3.1 Hardware/Platform
- Target board: ESP32 dev profile for CYD ESP32-2432S028R.
- Display: ILI9341 320x240 landscape.
- Touch input is unused; touch initialization, polling, calibration and build flags are removed.
- BOOT button: GPIO0, sampled after firmware startup for web login reset.
- LED: onboard RGB, active-low.
- Storage: LittleFS (`min_spiffs.csv` partition).

### 3.2 Software Stack
- Framework: Arduino (PlatformIO).
- Key libraries: TFT_eSPI, ArduinoJson, WiFiManager, ESPAsyncWebServer, AsyncTCP, ElegantOTA, ezTime (Telegram via `HTTPClient`).

### 3.3 Runtime Cadence and Timing
- NTP maintenance: `events()` each loop; ezTime resync every 1h.
- Notification check: every 60s.
- Schedule refresh: every 24h.
- Results polling: every 30m during active polling window.
- Next-season calendar check: every 6h once the season is complete.
- Brightness check: every 10s.
- Display countdown refresh: every 1s.

### 3.4 Persistence Model
Files:
- `/config.json`: user configuration + notification state.
- `/races.json`: cached schedule payload.
- `/lasttime.json`: last-known-good UTC epoch for NTP fallback.
- `/telegram_last.txt`: last successfully sent Telegram message.
- `/results.json`: helper functions exist; currently not used by active flows.

Config keys in `/config.json`:
- `tz`, `ntp`, `bot`, `chat`, `bright`, `notRound`, `notBits`, `notGp`, `resGp`, `season`, `seasonEnd`, `calYear`, `tgOn`.

Defaults when config missing/invalid:
- Timezone `Europe/London`
- NTP `pool.ntp.org`
- Brightness `128`
- Telegram disabled
- Season `DEFAULT_SEASON`

### 3.5 Failure and Recovery Behavior
- Wi-Fi auto-connect failure -> device restart.
- NTP sync failure -> falls back to `/lasttime.json` if it contains a plausible epoch; otherwise continues with warning.
- Schedule fetch failure -> fallback to cached schedule; if cache unavailable, continues with warning/status message.
- Post-race data partial failure -> marked incomplete and retried in next polling interval.
- Telegram send failure -> no bit set for that message; can retry on next check if condition still true.
- Telegram test/resend failure -> Web UI returns an error message and serial logs include `[Telegram]` details.

### 3.6 Observability and Control
- Serial debug with runtime levels 0..4.
- Debug level adjustable via web API without reboot.
- Logs include module prefixes (`[Main]`, `[F1]`, `[Web]`, `[Telegram]`, etc).

### 3.7 Security/Trust Characteristics (Current Implementation)
- GitHub schedule fetch uses HTTPS with certificate verification disabled (`setInsecure()`).
- Telegram client uses HTTPS with certificate verification disabled (`setInsecure()`).
- Jolpica API calls use HTTPS with certificate verification disabled (`setInsecure()`).
- Web login is off by default: the web UI, APIs and OTA are open to the local network until it is turned on; then management and OTA use HTTP Digest over local HTTP (see section 2.7 and `docs/ADMIN_ACCESS.md`).

### 3.8 Known Functional Gaps
- No dedicated display state when there is neither a fetched nor a cached schedule.
- WiFiManager captures timezone/bot/chat only; NTP server and brightness are adjusted via web UI/config file.

## 4. Acceptance Checklist (As Implemented)
- Device can boot to operational state with or without existing config.
- Device shows countdown/schedule/results screens according to race phase.
- Device refreshes schedule daily and retries results after race.
- Device persists user config and notification bitmask.
- Web UI can read/update config and show live status/schedule data.
- Web UI shows the season calendar, completed races with winners, and driver and constructor standings.
- After the final GP the device shows the champions/final-standings rotation, sends one end-of-season summary, and moves to the next season when its calendar is published.
- Web UI can test Telegram credentials and resend the last successfully sent Telegram message.
- Debug level can be changed at runtime.
- OTA endpoint is reachable on local network.
