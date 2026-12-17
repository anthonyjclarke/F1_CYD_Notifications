# F1 CYD Notifications

<!-- Note: Update version badge below when FIRMWARE_VERSION changes in include/config.h -->
![Version](https://img.shields.io/badge/version-0.10.0-blue.svg)
![Platform](https://img.shields.io/badge/platform-ESP32-blue.svg)
![License](https://img.shields.io/badge/license-MIT-yellow.svg)

F1 race-week display and notification firmware for the **ESP32-2432S028R (Cheap Yellow Display)**.

I have to start by recognising the great work by @witnessmenow with https://github.com/witnessmenow/F1-Arduino-Notifications.  I started this project out with a Fork to "modernise" and add some features that I wanted but hit a wall so started afresh with a project brief and ask my good friend Claude.ai to get started.  This is what we now have, still more to do, but I'm happy with the little CYD on my desk keeping me updated!

The device shows upcoming F1 sessions, race-week countdown, and post-race data on the 320x240 TFT, with optional Telegram alerts and a local web UI for configuration, Telegram testing, screenshots, and OTA updates.

![Telegram Message](./images/Telegram.jpg)

## Install

**[anthonyjclarke.github.io/F1_CYD_Notifications][installer]** installs the
latest release from the browser – no PlatformIO, no drivers to build. It needs
desktop Chrome, Edge or Opera.

1. Pick your board – CYD 2.8″ (ESP32-2432S028R).
2. Plug it in with a USB data cable, click **Connect & install** and choose its
   port.
3. On a new board, say yes to erasing it. When flashing finishes, choose
   **Configure WiFi** and pick your network. (Or skip it and join the
   `F1-Display` hotspot, which opens the WiFiManager setup page.)
4. **Visit device** opens the web UI. Set your timezone there, and for alerts
   your own Telegram bot token and chat ID (see [TELEGRAM_SETUP.md](./TELEGRAM_SETUP.md)).
   Telegram is optional; the display works without it.

A board already running this firmware is recognised and offered **Update**,
which keeps WiFi and every setting. Each [release][releases] also carries the
images for flashing by hand. Use `*-firmware.bin` on the web UI's `/update`
page (ElegantOTA). `*-merged.bin` is a clean install at `0x0` with esptool, and
it **erases WiFi**; the LittleFS settings survive it.

[installer]: https://anthonyjclarke.github.io/F1_CYD_Notifications/
[releases]: https://github.com/anthonyjclarke/F1_CYD_Notifications/releases

## What It Does

- Connects to Wi-Fi with captive portal onboarding (WiFiManager); auto-reconnects if connection drops
- Syncs NTP time using configurable timezone (IANA format); persists last-known-good epoch to LittleFS so the clock survives a failed NTP boot
- Web UI provides curated dropdowns for Timezone and NTP server; saving a new timezone immediately recalculates all session local times and forces the TFT display to refresh so schedule times reflect the chosen zone
- Fetches the current season's F1 schedule from Sportstimes JSON
- Displays rotating race-week and post-race screens on TFT
- After the last race: World Champions, final standings and a next-season screen; watches the schedule feed for next year's calendar and moves to it automatically
- Polls post-race results/standings from Jolpica API
- Sends Telegram notifications (race week, pre-session, result, end-of-season summary, next calendar published) with Web UI test/resend controls
- Serves local config/status UI and OTA firmware update page
- Captures live TFT screenshots to MicroSD as BMP files
  
## Hardware

- Board: ESP32-2432S028R (2.8" ILI9341 touch TFT)
- Display: 320x240 landscape
- Touch input: unused; screen advancement is automatic
- Backlight: PWM on `PIN_BL`
- RGB LED: active-low status LED
- LDR: optional auto-brightness input

Pins and display constants are defined in [include/config.h](./include/config.h).

## Software Stack

- [PlatformIO](https://github.com/platformio/platformio-core) + Arduino framework
- [`TFT_eSPI`](https://github.com/Bodmer/TFT_eSPI)
- [`ArduinoJson`](https://github.com/bblanchon/ArduinoJson)
- [`WiFiManager`](https://github.com/tzapu/WiFiManager)
- [`ESPAsyncWebServer`](https://github.com/mathieucarbou/ESPAsyncWebServer) + [`AsyncTCP`](https://github.com/mathieucarbou/AsyncTCP)
- [`ElegantOTA`](https://github.com/ayushsharma82/ElegantOTA)
- [`ezTime`](https://github.com/ropg/ezTime)

Project configuration: [platformio.ini](./platformio.ini)

## Quick Start

### 1. Build

```bash
pio run
```

The checked-in car asset is used directly by normal builds. To edit its palette or geometry, install the optional Python dependency with `python3 -m pip install Pillow`, then run `python3 tools/generate_f1_car.py`. It regenerates `include/f1_race_car.h` and the two previews under `tools/`; output paths resolve from the script's location. Run `python3 tools/preview_race_animation.py` to check the rendered animation strip afterwards.

To try the installer page against your own build, after `pio run`:

```bash
python3 ../cyd-web-installer/tools/make_manifests.py --out _site
```

```bash
python3 -m http.server -d _site 8000
```

Never publish a local build or `_site/`. Release images are built only by CI
on a `v*` tag (`.github/workflows/firmware.yml`).

### 2. Upload firmware

```bash
pio run -t upload --upload-port /dev/cu.usbserial-REPLACE_ME
```

Replace `/dev/cu.usbserial-REPLACE_ME` with your current ESP32 serial port. The port name can change after reconnecting the board or changing USB ports.

### 3. Upload LittleFS (if needed)

```bash
pio run -t uploadfs --upload-port /dev/cu.usbserial-REPLACE_ME
```

Use the same current serial port here as the firmware upload command.

### 4. Open serial monitor

```bash
pio device monitor -b 115200
```

## First Boot and Setup

1. If Wi-Fi is not configured, join the open `F1-Display` hotspot and provide Wi-Fi credentials. Timezone is optional in the portal; Telegram settings are entered later.
2. Open `http://f1.local/` (or `http://<device-ip>/`). There is no login by default.
3. Optional: in **Settings → Security**, tick **Require login** and set a password (default `Password`). Settings, diagnostics and OTA then ask for username `admin`; the schedule stays public.
4. Forgotten the password? After startup, hold BOOT for five seconds, then release: login turns off, the password returns to `Password` and the device restarts. Wi-Fi, settings and notification history are kept.

Existing devices keep their Wi-Fi and configuration when upgrading. See [Web login and recovery](docs/ADMIN_ACCESS.md).

## TFT Screens

![All TFT screens](./images/tft/all_screens.png)

Every image here is drawn by the firmware's own rendering code (`include/display_renderer.h`) using real data: the 2027 Bahrain sprint weekend and the 2026 season results, in the Australia/Sydney time zone. [`tools/screens/render_screens.py`](tools/screens/render_screens.py) compiles the renderer on the host against a pixel-accurate TFT_eSPI stand-in and the real fonts. Its output is pixel-identical to screenshots taken on the device (`--compare` checks this), so screens that only appear during a race weekend can be refreshed at any time.

### Startup

| Boot splash | Startup credits |
| :---: | :---: |
| <img src="./images/tft/01_boot_splash.png" width="320" alt="Boot splash"> | <img src="./images/tft/02_startup.gif" width="320" alt="Startup credits with the car pass"> |

The red badge shows the season the release was built for (`DEFAULT_SEASON`).

### Race week

| Countdown | Race details |
| :---: | :---: |
| <img src="./images/tft/03_race_week_countdown.png" width="320" alt="Race week countdown"> | <img src="./images/tft/04_race_details.png" width="320" alt="Race details"> |
| **Schedule** | **Session starting soon** |
| <img src="./images/tft/05_race_schedule.png" width="320" alt="Race schedule"> | <img src="./images/tft/06_session_starting_soon.png" width="320" alt="Session starting soon"> |

### Session on now

<img src="./images/tft/07_session_on_now.gif" width="320" alt="Session on now with the car pass">

### After the race

| Race result | Driver standings | Constructor standings |
| :---: | :---: | :---: |
| <img src="./images/tft/08_race_result.png" width="260" alt="Race result"> | <img src="./images/tft/09_driver_standings.png" width="260" alt="Driver standings"> | <img src="./images/tft/10_constructor_standings.png" width="260" alt="Constructor standings"> |

### Off-season

| Season champions | Next season countdown | Calendar not yet published |
| :---: | :---: | :---: |
| <img src="./images/tft/11_season_champions.png" width="260" alt="Season champions"> | <img src="./images/tft/14_next_season.png" width="260" alt="Next season countdown"> | <img src="./images/tft/15_next_season_unpublished.png" width="260" alt="Next calendar not yet published"> |

The off-season rotation also shows the final race result and the final driver and constructor standings (`FINAL ... STANDINGS` titles). See [Season rollover](docs/SEASON_ROLLOVER.md).

To refresh the images after a display change:

```bash
python3 tools/screens/render_screens.py
```

## Display State Flow

Phase detection runs every loop tick via `determinePhase()`. Off-season takes priority, then post-race, then race week; otherwise the display is idle.

```mermaid
stateDiagram-v2
    direction TB
    state "Idle: countdown to next race" as Idle
    state "Race week (8 s per screen)" as RaceWeek {
        direction LR
        Countdown --> Details
        Details --> Schedule
        Schedule --> Countdown
        Schedule --> Results: previous results cached
        Results --> Countdown
    }
    state "Post-race (10 s per screen, 3 days)" as PostRace {
        direction LR
        Winner --> Drivers
        Drivers --> Constructors
        Constructors --> NextRace
        NextRace --> Winner
    }
    state "Off-season (10 s per screen)" as OffSeason {
        direction LR
        Champions --> FinalResult
        FinalResult --> FinalDrivers
        FinalDrivers --> FinalConstructors
        FinalConstructors --> NextSeason
        NextSeason --> Champions
    }
    Idle --> RaceWeek: first session within 7 days
    RaceWeek --> PostRace: GP start + 2 h
    PostRace --> Idle: 3 days after the GP
    PostRace --> RaceWeek: next race week already started
    RaceWeek --> OffSeason: final GP + 2 h
    OffSeason --> RaceWeek: next opener within 7 days
```

`Results` in race week is the combined rotation: race result, driver standings, then constructor standings for the previous race. A live session replaces the countdown with the *Session on now* car view until the session's nominal end.

| Phase       | Condition                                          | Rotation                            |
| :---------- | :------------------------------------------------- | :---------------------------------- |
| Off-season  | Final GP finished, or next opener > 7 days away    | `POST_RACE_ROTATE_MS` (10 s)        |
| Post-race   | GP start + 2 h until `POST_RACE_DAYS` (3) later    | `POST_RACE_ROTATE_MS` (10 s)        |
| Race week   | First session within `COUNTDOWN_WEEK_DAYS` (7)     | `DISPLAY_ROTATE_MS` (8 s)           |
| Idle        | None of the above                                  | Single countdown, updated each 1 s  |

**Screen descriptions:**

| State                            | Screen                                                       |
| :------------------------------- | :----------------------------------------------------------- |
| `STATE_IDLE`                     | Countdown to next race (days) with F1 logo                   |
| `STATE_RACE_WEEK_COUNTDOWN`      | Days, then HH:MM:SS on session day; car view when live       |
| `STATE_RACE_WEEK_EVENT_DETAILS`  | Round, name, dates, sprint/standard, first session and GP    |
| `STATE_RACE_WEEK_SCHEDULE`       | Session table with day and local time                        |
| `STATE_POST_RACE_WINNER`         | Top-five race result with constructors                       |
| `STATE_POST_RACE_DRIVERS`        | Driver standings (top `STANDINGS_TOP_N`)                     |
| `STATE_POST_RACE_CONSTRUCTORS`   | Constructor standings (top `STANDINGS_TOP_N`)                |
| `STATE_POST_RACE_NEXT_RACE`      | Countdown to the next race                                   |
| `STATE_SEASON_CHAMPIONS`         | Drivers' and constructors' champions of the season           |
| `STATE_SEASON_NEXT`              | Next season's opener countdown, or "not yet published"       |

Screens advance automatically using the active phase's rotation interval or animation completion. Touch input is unused.

## Functional Operation

### Startup sequence

1. Init display
2. Init screenshot capture (SD + optional button trigger)
3. Draw splash screen
4. Init LED status
5. Mount LittleFS + load config
6. Apply brightness
7. Connect Wi-Fi
8. Sync time
9. Fetch schedule (fallback to cache)
10. Report Telegram enablement (stateless HTTPS sends)
11. Start web server + OTA
12. Clear the status LED and play a 4.2-second car-and-smoke intro with the project title, firmware version, creator and data credits, then enter normal display rotation automatically. It runs after boot data loading, while serial, time maintenance and OTA continue to be serviced.

### Main loop periodic tasks

- `events()` for ezTime maintenance
- BOOT button handling for web login reset
- Display render/update state machine
- Notifications check every **60s**
- Post-race results polling every **30m** (active window only)
- Post-race expiry check → immediate schedule refresh when window closes
- Schedule refresh every **24h**
- WiFi reconnect check every **30s** → NTP resync on reconnection
- Time save to LittleFS every **15m** (only after a confirmed NTP sync)
- Brightness update every **10s**
- ElegantOTA loop handler

### Data sources

- Schedule: [sportstimes/f1](https://github.com/sportstimes/f1) — `https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/<year>.json`
- Results/standings: [Jolpica F1 API](https://github.com/jolpica/jolpica-f1) — `https://api.jolpi.ca/ergast/f1/<year>`

`<year>` is the active season, saved in `/config.json`. Once its last GP has run and the final results are in, the device checks for `<year + 1>.json` every 6 hours and switches to it when it is published.

### End of season

After the final GP the display shows an off-season rotation (10 s each): World Champions → final race result → final driver standings → final constructor standings → next season. The next-season screen says the calendar is not yet published, or counts down to the opener's first practice once it is. The normal race-week rotation returns in the opener's race week. Telegram sends one end-of-season summary and one "calendar published" message per season. The whole changeover is automatic; see [Season rollover](docs/SEASON_ROLLOVER.md) for the timeline, reboots, fresh installs and checks.

## Telegram Notifications

Enabled when both bot token and chat ID are configured (see details in [TELEGRAM_SETUP.md](./TELEGRAM_SETUP.md)).

When Telegram credentials are changed in the Web UI, the firmware sends a confirmation message to the configured chat straight away. The Settings tab also provides:

- **Send test**: sends a verification message using the saved token/chat ID.
- **Resend last**: resends the last Telegram message that was successfully delivered and saved on LittleFS.

Notification types:

- Race week notification (first notification check inside race-week window)
- Pre-session notification (1 hour before):
  - Sprint Qualifying
  - Sprint
  - Qualifying
  - Race
- Race result notification after data becomes available
- End-of-season summary (final race winner, World Champion, top three drivers and constructors), once per season
- Next season's calendar published (race and sprint count, opener and finale), once per season

Each notification is sent once per race: a bitmask saved to config right after each send, reset only when a later race becomes current, with sends paused until NTP has synced. The resend cache is stored separately at `/telegram_last.txt`; it can survive reboot, but it only contains a message that previously sent successfully.

## Web UI

A light, single-page UI with three tabs. The status bar under the header shows connection, firmware version and NTP state, refreshed every 10 s.

With the optional web login on (Settings → Security), the Schedule tab stays public and opening either management tab shows the browser's sign-in dialog (username `admin`).

- **Schedule** – cards for the next session (live countdown), Grand Prix time and races left; the post-race podium; this weekend's sessions; and the season panel (below).
- **Settings** – timezone and NTP server, display brightness (0 = auto), Telegram bot token and chat ID with test / resend, and the optional web login (on/off and password).
- **System / Diagnostics** – firmware, network, hardware, system and F1-data panels, plus OTA update, TFT screenshot and serial debug level.

The open tab is kept in the URL (`/#sch`, `/#cfg`, `/#diag`). The status bar can be dismissed with ×; it reappears by itself if the device is unreachable or NTP isn't synced.

The **season** panel (titled with the active year) at the bottom of the Schedule tab has four tabs:

- **Calendar** – upcoming rounds; the current race is highlighted.
- **Completed races** – past rounds with the winner, linked to the full race results.
- **Driver standings** – position, driver, team, wins and points for the whole grid. In the off-season, before the next season starts, both standings tabs show the season just completed.
- **Constructor standings** – position, team, wins and points.

Winners and standings come from the Jolpica F1 API and are fetched by the browser, not the device, so they add no load or memory use on the ESP32. They reload with **Refresh**. A footnote shows which round the standings are after.

| Schedule | Settings | System / Diagnostics |
| :---: | :---: | :---: |
| [<img src="./images/WebUI_Schedule.jpg" width="260" alt="Web UI Schedule">](./images/WebUI_Schedule.jpg) | [<img src="./images/WebUI_Settings.jpg" width="260" alt="Web UI Settings">](./images/WebUI_Settings.jpg) | [<img src="./images/WebUI_Diagnostics.jpg" width="260" alt="Web UI System / Diagnostics">](./images/WebUI_Diagnostics.jpg) |
| **Driver standings** | **Constructor standings** | |
| [<img src="./images/WebUI_Drivers.jpg" width="260" alt="Web UI Driver standings">](./images/WebUI_Drivers.jpg) | [<img src="./images/WebUI_Constructors.jpg" width="260" alt="Web UI Constructor standings">](./images/WebUI_Constructors.jpg) | |

Click an image for full size. [`tools/screens/render_webui.py`](tools/screens/render_webui.py) captures them from the firmware's own page using the device's public schedule data and live Jolpica standings. Settings and Diagnostics show placeholder values (device name, IP, MAC, Wi-Fi), and the Telegram fields are empty.

## Web UI and API

Base URL: `http://f1.local/` or `http://<device-ip>/`

The device announces itself over mDNS as `f1.local` and registers `f1` as its DHCP hostname, so routers that publish DHCP names also resolve it (e.g. `f1.localdomain`). `.local` names work on macOS, iOS, Linux and Windows 10+; some Android devices don't support them, so use the IP shown on the boot screen there. The name is `MDNS_HOSTNAME` in `include/config.h` – give each device a different one if you run more than one on the same network.

- `GET /` web UI (Schedule, Settings, System / Diagnostics)
- `GET /update` OTA page
- `GET /api/config` current config JSON
- `POST /api/config` update config
  - Timezone and NTP server can be selected from curated dropdowns in the Web UI
- `GET /api/telegram/status` Telegram configured/ready/last-message status
- `POST /api/telegram/test` send a Telegram verification message
- `POST /api/telegram/resend` resend the last successfully sent Telegram message
- `GET /api/status` heap/uptime/IP and the Hardware & Diagnostics panel data
- `GET /api/schedule` current race sessions
- `GET /api/races` all season rounds, past and future, plus `season` and `standingsSeason`
- `GET /api/debug` get debug level
- `POST /api/debug` set debug level (0..4)
- `POST /api/screenshot` queue TFT screenshot capture (SD card or RAM fallback)
- `GET /api/screenshot/status` poll capture state (`busy`, `lastPath`, `lastError`)
- `GET /api/screenshot/download` download captured BMP (SD file or RAM buffer)

## Screenshot Capture (MicroSD)

The project includes a portable screenshot module in:
- `include/screenshot_capture.h`

What it does:
- Captures the current 320x240 TFT frame at runtime
- Saves 24-bit BMP images to MicroSD in `SCREENSHOT_DIR` (default `/shots`)
- Uses request-queue flow so web/button triggers execute safely in `loop()`

Trigger options:
- Web UI: **System / Diagnostics → Capture screenshot**
- Web API: `POST /api/screenshot`
- Optional physical button (active LOW, `INPUT_PULLUP`) on `PIN_SHOT_BTN`

Download options:
- Web UI: **Capture screenshot** — polls for completion then shows download link
- Web API: `GET /api/screenshot/download?file=<name>` (SD) or `?ram=1` (RAM fallback)
- Status polling: `GET /api/screenshot/status` → `{sd_ready, ram_ready, busy, lastPath, lastError}`

Physical switch wiring (example):

```text
ESP32-2432S028R (CYD)

   GPIO27 (PIN_SHOT_BTN) o------.
                                |
                           [ Momentary
                             Pushbutton ]
                                |
   GND -------------------------'

Optional: use GPIO22 instead by changing PIN_SHOT_BTN in config.h
```

Config flags in `include/config.h`:
- `PIN_SD_CS` (default `5`)
- `PIN_SHOT_BTN` (default `27`)
- `SCREENSHOT_WEB_ENABLED` (`1` enabled)
- `SCREENSHOT_BUTTON_ENABLED` (`0` disabled by default)
- `SCREENSHOT_DEBOUNCE_MS`
- `SCREENSHOT_DIR`

Output files:
- Synced time: `/shots/shot_YYYYMMDD_HHMMSS.bmp` (user timezone)
- Unsynced early boot fallback: `/shots/shot_unsynced_XXXXXX.bmp`

## Configuration Storage

LittleFS files:

- `/config.json` user settings + notification state
- `/races.json` cached schedule payload
- `/lasttime.json` last-known-good UTC epoch (NTP fallback for failed-sync boots)
- `/telegram_last.txt` last successfully sent Telegram message, used by `Resend last`
- `/results.json` reserved helper cache (not active in current flow)

Config keys (`/config.json`):

- `tz`, `ntp`, `bot`, `chat`, `bright`, `notRound`, `notBits`, `tgOn`

## Logging and Debug

Runtime debug levels:

- `0` Off
- `1` Error
- `2` Warn
- `3` Info (default)
- `4` Verbose

Change at runtime from web UI or `/api/debug`.

## Known Limitations

- Web login is off by default; when on it uses HTTP Digest on the local network (no TLS) – see [docs/ADMIN_ACCESS.md](docs/ADMIN_ACCESS.md)
- No dedicated "no schedule" screen if the first boot has neither network nor a cached schedule
- Some network clients currently use insecure TLS mode

## Project Structure

- `src/main.cpp` main setup/loop orchestration
- `include/display_renderer.h` TFT drawing functions
- `include/display_states.h` display phase/state machine
- `include/f1_data.h` schedule/results fetch + parse
- `include/telegram_handler.h` notification logic
- `include/web_server.h` local web UI + API + OTA
- `include/config_manager.h` LittleFS config/cache I/O
- `include/time_utils.h` NTP/timezone/countdown helpers
- `include/admin_access.h` / `include/admin_web_access.h` optional web login, BOOT reset and request guard
- `tests/host/`, `tests/admin/`, `tests/improv/` host-side regression checks
- `tools/screens/` renders every TFT screen for the docs into `images/tft/`

## Acknowledgements

- [witnessmenow/F1-Arduino-Notifications](https://github.com/witnessmenow/F1-Arduino-Notifications) — original idea and starting point
- [sportstimes/f1](https://github.com/sportstimes/f1) — F1 season schedule JSON feed
- [Jolpica F1 API](https://github.com/jolpica/jolpica-f1) — post-race results, driver standings, and constructor standings

## Related Docs

- Functional/operational detail: [FUNCTIONAL_SPEC.md](./FUNCTIONAL_SPEC.md)
- End of season and next-season switch: [docs/SEASON_ROLLOVER.md](docs/SEASON_ROLLOVER.md)
- Web login and recovery: [docs/ADMIN_ACCESS.md](docs/ADMIN_ACCESS.md)
- Change history: [CHANGELOG.md](./CHANGELOG.md)
- Project notes: [CLAUDE.md](./CLAUDE.md)
