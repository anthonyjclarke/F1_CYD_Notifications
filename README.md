<h1 align="center">F1 CYD Notifications</h1>

<p align="center">
    An F1 race-week countdown, results board and Telegram notifier for the ESP32 Cheap Yellow Display.
</p>

<p align="center">
    <img src="./images/tft/02_startup.gif" width="480" alt="Startup screen: the car pass with the 2027 season badge">
</p>

<p align="center">
    <a href="docs/SEASON_ROLLOVER.md"><img src="https://img.shields.io/badge/F1_season-2027-E10600" alt="F1 season 2027"></a>
    <a href="https://github.com/anthonyjclarke/F1_CYD_Notifications/releases/latest"><img src="https://img.shields.io/github/v/release/anthonyjclarke/F1_CYD_Notifications?label=release&color=E10600" alt="Latest release"></a>
    <a href="https://github.com/anthonyjclarke/F1_CYD_Notifications/releases/latest"><img src="https://img.shields.io/github/release-date/anthonyjclarke/F1_CYD_Notifications?label=released" alt="Release date"></a>
    <a href="https://github.com/anthonyjclarke/F1_CYD_Notifications/actions/workflows/firmware.yml"><img src="https://img.shields.io/github/actions/workflow/status/anthonyjclarke/F1_CYD_Notifications/firmware.yml?branch=main&label=firmware%20build" alt="Firmware build"></a>
    <a href="https://github.com/anthonyjclarke/F1_CYD_Notifications/commits/dev"><img src="https://img.shields.io/github/last-commit/anthonyjclarke/F1_CYD_Notifications/dev?label=last%20commit" alt="Last commit on dev"></a>
    <br>
    <a href="https://anthonyjclarke.github.io/F1_CYD_Notifications/"><img src="https://img.shields.io/badge/install-from_your_browser-2EA44F?logo=googlechrome&logoColor=white" alt="Install from your browser"></a>
    <img src="https://img.shields.io/badge/board-CYD_ESP32--2432S028R-F7D51D" alt="Board: CYD ESP32-2432S028R">
    <img src="https://img.shields.io/badge/platform-ESP32-E7352C?logo=espressif&logoColor=white" alt="Platform: ESP32">
    <img src="https://img.shields.io/badge/PlatformIO-Arduino-F5822A?logo=platformio&logoColor=white" alt="PlatformIO, Arduino framework">
    <a href="TELEGRAM_SETUP.md"><img src="https://img.shields.io/badge/alerts-Telegram-26A5E4?logo=telegram&logoColor=white" alt="Telegram alerts"></a>
    <a href="LICENSE"><img src="https://img.shields.io/github/license/anthonyjclarke/F1_CYD_Notifications?color=yellow" alt="License: MIT"></a>
</p>

<p align="center">
    <a href="#install">Install</a> ·
    <a href="#tft-screens">Screens</a> ·
    <a href="#web-ui">Web UI</a> ·
    <a href="#telegram-notifications">Telegram</a> ·
    <a href="#build-from-source">Build</a> ·
    <a href="#documentation">Docs</a>
</p>

> [!IMPORTANT]
> **Updated for the 2027 season.** Releases from 0.11.0 on are built for 2027: a fresh install loads the 2027 calendar straight away, and the startup screen, boot splash and serial banner all carry a red **2027 SEASON** marker. A device already running 2026 doesn't need reflashing. It finishes 2026 with a champions and final-standings rotation, then moves to 2027 by itself once the calendar is published; the test board did exactly that at the end of 2026. See [Season rollover](docs/SEASON_ROLLOVER.md).

---

## About

I have to start by recognising the great work by [@witnessmenow](https://github.com/witnessmenow) on [F1-Arduino-Notifications](https://github.com/witnessmenow/F1-Arduino-Notifications). I began this project as a fork to "modernise" it and add the features I wanted, hit a wall, and started again from a project brief with my good friend Claude.ai. This is where it has got to. There's still more to do, but I'm happy with the little CYD on my desk keeping me updated!

The 320×240 TFT shows the upcoming sessions, a race-week countdown and post-race results. Telegram alerts are optional, and a local web UI handles configuration, Telegram testing, screenshots and OTA updates.

![Telegram message](./images/Telegram.jpg)

---

## Features

- **Race week on the TFT:** countdown, event details and the session table in your timezone, rotating every 8 s, with an animated car when a session is live.
- **Post-race:** top-five result plus driver and constructor standings for three days after each Grand Prix.
- **End of season:** World Champions, the final standings and a next-season screen. The device watches the schedule feed for next year's calendar and switches to it automatically.
- **Telegram:** race week, one hour before qualifying, sprint qualifying, sprint and race, results, an end-of-season summary and "next calendar published". The web UI can send a test and resend the last message.
- **Web UI** at `http://f1.local/`: schedule, season calendar, completed races, full standings, settings, diagnostics, OTA and TFT screenshots.
- **Resilient clock and network:** captive portal onboarding through WiFiManager, automatic Wi-Fi reconnect, and a last-known-good time saved to LittleFS so a failed NTP boot still shows the right race.
- **Timezone aware:** curated timezone and NTP dropdowns. Saving a new timezone recalculates every session time and redraws the TFT straight away.
- **Optional web login** with a BOOT-button reset that keeps Wi-Fi and settings.
- **Screenshots** of the live TFT as BMP files on MicroSD (or RAM without a card).

---

## Install

**[anthonyjclarke.github.io/F1_CYD_Notifications][installer]** installs the latest release from the browser, with no PlatformIO and no drivers to build. It needs desktop Chrome, Edge or Opera.

1. Pick your board: CYD 2.8″ (ESP32-2432S028R).
2. Plug it in with a USB data cable, click **Connect & install** and choose its port.
3. On a new board, say yes to erasing it. When flashing finishes, choose **Configure WiFi** and pick your network. (Or skip that and join the `F1-Display` hotspot, which opens the WiFiManager setup page.)
4. **Visit device** opens the web UI. Set your timezone there, plus your own Telegram bot token and chat ID if you want alerts (see [TELEGRAM_SETUP.md](./TELEGRAM_SETUP.md)). Telegram is optional; the display works without it.

A board already running this firmware is recognised and offered **Update**, which keeps Wi-Fi and every setting. Each [release][releases] also carries images for flashing by hand:

| File               | Use                                           |
| :----------------- | :-------------------------------------------- |
| `*-firmware.bin`   | Web UI `/update` page (ElegantOTA)            |
| `*-merged.bin`     | Clean install at `0x0` with esptool           |

The merged image **erases Wi-Fi** (stored in NVS); the LittleFS settings survive it.

[installer]: https://anthonyjclarke.github.io/F1_CYD_Notifications/
[releases]: https://github.com/anthonyjclarke/F1_CYD_Notifications/releases

### First boot

1. If Wi-Fi isn't configured, join the open `F1-Display` hotspot and enter your Wi-Fi details. Timezone is optional in the portal; Telegram is set later in the web UI.
2. Open `http://f1.local/` (or `http://<device-ip>/`; the IP shows on the boot screen). There's no login by default.
3. Optional: in **Settings → Security**, tick **Require login** and set a password (default `Password`). Settings, diagnostics and OTA then ask for username `admin`. The schedule stays public.
4. Forgotten the password? After startup, hold BOOT for five seconds, then release. Login turns off, the password goes back to `Password` and the device restarts. Wi-Fi, settings and notification history are kept.

Existing devices keep their Wi-Fi and configuration when upgrading. See [Web login and recovery](docs/ADMIN_ACCESS.md).

---

## TFT screens

![All TFT screens](./images/tft/all_screens.png)

Every image here is drawn by the firmware's own rendering code (`include/display_renderer.h`) from real data: the 2027 Bahrain sprint weekend and the 2026 season results, in the Australia/Sydney timezone. [`tools/screens/render_screens.py`](tools/screens/render_screens.py) compiles the renderer on the host against a pixel-accurate TFT_eSPI stand-in and the real fonts. Its output matches device screenshots pixel for pixel (`--compare` checks this), so screens that only appear on a race weekend can be refreshed at any time.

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

---

## How the display picks a screen

`determinePhase()` runs every loop tick. Off-season wins, then post-race, then race week; otherwise the display is idle.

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

`Results` in race week is the combined rotation: race result, driver standings and constructor standings for the previous race. A live session replaces the countdown with the *Session on now* car view until the session's nominal end.

| Phase      | Condition                                    | Rotation                     |
| :--------- | :------------------------------------------- | :--------------------------- |
| Off-season | Final GP finished, or next opener > 7 days   | `POST_RACE_ROTATE_MS` (10 s) |
| Post-race  | GP start + 2 h until `POST_RACE_DAYS` (3)    | `POST_RACE_ROTATE_MS` (10 s) |
| Race week  | First session within `COUNTDOWN_WEEK_DAYS`   | `DISPLAY_ROTATE_MS` (8 s)    |
| Idle       | None of the above                            | One countdown, updated 1 s   |

| State                           | Screen                                          |
| :------------------------------ | :---------------------------------------------- |
| `STATE_IDLE`                    | Days to the next race, with the F1 logo         |
| `STATE_RACE_WEEK_COUNTDOWN`     | Days, then HH:MM:SS; car view when live         |
| `STATE_RACE_WEEK_EVENT_DETAILS` | Round, name, dates, sprint flag, key times      |
| `STATE_RACE_WEEK_SCHEDULE`      | Session table with day and local time           |
| `STATE_POST_RACE_WINNER`        | Top-five result with constructors               |
| `STATE_POST_RACE_DRIVERS`       | Driver standings (top `STANDINGS_TOP_N`)        |
| `STATE_POST_RACE_CONSTRUCTORS`  | Constructor standings (top `STANDINGS_TOP_N`)   |
| `STATE_POST_RACE_NEXT_RACE`     | Countdown to the next race                      |
| `STATE_SEASON_CHAMPIONS`        | Drivers' and constructors' champions            |
| `STATE_SEASON_NEXT`             | Opener countdown, or "not yet published"        |

Screens advance on the phase's rotation timer or when an animation finishes. Touch input isn't used.

### End of season

After the final GP the display rotates every 10 s through World Champions, the final race result, final driver standings, final constructor standings and the next season. The next-season screen says the calendar isn't published yet, or counts down to the opener's first practice once it is. Normal race-week rotation returns in the opener's race week.

Telegram sends one end-of-season summary and one "calendar published" message per season. The whole changeover is automatic. [Season rollover](docs/SEASON_ROLLOVER.md) covers the timeline, reboots, fresh installs and what to check.

---

## Web UI

A light single-page UI with three tabs. The status bar under the header shows connection, firmware version and NTP state, refreshed every 10 s. You can dismiss it with ×; it comes back by itself if the device is unreachable or NTP isn't synced. The open tab is kept in the URL (`/#sch`, `/#cfg`, `/#diag`).

- **Schedule:** cards for the next session (live countdown), the Grand Prix time and races left; the post-race podium; this weekend's sessions; and the season panel.
- **Settings:** timezone and NTP server, display brightness (0 = auto from the LDR), Telegram bot token and chat ID with **Send test** and **Resend last**, and the optional web login (on/off and password).
- **System / Diagnostics:** firmware, network, hardware, system and F1-data panels, plus OTA update, TFT screenshot and serial debug level.

With the web login on, the Schedule tab stays public and opening either management tab brings up the browser's sign-in dialog (username `admin`).

The **season panel** at the bottom of the Schedule tab is titled with the active year and has four tabs:

- **Calendar:** upcoming rounds, with the current race highlighted.
- **Completed races:** past rounds with the winner, linked to the full results.
- **Driver standings:** position, driver, team, wins and points for the whole grid.
- **Constructor standings:** position, team, wins and points.

In the off-season, until the next season starts, both standings tabs show the season just completed. Winners and standings come from the Jolpica F1 API and are fetched by the browser, not the device, so they add no load or memory use on the ESP32. They reload with **Refresh**, and a footnote shows which round the standings are after.

| Schedule | Settings | System / Diagnostics |
| :---: | :---: | :---: |
| [<img src="./images/WebUI_Schedule.jpg" width="260" alt="Web UI Schedule">](./images/WebUI_Schedule.jpg) | [<img src="./images/WebUI_Settings.jpg" width="260" alt="Web UI Settings">](./images/WebUI_Settings.jpg) | [<img src="./images/WebUI_Diagnostics.jpg" width="260" alt="Web UI System / Diagnostics">](./images/WebUI_Diagnostics.jpg) |
| **Driver standings** | **Constructor standings** | |
| [<img src="./images/WebUI_Drivers.jpg" width="260" alt="Web UI Driver standings">](./images/WebUI_Drivers.jpg) | [<img src="./images/WebUI_Constructors.jpg" width="260" alt="Web UI Constructor standings">](./images/WebUI_Constructors.jpg) | |

Click an image for full size. [`tools/screens/render_webui.py`](tools/screens/render_webui.py) captures them from the firmware's own page using the device's public schedule data and live Jolpica standings. Settings and Diagnostics show placeholder values (device name, IP, MAC, Wi-Fi), and the Telegram fields are empty.

### Finding the device

The device announces itself over mDNS as `f1.local` and registers `f1` as its DHCP hostname, so routers that publish DHCP names resolve it too (for example `f1.localdomain`). `.local` names work on macOS, iOS, Linux and Windows 10+. Some Android devices don't support them; use the IP shown on the boot screen there. The name is `MDNS_HOSTNAME` in `include/config.h`. Give each device its own name if you run more than one on the same network.

---

## Telegram notifications

Telegram is on when both a bot token and a chat ID are set. [TELEGRAM_SETUP.md](./TELEGRAM_SETUP.md) walks through creating the bot and finding the chat ID.

The device sends:

- a race-week message (at the first notification check inside the race-week window);
- a reminder one hour before Sprint Qualifying, Sprint, Qualifying and the Race;
- the race result once the data is available;
- an end-of-season summary (final race winner, World Champion, top three drivers and constructors), once per season;
- a "next season's calendar published" message (race and sprint count, opener and finale), once per season.

Changing the Telegram credentials in the web UI sends a confirmation message straight away. **Send test** sends a fresh verification message, and **Resend last** resends the last message that was delivered successfully.

Each notification goes out once per race. A bitmask is saved to config right after each send and reset only when a later race becomes current, and nothing is sent until NTP has synced. The resend copy lives separately in `/telegram_last.txt`, so it survives a reboot, but it only ever holds a message that was sent successfully.

---

## Hardware

| Part      | Detail                                        |
| :-------- | :-------------------------------------------- |
| Board     | ESP32-2432S028R, 2.8″ ILI9341 touch TFT       |
| Display   | 320×240 landscape                             |
| Touch     | Not used; screens advance automatically       |
| Backlight | PWM on `PIN_BL` (GPIO 21)                     |
| RGB LED   | Active-low boot status (GPIO 4/16/17)         |
| LDR       | Optional auto-brightness (GPIO 34)            |
| BOOT      | GPIO 0, long press resets the web login       |
| MicroSD   | Optional, for screenshots                     |

TFT pins are build flags in [platformio.ini](./platformio.ini). Every other pin and constant is in [include/config.h](./include/config.h).

---

## Build from source

Built with [PlatformIO](https://github.com/platformio/platformio-core) and the Arduino framework (`espressif32@6.9.0`, `esp32dev`, env `cyd`) on these libraries:

[TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) ·
[ArduinoJson](https://github.com/bblanchon/ArduinoJson) ·
[WiFiManager](https://github.com/tzapu/WiFiManager) ·
[ESPAsyncWebServer](https://github.com/mathieucarbou/ESPAsyncWebServer) + [AsyncTCP](https://github.com/mathieucarbou/AsyncTCP) ·
[ElegantOTA](https://github.com/ayushsharma82/ElegantOTA) ·
[ezTime](https://github.com/ropg/ezTime)

Telegram uses the core `HTTPClient`, and Improv serial provisioning is vendored in `lib/ImprovWiFi`.

```bash
pio run
```

Upload, replacing the port with your board's current one (it can change after reconnecting or switching USB ports):

```bash
pio run -t upload --upload-port /dev/cu.usbserial-REPLACE_ME
```

Upload LittleFS if needed, using the same port:

```bash
pio run -t uploadfs --upload-port /dev/cu.usbserial-REPLACE_ME
```

Open the serial monitor:

```bash
pio device monitor -b 115200
```

### Host tests

These need Python 3 and a C++11 compiler with AddressSanitizer and UndefinedBehaviorSanitizer. They compile the production headers against stubs; they don't replace checks on the CYD.

```bash
python3 tests/host/run_tests.py
```

```bash
python3 tests/admin/run_tests.py
```

```bash
python3 tests/improv/run_tests.py
```

`tests/host` covers display phases, timing and the animation; `tests/admin` the web login, BOOT reset and request guard; `tests/improv` the serial provisioning parser.

### Car asset

Normal builds use the checked-in car image. To change its palette or geometry, install the optional dependency with `python3 -m pip install Pillow`, then run `python3 tools/generate_f1_car.py`. It regenerates `include/f1_race_car.h` and the two previews under `tools/`, resolving paths from the script's own location. Run `python3 tools/preview_race_animation.py` afterwards to check the rendered animation strip.

### Installer page

To try the installer page against your own build, after `pio run`:

```bash
python3 ../cyd-web-installer/tools/make_manifests.py --out _site
```

```bash
python3 -m http.server -d _site 8000
```

> [!WARNING]
> Never publish a local build or `_site/`. Release images are built only by CI on a `v*` tag (`.github/workflows/firmware.yml`). See [docs/WEB_INSTALLER.md](docs/WEB_INSTALLER.md).

---

## Reference

<details>
<summary><b>Startup sequence</b></summary>

1. Initialise the display.
2. Initialise screenshot capture (SD plus the optional button).
3. Draw the splash screen.
4. Initialise the status LED (blue while connecting).
5. Mount LittleFS and load the config.
6. Apply brightness.
7. Connect Wi-Fi (LED green), then hold the IP address on screen for 4 s.
8. Sync time; on failure, fall back to the saved time.
9. Fetch the schedule, falling back to the cache. If the device boots inside a post-race window, results are fetched now rather than 30 minutes later.
10. Report whether Telegram is enabled (sends are stateless HTTPS; nothing to initialise).
11. Start the web server and OTA.
12. Turn the LED off and play the 4.2-second car-and-smoke intro with the project title, firmware version, creator and data credits, then enter normal rotation. The intro runs after all boot data loading; serial, time maintenance, screenshots and OTA keep running underneath it.

</details>

<details>
<summary><b>Main loop tasks</b></summary>

Every pass: Improv serial (`improvTick()`), ezTime `events()`, the BOOT button, the display state machine, the screenshot button and queue, and ElegantOTA. During the startup intro or the BOOT reset prompt the loop stops there, so network jobs wait.

| Task                                         | Interval                 |
| :------------------------------------------- | :----------------------- |
| Race and season notification checks          | 60 s                     |
| Web UI Telegram test/resend/confirmation     | Every pass when queued   |
| Post-race results polling                    | 30 min, in its window    |
| Off-season final results                     | 30 min until loaded      |
| Next year's calendar check                   | 6 h, once season is done |
| GP finished / post-race expiry re-parse      | Every pass               |
| Schedule re-parse after NTP recovers         | Once                     |
| Timezone / NTP change from the web UI        | Every pass when changed  |
| Schedule refresh                             | 24 h                     |
| Wi-Fi reconnect check, NTP resync on rejoin  | 30 s                     |
| Save time to LittleFS (after real NTP sync)  | 15 min                   |
| Brightness update                            | 10 s                     |

</details>

<details>
<summary><b>Data sources</b></summary>

| Data                | Source                                                                |
| :------------------ | :-------------------------------------------------------------------- |
| Schedule            | [sportstimes/f1](https://github.com/sportstimes/f1)                   |
| Results, standings  | [Jolpica F1 API](https://github.com/jolpica/jolpica-f1)               |

- Schedule URL: `https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/<year>.json`
- Results URL: `https://api.jolpi.ca/ergast/f1/<year>`

`<year>` is the active season, saved in `/config.json`. Once its last GP has run and the final results are in, the device checks for `<year + 1>.json` every 6 hours and switches to it when it's published.

</details>

<details>
<summary><b>HTTP API</b></summary>

Base URL: `http://f1.local/` or `http://<device-ip>/`. With the web login on, everything except the public routes needs username `admin` and the password (HTTP Digest). Full behaviour is in [FUNCTIONAL_SPEC.md](./FUNCTIONAL_SPEC.md#27-web-ui-and-http-api).

| Method | Path                       | Purpose                                   |
| :----- | :------------------------- | :---------------------------------------- |
| GET    | `/`                        | Web UI (public)                           |
| GET    | `/favicon.ico`             | Empty icon (public)                       |
| GET    | `/logo.raw`                | RGB565 F1 logo bytes (public)             |
| GET    | `/api/info`                | Firmware and time status (public)         |
| GET    | `/api/schedule`            | Current race sessions (public)            |
| GET    | `/api/races`               | Season rounds and years (public)          |
| GET    | `/api/admin`               | Sign-in probe for management tabs         |
| POST   | `/api/access`              | Web login on/off and password             |
| GET    | `/api/config`              | Current config                            |
| POST   | `/api/config`              | Set timezone, NTP, Telegram, brightness   |
| GET    | `/api/telegram/status`     | Configured, pending, last result          |
| POST   | `/api/telegram/test`       | Queue a verification message              |
| POST   | `/api/telegram/resend`     | Queue a resend of the last message        |
| GET    | `/api/status`              | Heap, uptime, network and diagnostics     |
| GET    | `/api/debug`               | Serial debug level                        |
| POST   | `/api/debug`               | Set debug level (0–4)                     |
| POST   | `/api/screenshot`          | Queue a TFT capture (SD or RAM)           |
| GET    | `/api/screenshot/status`   | Capture state for polling                 |
| GET    | `/api/screenshot/download` | `?file=<name>` (SD) or `?ram=1`           |
| GET    | `/update`                  | ElegantOTA firmware update page           |

</details>

<details>
<summary><b>Configuration storage</b></summary>

| LittleFS file        | Holds                                          |
| :------------------- | :--------------------------------------------- |
| `/config.json`       | User settings and notification state           |
| `/races.json`        | Cached schedule (offline fallback)             |
| `/lasttime.json`     | Last-known-good UTC time for failed NTP boots  |
| `/telegram_last.txt` | Last sent Telegram message, for Resend last    |
| `/results.json`      | Reserved; not used by the current firmware     |

`/config.json` keys:

| Key         | Meaning                                         |
| :---------- | :---------------------------------------------- |
| `tz`        | Timezone (default `Europe/London`)              |
| `ntp`       | NTP server (default `pool.ntp.org`)             |
| `bot`       | Telegram bot token                              |
| `chat`      | Telegram chat ID                                |
| `bright`    | Brightness 0–255, 0 = auto (default 128)        |
| `tgOn`      | Telegram on; derived from `bot` and `chat`      |
| `notRound`  | Round the notification bits belong to           |
| `notBits`   | Notifications already sent for that race        |
| `notGp`     | GP time (UTC) that owns `notBits`               |
| `resGp`     | GP time of the last results message sent        |
| `season`    | Active season (default `DEFAULT_SEASON`, 2027)  |
| `seasonEnd` | Year whose end-of-season summary was sent       |
| `calYear`   | Year whose calendar announcement was sent       |

Wi-Fi credentials and the web login (`f1-admin` namespace) live in NVS.

</details>

<details>
<summary><b>Screenshot capture</b></summary>

`include/screenshot_capture.h` captures the current 320×240 frame as a 24-bit BMP. With a MicroSD card it saves to `SCREENSHOT_DIR` (default `/shots`); without one it keeps the capture in RAM. Web and button triggers are queued and run from `loop()`.

Trigger it from **System / Diagnostics → Capture screenshot** (which polls until the capture finishes and then shows a download link), with `POST /api/screenshot`, or with an optional button on `PIN_SHOT_BTN` (active low, `INPUT_PULLUP`). Download with `GET /api/screenshot/download?file=<name>` from SD or `?ram=1` from RAM; `GET /api/screenshot/status` returns `{sd_ready, ram_ready, busy, lastPath, lastError}`.

Files are named `/shots/shot_YYYYMMDD_HHMMSS.bmp` in your timezone once time has synced, or `/shots/shot_unsynced_XXXXXX.bmp` before that.

Button wiring:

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

| Setting in `include/config.h` | Default |
| :---------------------------- | :------ |
| `PIN_SD_CS`                   | `5`     |
| `PIN_SHOT_BTN`                | `27`    |
| `SCREENSHOT_WEB_ENABLED`      | `1`     |
| `SCREENSHOT_BUTTON_ENABLED`   | `0`     |
| `SCREENSHOT_DEBOUNCE_MS`      | `250`   |
| `SCREENSHOT_DIR`              | `/shots`|

</details>

<details>
<summary><b>Logging and debug</b></summary>

Serial runs at 115200 baud. The debug level can be changed at runtime from the web UI or `POST /api/debug`: `0` off, `1` error, `2` warn, `3` info (default), `4` verbose. Log lines carry module prefixes such as `[Main]`, `[F1]`, `[Web]` and `[Telegram]`.

</details>

---

## Known limitations

- The web login is off by default. When on, it uses HTTP Digest over plain HTTP on the local network (no TLS). See [docs/ADMIN_ACCESS.md](docs/ADMIN_ACCESS.md).
- There's no dedicated "no schedule" screen if the first boot has neither network nor a cached schedule.
- Outbound HTTPS to GitHub, Jolpica and Telegram doesn't verify certificates (`setInsecure()`).
- Results aren't cached across reboots; they're fetched again on boot.

Open review findings and the plan to address them are in [docs/CODE_ANALYSIS.md](docs/CODE_ANALYSIS.md) and [docs/IMPLEMENTATION_PLAN.md](docs/IMPLEMENTATION_PLAN.md).

---

## Project structure

| Path                                      | Role                                       |
| :---------------------------------------- | :----------------------------------------- |
| `src/main.cpp`                            | Setup, loop and timers                     |
| `src/network/improv_setup.cpp`            | Improv serial provisioning glue            |
| `include/config.h`                        | Pins, timings, version, `DEFAULT_SEASON`   |
| `include/display_states.h`                | Phase detection and screen rotation        |
| `include/display_renderer.h`              | All TFT drawing                            |
| `include/race_animation.h`                | Live-session car and smoke                 |
| `include/f1_data.h`                       | Schedule and results fetch and parse       |
| `include/time_utils.h`                    | NTP, timezone, countdowns, time fallback   |
| `include/timezone_ntp_options.h`          | Timezone (POSIX) and NTP server lists      |
| `include/telegram_handler.h`              | Notification rules and sends               |
| `include/web_server.h`                    | Web UI, API and OTA                        |
| `include/admin_access.h`                  | Web login store and BOOT reset             |
| `include/admin_web_access.h`              | Request guard for every web route          |
| `include/config_manager.h`                | LittleFS config and caches                 |
| `include/wifi_setup.h`                    | WiFiManager captive portal                 |
| `include/screenshot_capture.h`            | SD/RAM BMP capture                         |
| `include/f1_logo.h`, `f1_race_car.h`      | RGB565 image assets                        |
| `lib/ImprovWiFi/`                         | Vendored Improv serial library             |
| `tests/`                                  | Host-side regression checks                |
| `tools/screens/`                          | Renders the TFT and web UI images          |
| `archive/`                                | Unused historical scaffolding              |

---

## Documentation

| Document                                              | What's in it                              |
| :---------------------------------------------------- | :---------------------------------------- |
| [FUNCTIONAL_SPEC.md](./FUNCTIONAL_SPEC.md)            | Detailed behaviour, API and failure modes |
| [TELEGRAM_SETUP.md](./TELEGRAM_SETUP.md)              | Bot setup and troubleshooting             |
| [SEASON_ROLLOVER.md](docs/SEASON_ROLLOVER.md)         | End of season and next-season switch      |
| [ADMIN_ACCESS.md](docs/ADMIN_ACCESS.md)               | Web login and recovery                    |
| [WEB_INSTALLER.md](docs/WEB_INSTALLER.md)             | Browser installer and release test record |
| [CODE_ANALYSIS.md](docs/CODE_ANALYSIS.md)             | Code review findings                      |
| [IMPLEMENTATION_PLAN.md](docs/IMPLEMENTATION_PLAN.md) | Phased plan for those findings            |
| [BASELINE.md](docs/BASELINE.md)                       | Build baseline and compatibility contract |
| [CHANGELOG.md](./CHANGELOG.md)                        | Change history                            |
| [CLAUDE.md](./CLAUDE.md), [AGENTS.md](./AGENTS.md)    | Notes for coding agents                   |

---

## Acknowledgements

- [witnessmenow/F1-Arduino-Notifications](https://github.com/witnessmenow/F1-Arduino-Notifications): the original idea and starting point.
- [sportstimes/f1](https://github.com/sportstimes/f1): the season schedule feed.
- [Jolpica F1 API](https://github.com/jolpica/jolpica-f1): race results and driver and constructor standings.
- [jnthas/Improv-WiFi-Library](https://github.com/jnthas/Improv-WiFi-Library): Improv serial provisioning, vendored in `lib/ImprovWiFi`.

---

## Licence

F1 CYD Notifications is open source under the [MIT License](LICENSE), © 2026 Anthony Clarke. You're free to use, change and share it, including commercially, as long as the copyright notice and licence text come with it.

The vendored Improv library in `lib/ImprovWiFi` keeps its own MIT licence ([`lib/ImprovWiFi/LICENSE`](lib/ImprovWiFi/LICENSE)). The PlatformIO libraries the build downloads are covered by their own licences.

This is an unofficial fan project and isn't associated with Formula 1 or any of its companies. F1, FORMULA 1 and the F1 logo are trademarks of Formula One Licensing B.V. The MIT licence covers this project's own code and documentation; it grants no rights to those marks or to the schedule and results data, which come from the sportstimes and Jolpica projects under their own terms.
