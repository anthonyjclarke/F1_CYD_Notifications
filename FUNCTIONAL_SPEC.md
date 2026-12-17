# F1 CYD Notifications: Functional and Operational Specification

## 1. Purpose and Scope

This document describes how the F1 CYD Notifications firmware (0.11.0, built for the 2027 season) behaves on the ESP32-2432S028R (CYD), as implemented in this repository. The user-facing overview is in [README.md](./README.md).

The device connects to Wi-Fi and syncs time over NTP, fetches and caches the F1 schedule, and shows countdowns, schedules and results on the TFT. It can send Telegram notifications, with web UI test and resend controls, and it serves a local web UI for configuration, status, the schedule, debug control and OTA updates.

---

## 2. Functional Specification

### 2.1 Boot and Initialization

On boot the firmware:

1. Starts serial logging and the Improv serial handler.
2. Initializes the TFT.
3. Initializes screenshot capture (MicroSD plus the optional button).
4. Draws the splash screen.
5. Initializes the active-low RGB status LED (blue while connecting).
6. Mounts LittleFS and loads `/config.json`, or defaults if it's missing or invalid.
7. Applies the configured brightness.
8. Loads the web login setting from NVS (`f1-admin`; off, password `Password`, by default) and connects Wi-Fi through WiFiManager (`F1-Display`, timeout `WIFI_TIMEOUT_SEC`). The setup hotspot is open, or uses the login password when login is on. The portal takes Wi-Fi and timezone only; Telegram is set in the web UI. The device restarts if the connection fails. Once connected the LED turns green and the IP address stays on screen for `IP_DISPLAY_MS` (4 s).
9. Syncs NTP and the timezone (`initTime`), falling back to the saved time on failure.
10. Fetches the F1 schedule, falling back to the cached `/races.json`. If the boot lands inside a post-race results window (and it isn't the off-season), results are fetched now rather than at the first 30-minute poll.
11. Reports whether Telegram is enabled. Sends are stateless HTTPS, so there's no client to initialize.
12. Starts the async web server and ElegantOTA.
13. Turns the status LED off and plays the title and credits intro: `F1 CYD Notifications`, the firmware version and the red season badge above the car-and-smoke strip, with creator Anthony Clarke and the data sources (sportstimes, Jolpica) below it. One `ON_NOW_ANIMATION_MS` pass (4.2 s) runs, then the normal display phase starts by itself.

The intro renders cooperatively from the main loop using the existing animation cadence and scanline buffer. Improv serial, time maintenance, screenshots and OTA keep running; synchronous network jobs wait until the intro ends. Normal rotation then starts with a full redraw and a fresh interval, and a live session gets its own full animation pass. The Wi-Fi/IP splash and boot status messages still appear before the intro.

Improv serial provisioning uses a fixed 128-byte receive buffer and accepts RPC payloads of 2–118 bytes. Wi-Fi settings need a 1–32-byte SSID and a 0–64-byte password with exact lengths and no embedded NULs. Bad lengths and checksums are rejected before dispatch. A partial frame expires after a one-second gap between serviced bytes, after which a new request can start. The installer's newline and consecutive-reply patches are still in place. Wi-Fi connection attempts and scans remain synchronous.

### 2.2 Data Sources and Race Model

- Schedule: `https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/<year>.json`
- Results and standings: `https://api.jolpi.ca/ergast/f1/<year>`

`<year>` is the active season: `season` in `/config.json`, defaulting to `DEFAULT_SEASON` (2027). The rollover is walked through in [docs/SEASON_ROLLOVER.md](docs/SEASON_ROLLOVER.md).

Parsing the schedule:

- Reads each race's name, location, round, slug and sessions.
- Takes the current race as the first one where GP + `POST_RACE_DAYS` is still in the future.
- Keeps three races in RAM: previous, current and next.
- Builds the compact season list `seasonRaces[]` (up to 25 rounds, past and future) for the web UI.
- When the current GP has finished (start + 2 h) and the next race is already inside the countdown window, moves the current race forward so race week and the previous results rotate together. The cached schedule is re-parsed as soon as the GP finishes, so this happens straight away.
- Re-parses once NTP syncs after a boot on the saved fallback clock.
- When every GP has run, keeps the last race as current and marks the season complete.

Next season: once the active season is complete, the final results are loaded and (with Telegram on) the summary is sent, or 3 days have passed since the final GP. The device then requests `<year + 1>.json` every 6 hours. A 404 means it isn't published yet. A file whose first race has a GP time becomes the active season: it's cached, parsed and saved to `/config.json`.

Sessions: FP1, FP2, FP3, Sprint Qualifying, Sprint, Qualifying and Race. Sprint weekends have FP1, Sprint Qualifying, Sprint, Qualifying and Race; standard weekends have FP1, FP2, FP3, Qualifying and Race.

### 2.3 Display Behavior

Phases:

- `IDLE`: outside race week, a countdown to the first session.
- `RACE_WEEK_*`: from the first session being within 7 days.
- `POST_RACE_*`: from the nominal GP finish (start + 2 h) until `POST_RACE_DAYS` days after GP start.
- `SEASON_*` (off-season): from the final GP's nominal finish until the next season's opener is within 7 days. This takes priority over the others.

Screens: countdown, schedule table, event details, top-five race result, driver standings, constructor standings, next-race countdown (pure post-race rotation), World Champions (driver and constructor champion with points and wins), and next season ("calendar not yet published", or days to the opener's first practice).

Rotation:

- Race week rotates every 8 s. If the previous race's results are available, the winner, driver standings and constructor standings follow the countdown, event details and schedule.
- Post-race rotates every 10 s.
- The off-season with final results loaded rotates every 10 s: World Champions → final race result → final driver standings → final constructor standings → next season. Without final results only the next-season screen shows, redrawn only when its day count changes.
- Countdown digits refresh every second with a partial redraw to cut flicker.
- During a live session (FP1, FP2, FP3, Qualifying, Sprint Qualifying, Sprint, Race) the countdown becomes the "On Now" display. A 70 × 28 car accelerates left to right with trailing smoke, then the screen advances to event details after `ON_NOW_ANIMATION_MS` (4.2 s). It plays again on the next live-countdown visit. The main loop services frames at up to 25 fps with no delays or heap allocation; synchronous network jobs can still pause it.
- The startup and live-session animations share one car asset: bright red bodywork, yellow detailing and contrasting wheel and helmet details so it stands out on black.
- Running-session detection handles sessions that cross local midnight. A phase change cancels an animation in progress; a redraw keeps its elapsed time.
- Screens advance automatically. Touch input and manual advancement were removed at the user's request.

### 2.4 Brightness

Brightness runs from `0` to `255`. `0` is auto: `analogRead(PIN_LDR)` mapped to 20–255. Any other value is fixed PWM. It's reapplied every 10 seconds and immediately when the web config changes.

### 2.5 Telegram Notifications

Telegram is active when both the bot token and the chat ID are set; `telegramEnabled` is derived from that.

Notifications:

- Race week (at the first notification check inside the race-week window).
- One hour before Qualifying, Sprint Qualifying, Sprint and the Race.
- Results once the post-race data is available.
- End-of-season summary: final race winner, World Champion, top three drivers and constructors, and the next calendar if it's already published.
- Next season's calendar published: race and sprint count, opener and finale dates.
- A web UI test message (`POST /api/telegram/test`) and a resend of the last message (`POST /api/telegram/resend`).

When `POST /api/config` sees the token or chat ID change and both are set, it queues a confirmation message that `loop()` sends. If Telegram is no longer configured, sends simply stop; there's no running client to clear.

Duplicates and state:

- A per-race bitmask (`notificationBits`) prevents duplicates. Each bit is saved to `/config.json` right after its message is sent.
- The bitmask belongs to the race whose GP time is `notifiedGpUtc` (`notGp`) and resets only when a later race becomes current.
- The results message is tracked separately by the GP time of the race it covered (`resGp`), so the previous race's results, sent during the combined window, don't block the current race's.
- The end-of-season summary and calendar message are tracked by year (`seasonEnd`, `calYear`). A config without `calYear` treats its saved season as already announced.
- Nothing is sent until NTP has synced (`ntpHasSynced()`).
- Each send is one HTTPS POST with `parse_mode=Markdown`; an HTTP 400 is resent once as plain text.
- The last successful message is saved separately to `/telegram_last.txt`. **Resend last** resends only that message and can't reconstruct missed notifications.

### 2.6 Post-Race Data Polling

Polling starts at GP + 3 hours, repeats every 30 minutes, and stops when all post-race fetches succeed or GP + `RESULTS_GIVE_UP_SEC` has passed. It fetches the top `MAX_PODIUM` race result for the round, and the top `STANDINGS_TOP_N` driver and constructor standings with current points.

In the off-season `checkResultsPolling()` stands down. From the final GP + 3 hours (or on boot), the device fetches that season's final race by round number, then the driver and constructor standings, which must be after that round, retrying every 30 minutes. Once the next season is loaded, the previous season is fetched as Jolpica's `last` race.

### 2.7 Web UI and HTTP API

The async web server listens on port `80` and is reachable as `http://f1.local` through mDNS (`MDNS_HOSTNAME`, advertising an `_http._tcp` service); the same name is used as the DHCP hostname. The UI is embedded in firmware (`INDEX_HTML` in PROGMEM) and ElegantOTA is mounted at `/update`.

The web login is optional and off by default. When it's on (Settings → Security, `POST /api/access`), settings, diagnostics, screenshots, Telegram actions and OTA need username `admin` and the configured password (8–63 characters, default `Password`); the schedule stays public. The change takes effect immediately, including ElegantOTA's own authentication. A guard runs when the request headers complete, before any body or upload callback. Whether or not login is on, state changes need same-origin evidence or the explicit non-browser request marker, transfer-encoded bodies are rejected, and declared bodies are capped at 2,048 bytes (management) or 2 MiB (OTA). See [docs/ADMIN_ACCESS.md](docs/ADMIN_ACCESS.md).

Holding BOOT for five seconds shows a reset prompt. Releasing it turns login off, restores the default password (removing `f1-admin/auth`) and restarts. Wi-Fi, firmware settings and notification history are kept. A short press does nothing.

Endpoints:

- `GET /`: web UI.
- `GET /favicon.ico`: empty public icon.
- `GET /api/info`: minimal public firmware and time status for schedule viewers.
- `GET /api/admin`: access probe for the management tabs (asks for sign-in when login is on).
- `POST /api/access`: web login on/off (`auth=1|0`) and an optional new `password`.
- `GET /logo.raw`: RGB565 F1 logo bytes.
- `GET /api/config`: current config, including `auth` (web login on/off).
- `POST /api/config`: updates timezone, NTP, Telegram credentials and brightness; saves the config and applies brightness. A changed timezone or NTP server is applied by the main loop (no NTP wait). Changed credentials queue a Telegram confirmation (`telegramTestQueued`).
- `GET /api/telegram/status`: whether Telegram is configured, the saved last message, and `pending` and `lastResult` (-1 none, 0 failed, 1 sent) for the queued web request.
- `POST /api/telegram/test`: queue a verification message (`202`).
- `POST /api/telegram/resend`: queue a resend of the last successful message (`202`).
- `GET /api/status`: heap, uptime, IP and LDR, plus the Hardware & Diagnostics fields: firmware version, build time, running partition, Arduino core and IDF, board, chip, flash size, device name, MAC, SD state, Wi-Fi SSID and RSSI, NTP sync state and server, local time, last reset reason, minimum heap and largest block, LittleFS usage, current race, cached results round, the active `season` and the `offSeason` year (0 in season).
- `GET /api/schedule`: current race sessions with local day and time, and UTC.
- `GET /api/races`: compact season list (every round, past and future) with `season` and `standingsSeason`.
- `GET /api/debug` and `POST /api/debug`: read or set the runtime debug level (0–4).
- `POST /api/screenshot`: queue a capture (SD, or RAM without a card).
- `GET /api/screenshot/status`: capture state, `{sd_ready, ram_ready, busy, lastPath, lastError}`.
- `GET /api/screenshot/download?file=<name>` downloads a BMP from SD; `?ram=1` downloads the RAM capture.

The season panel on the Schedule tab is titled with the active year and has four tabs: Calendar (upcoming rounds), Completed races (with winners), Driver standings and Constructor standings. The browser fetches winners and standings straight from Jolpica (`/<year>/results/1.json`, `/<year>/driverStandings.json`, `/<year>/constructorStandings.json`; CORS-enabled), so the device makes no request for them. Standings use `standingsSeason`, which stays on the season just completed until the new one starts. The tables list the full field (position, name, team, wins, points) with a footnote naming the round they're after, and reload on Refresh. A failed fetch shows "Load failed" in that table only.

### 2.8 Screenshot Capture

Captures are 24-bit BMP files saved to `/shots` on SD, or held in a RAM buffer when there's no card. They can be triggered from the web endpoint (`POST /api/screenshot`, queued and run in the main loop), the optional button (`PIN_SHOT_BTN`, active low, debounced), or the startup capture points enabled by `SCREENSHOT_STARTUP_CAPTURES`. After queuing, the web UI polls `GET /api/screenshot/status` every 250 ms until `busy` clears, then offers a download link from `lastPath`.

Files are named `shot_YYYYMMDD_HHMMSS.bmp` in the user's timezone once time has synced, or `shot_unsynced_XXXXXX.bmp` before that.

TFT_eSPI `pushImage` with PROGMEM data on the ESP32 must not use a transparency key colour: the SPI byte swap makes the key comparison fail. Images meant for a black background use `0x0000` background pixels instead.

---

## 3. Operational Specification

### 3.1 Hardware and Platform

The target is the ESP32 dev profile for the CYD ESP32-2432S028R with an ILI9341 320×240 display in landscape. Touch isn't used: its initialization, polling, calibration and build flags have been removed. The BOOT button (GPIO 0) is read after startup for the web login reset. The RGB LED is active low. Storage is LittleFS on the `min_spiffs.csv` partition layout.

### 3.2 Software Stack

Arduino on PlatformIO, with TFT_eSPI, ArduinoJson, WiFiManager, ESPAsyncWebServer, AsyncTCP, ElegantOTA and ezTime. Telegram uses `HTTPClient`; Improv serial is vendored in `lib/ImprovWiFi`.

### 3.3 Runtime Cadence

| Task                           | Interval                        |
| :----------------------------- | :------------------------------ |
| ezTime `events()`              | Every loop; NTP resync hourly   |
| Notification check             | 60 s                            |
| Schedule refresh               | 24 h                            |
| Results polling                | 30 min, inside its window       |
| Next-season calendar check     | 6 h, once the season is done    |
| Wi-Fi reconnect check          | 30 s                            |
| Saved time (after NTP sync)    | 15 min                          |
| Brightness check               | 10 s                            |
| Countdown refresh              | 1 s                             |

### 3.4 Persistence

| File                 | Contents                                      |
| :------------------- | :-------------------------------------------- |
| `/config.json`       | User configuration and notification state     |
| `/races.json`        | Cached schedule                               |
| `/lasttime.json`     | Last-known-good UTC time for NTP fallback     |
| `/telegram_last.txt` | Last successfully sent Telegram message       |
| `/results.json`      | Helpers exist; no active callers              |

`/config.json` keys: `tz`, `ntp`, `bot`, `chat`, `bright`, `notRound`, `notBits`, `notGp`, `resGp`, `season`, `seasonEnd`, `calYear`, `tgOn`.

Defaults when the config is missing or invalid: timezone `Europe/London`, NTP `pool.ntp.org`, brightness `128`, Telegram off, season `DEFAULT_SEASON`.

Wi-Fi credentials and the web login (`f1-admin`) are in NVS.

### 3.5 Failure and Recovery

- Wi-Fi auto-connect fails: the device restarts.
- NTP sync fails: it uses `/lasttime.json` if that holds a plausible time, otherwise carries on with a warning.
- Schedule fetch fails: it uses the cached schedule; with no cache, it carries on with a warning and status message. A download that doesn't parse is rejected and never replaces `/races.json`. If the refresh at the end of a post-race window fails, the cached schedule is re-parsed so the next race still becomes current.
- Post-race fetch partly fails: marked incomplete and retried at the next poll.
- Telegram send fails: no bit is set, so it can retry at the next check if the condition still holds.
- Telegram test or resend fails: the web UI shows an error, and the serial log has `[Telegram]` details.

### 3.6 Observability and Control

Serial debug output has runtime levels 0–4, adjustable from the web API without a reboot. Log lines carry module prefixes (`[Main]`, `[F1]`, `[Web]`, `[Telegram]` and others).

### 3.7 Security and Trust

Requests to GitHub (schedule), Jolpica (results) and Telegram all use HTTPS with certificate verification disabled (`setInsecure()`). The web login is off by default, so the web UI, APIs and OTA are open to the local network until it's turned on; then management and OTA use HTTP Digest over plain local HTTP (see section 2.7 and [docs/ADMIN_ACCESS.md](docs/ADMIN_ACCESS.md)).

### 3.8 Known Functional Gaps

There's no dedicated display state when there's neither a fetched nor a cached schedule. The WiFiManager portal only takes Wi-Fi and timezone; the NTP server, brightness and Telegram are set through the web UI or the config file.

---

## 4. Acceptance Checklist (As Implemented)

- Boots to an operational state with or without an existing config.
- Shows countdown, schedule and results screens according to the race phase.
- Refreshes the schedule daily and retries results after a race.
- Persists the user config and notification bitmask.
- The web UI reads and updates the config and shows live status and schedule data.
- The web UI shows the season calendar, completed races with winners, and driver and constructor standings.
- After the final GP, shows the champions and final-standings rotation, sends one end-of-season summary, and moves to the next season when its calendar is published.
- The web UI can test Telegram credentials and resend the last successful message.
- The debug level can be changed at runtime.
- The OTA endpoint is reachable on the local network.
