# Development Baseline and Compatibility Contract

## Build Recorded on 1 November 2026

The local baseline is `0.10.0-dev` on branch `dev`: commit `de4fc131efe62e1f8b925b4bd7605cbcf7da5735` plus the uncommitted startup title/credits animation changes. The saved startup patch leaves out an unrelated `.vscode/extensions.json` edit. This record predates parser hardening and the later reliability changes.

`/Users/ant/.platformio/penv/bin/platformio run -e cyd` passed with `espressif32@6.9.0`, `esp32dev` and the Arduino framework. The application uses 1,430,373 of 1,966,080 bytes (72.8%) and static RAM 55,092 of 327,680 bytes (16.8%). The application binary is 1,436,944 bytes. The user later supplied a setup-completion heap figure of 181,048 bytes; its provenance limits are under the hardware evidence below.

Resolved direct dependencies are TFT_eSPI `2.5.43`, ArduinoJson `7.4.2`, WiFiManager `2.0.17+sha.4131fe6`, ESPAsyncWebServer `3.10.0`, AsyncTCP `3.4.10`, ElegantOTA `3.1.7` and ezTime `0.8.3`. The vendored Improv WiFi Library reports `0.0.2`.

The framework libraries (WiFi, LittleFS, HTTPClient, WiFiClientSecure, SD, SPI and ESPmDNS) resolve as `2.0.0`. Tool packages are `framework-arduinoespressif32@3.20017.241212+sha.dcc1105b`, `tool-esptoolpy@1.40501.0` and `toolchain-xtensa-esp32@8.4.0+2021r2-patch5`. These are the versions seen in this checkout; dependency ranges are not pinned yet.

---

## Retained Local Artifacts

The ignored directory `.pio/baselines/0.10.0-dev-startup-2026-11-01/` holds `firmware.bin`, `firmware.elf`, `partitions.bin`, `startup-changes.patch` and `metadata.json`. Copy it somewhere safe before removing `.pio/`. The patch keeps the earlier startup work apart from later fixes without creating or rearranging commits.

The application image SHA-256 is:

```text
17c35a7ea2d03a458c77cede760860c22a147484260fcc1c6d35c8d4d95b0ace
```

This file is not a release artifact, and it has not yet been matched to a hardware-proven known-good image. A version or build label alone does not establish which binary is which. P0.4 stays open until a known-good application image and its hardware provenance are identified. Application OTA uses `firmware.bin`; never use a merged image for a settings-preserving update or rollback.

---

## Automated Baseline and Fixtures

`python3 tests/host/run_tests.py` passes under AddressSanitizer and UndefinedBehaviorSanitizer. Alongside the existing animation/startup tests, 17 JSON-driven phase/time cases cover standard and sprint sessions, countdown-week entry, GP entry/end, post-race expiry, consecutive-weekend inputs and a live GP crossing local midnight. Two cases reproduce the no-schedule and season-complete findings. They document current behavior; they do not certify it as correct.

`tests/fixtures/` also keeps malformed schedule inputs and current, minimal and legacy configuration formats, all with synthetic credentials and notification history. The host adapter supplies race ownership and fixed timezone offsets, so these fixtures do not yet cover production schedule parsing, configuration migration, NTP/DST behavior or cache failure handling. Those tests belong to the matching implementation phases.

`python3 tools/preview_race_animation.py` builds its preview from actual host-rendered strip pixels with approximate browser typography. It does not verify physical TFT colors or fonts.

---

## Migration Contract

Keep `PROJECT_NAME` as `F1_CYD_Notifications`: Improv and installer Update recognition depend on it. Keep `board_build.partitions = min_spiffs.csv`, including both application slots and the NVS and LittleFS boundaries. Plan and verify any future migration explicitly before changing either.

Wi-Fi credentials live in NVS; firmware settings and caches live in LittleFS. An application update must preserve both. Preserve timezone `tz`, NTP server `ntp`, brightness `bright` (including `0` for auto), Telegram token `bot`, chat ID `chat` and their enablement semantics. An empty web form value must not replace a saved credential unless an explicit clear action asks for it.

Preserve notification ownership and history: `notRound`, `notBits`, `notGp` and `resGp`. An older configuration without `notGp` keeps its notification bits when upgrading within the same round. A missing `resGp` uses the existing legacy migration sentinel, and the `NOTIFY_RESULT` bit must be interpreted before any new-round reset. Only a later GP may reset race reminder ownership. A saved fallback clock must not trigger notification migration or delivery before a genuine NTP sync.

Keep `/config.json`, `/races.json`, `/lasttime.json` and `/telegram_last.txt` across updates. The `/results.json` helpers currently have no active callers. New fields need compatible defaults, and any change that older firmware cannot read needs an explicit recovery strategy. A retained application image does not by itself prove that rollback stays backward-compatible after a future data-format migration.

---

## Hardware Evidence – User Report on 1 November 2026

The user reports the PCB marking `ESP32-2432S028` with no visible revision, so the PCB revision is recorded as unknown. The diagnostics UI's `ESP32-2432S028R (CYD 2.8″)` label is a firmware constant, not a detected PCB revision, and the ESP32 silicon revision is a separate value.

The user's diagnostics screenshot shows firmware `v0.10.0-dev` with build label `Nov 1 2026 11:01:20` (recorded as displayed; its timezone is unspecified), running from `app0`. It reports Arduino `2.0.17` / IDF `v4.4.7-dirty`, an ESP32-D0WD-V3 revision 3 with two cores at 240 MHz, and 4 MB flash. The screenshot cannot show whether the running binary contains the parser hardening or matches the retained SHA-256.

At a displayed uptime of three minutes after a power-on reset, the UI showed 173 KB free heap, 120 KB minimum free heap and a 108 KB largest free block. These are rounded UI values from a runtime observation, not free heap at the end of `setup()`. LittleFS showed 28 KB of 128 KB used, the SD card was ready, NTP had synced three minutes earlier through `pool.ntp.org`, and the timezone was `Australia/Sydney`.

A later serial log from the user shows `[Main] Setup complete` followed by `[Main] Free heap: 181048 bytes`, so 181,048 bytes is recorded as free heap at setup completion. The log carries no build timestamp or image hash, so its exact binary identity is unconfirmed. The agent uploaded no firmware during this baseline work. The screenshot's network identifiers are not needed here.

The user's first, broad response to the startup/live animation checklist reported working text placement, smoothness, automatic advancement and normal rotation, with dark colors. A later, specific report replaced the touch part of that: touch does not work, and the user asked for it to be removed. P0.3 records the automatic behavior as working with these limitations. It is user-reported hardware evidence, not an agent-run device test.

The first palette change used silver-blue bodywork, which the user still saw as grey. The current local asset uses bright red bodywork, deep red shadows, yellow detailing and bright wheel/helmet details, keeping the 100 × 40 source size and black-background mask. Touch initialization, calibration, polling, manual advancement, the startup skip prompt and the touch build flags are gone; startup and live-session passes complete automatically. The current local build uses 1,428,693 application bytes and 55,068 static RAM bytes, and TFT_eSPI prints the expected touch-unavailable warning. The red colors and touch-free operation still need confirming on the CYD after an authorized upload.

---

## Hardware Evidence Still Required

Recheck the red car palette and automatic startup/rotation on the CYD. The dedicated session-boundary and redraw-restart checks are still pending. P0.1 is complete with the reported 181,048-byte setup heap. P0.4 stays open until a retained application image is matched to the working hardware. P0.3 records the user's automatic-animation observations and the color/touch limitations; it does not certify the new local changes or close later hardware qualification tasks.
