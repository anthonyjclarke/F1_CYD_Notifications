# F1 CYD Notifications – Code Analysis

## Scope and Assessment

The first review was on 1 November 2026 against the local `0.10.0-dev` working tree. It covered the first-party firmware, embedded web UI, vendored Improv source, configuration, asset generation, build and release integration, and the operational docs. Generated binaries and third-party PlatformIO libraries weren't audited exhaustively. No live schedule API, Telegram account, device firmware or deployment was changed.

A second read-only review on 18 December 2026 covered `0.11.0` on `dev` (every file in `include/`, `src/` and `src/network/`). Its new findings are in [Review of 18 December 2026](#review-of-18-december-2026); the earlier findings below were rechecked and are still open unless marked otherwise. All three host suites (`tests/host`, `tests/admin`, `tests/improv`) passed on that date. The top three findings were fixed the same day on `dev`; the firmware builds (1,453,269 application bytes, 73.9%; 55,604 static RAM bytes) and the host suites still pass, but the fixes haven't been checked on hardware.

The firmware has clear feature boundaries, fixed-size race storage, useful debug logging and careful notification and result ownership. Its main structural constraint is that implementation and global state mostly live in headers. The scheduler uses `millis()` timers, but several jobs do synchronous network or filesystem work once they start, so responsiveness depends on those calls finishing quickly.

The most urgent open finding is that local management access is unauthenticated by default. HTTPS trust, schedule validation and cache integrity, and shared-buffer synchronization follow. These are source-level observations, not claims of exploitation or a complete security audit.

[Implementation Plan](IMPLEMENTATION_PLAN.md) maps every finding to tasks, dependencies, acceptance checks and release milestones, and keeps completed work apart from outstanding hardware acceptance. The local build and migration contract are in [Baseline](BASELINE.md).

---

## Review of 18 December 2026

Ranked most severe first. "Confirmed" means the failure path was traced in the code; "plausible" means the race or condition is real but its timing window wasn't demonstrated.

### High – A bad download overwrites the good schedule cache (confirmed; fixed on `dev`)

**Fixed 18 December 2026:** `fetchSchedule()` now parses first and caches only a schedule that parsed; a rejected download logs `Downloaded schedule rejected - keeping the cached copy` and leaves both memory and `/races.json` alone. This stops truncated or non-JSON responses. Fuller validation of dates and fields (P3.1) is still open. Original finding:

`fetchSchedule()` in `include/f1_data.h` calls `cacheSchedule(json)` before `parseSchedule(json)`. An HTTP 200 with a truncated or malformed body replaces a valid `/races.json`. On the next boot without GitHub there's no usable schedule, and the empty race shows as race week (the known no-schedule finding below). `fetchNextSeasonSchedule()` already parses before caching; `fetchSchedule()` should do the same. This is the same root cause as the earlier "Schedule cache is replaced before validation" finding, now confirmed as the most likely real-world trigger.

### High – `resyncNTP()` does nothing and cancels the pending retry (confirmed; fixed on `dev`)

**Fixed 18 December 2026:** `resyncNTP()` now calls ezTime's `updateNTP()`, which queries straight away (blocking up to `NTP_TIMEOUT`, 1.5 s, like any ezTime sync) and re-schedules itself: the hourly interval on success, a 20 s retry on failure. Needs a Wi-Fi drop test on the CYD. Original finding:

`resyncNTP()` in `include/time_utils.h` calls `setInterval(1)`, `events()`, then `setInterval(3600)`. In ezTime 0.8.3, `setInterval()` deletes the pending `updateNTP` event and schedules a new one `seconds` ahead, so the immediate `events()` finds nothing due and the second call pushes the next sync an hour out. On a device that booted on the saved fallback clock, ezTime would otherwise retry every 20 s; a Wi-Fi drop and reconnect delays the real sync by up to an hour. Until then Telegram stays muted (`ntpHasSynced()` is false) and the schedule runs on the stale clock, which can miss a pre-session reminder. Calling ezTime's `updateNTP()` directly would trigger the query.

### High – A failed refresh at post-race expiry leaves the finished race current (confirmed; fixed on `dev`)

**Fixed 18 December 2026:** when the refresh fails, `checkPostRaceExpiry()` now re-parses the cached schedule, which re-picks the current race from the clock, and redraws either way. The negative-day clamp in `daysUntilLocalDate()` is still open (see "Absent schedules can look like race week"). Original finding:

When the post-race window ends, `checkPostRaceExpiry()` in `src/main.cpp` calls `fetchSchedule()`; on failure nothing re-reads the cache, and `wasInPostRace` is already cleared. Race N stays in `races[1]` for up to 24 hours (the next refresh) or for as long as the device is offline. `daysUntilLocalDate()` clamps negative day counts to 0, so `determinePhase()` shows race N as race week, with a countdown pointing at race N+1's GP. Fall back to `loadScheduleFromCache()` on failure, as `checkNtpRecovery()` does.

### Medium – A changed GP time breaks notification ownership (confirmed, rare trigger)

Sent notifications are tied to the exact GP time (`notGp`) in `include/telegram_handler.h`. If the feed moves race N's GP earlier, the `race.gpTimeUtc < notifiedGpUtc` check returns early and that round's remaining reminders and results message are never sent. If it moves later, the sent bits reset and the race-week message goes out again.

### Medium – In-season standings can be a round old (plausible)

`fetchPostRaceDataWithStatus()` in `src/main.cpp` calls the standings fetches without `expectRound`, although the comment in `include/f1_data.h` notes that standings can lag the race result. If they lag, the previous round's standings are marked ready and shown for the whole post-race window. Separately, the standings screens draw whatever is in memory even when `hasResultsFor()` is false, so a partial fetch failure can show mixed data.

### Medium – Web security gaps beyond the login default

- **DNS rebinding passes the origin guard (confirmed).** `include/admin_web_access.h` builds `ownOrigin` from the request's `Host` header, so a rebinding page counts as same-origin. With login off it can read `/api/config` (including the bot token) and run OTA.
- **Login can be turned on with the published default.** In `include/web_server.h`, enabling login with an empty password field keeps `Password`, which then also becomes the setup hotspot key.
- **Weak authentication in the installed web server.** ESPAsyncWebServer 3.10.0's `authenticate()` also accepts Basic over plain HTTP, and checks Digest without validating the nonce, so a captured login can be replayed.
- **Feed text goes into `innerHTML` unescaped.** Several places in the embedded page insert sportstimes or Jolpica strings directly. Malicious feed data would run as same-origin script, which also passes the guard.

### Medium – More shared state between AsyncTCP and `loop()` (plausible)

This extends the shared-state finding below:

- `POST /api/config` copies new token and chat strings into `appConfig` while `loop()` may be building a Telegram request or running `saveConfig()`; both write `/config.json`.
- `/api/info` and `/api/status` call `myTZ.tzTime()`, which reads ezTime's `_posix` String, while `applyTimeConfigChange()` → `setPosix()` can reassign it: a possible use-after-free right after a timezone change.
- Handlers read `races[]` and `seasonRaces` while `parseSchedule()` rewrites them (cosmetic, torn JSON).

### Low – The web page is copied into the heap on every load (confirmed)

`GET /` calls `request->send(200, "text/html", INDEX_HTML)`. With the installed ESPAsyncWebServer 3.10.0 that `const char*` path builds an `AsyncBasicResponse` that copies the 39.8 KB page into a String, competing with TLS buffers on a board without PSRAM. Sending `(const uint8_t*)INDEX_HTML` with its length uses the flash-backed response instead.

### Low – Input limits and small edge cases

- `bright=300` from the web form wraps to 44; there's no range check.
- `chatId[16]` silently truncates `@channel` names.
- `SeasonRace.location[16]` truncates "Spa-Francorchamps".
- A signed/unsigned comparison lets a negative saved time pass the `MIN_PLAUSIBLE_EPOCH` check.
- `checkWiFiReconnect()` calls `WiFi.reconnect()` only once per drop.
- Not verified: with `WIFI_TIMEOUT_SEC 0`, the setup portal may stay up indefinitely if the router comes back after the ESP32 has opened it.

### Dead code and stale comments

- Never called: `cacheResults()`, `loadCachedResults()` and `RESULTS_CACHE_FILE`; `isMonday()`, `daysSince()`, `getCountdown()`, `drawCenteredText()`.
- The `tgOn` config key is written but never read (it's derived from `bot` and `chat` on load).
- The RAM screenshot path is effectively unreachable: `requestScreenshotToRam()` needs about 261 KB of free heap, which a CYD without PSRAM doesn't have. If it ever ran, the lifetime race below would apply.
- `currentRaceIdx` is always 1.
- The comment in `resyncNTP()` describes behaviour it doesn't have; a comment in `include/display_states.h` (around line 53) contradicts its code.
- `debugLevel` is `static` in `debug.h`, so `/api/debug` doesn't change logging in `src/network/improv_setup.cpp`.

### Checked and found sound

URL and `snprintf` buffer sizes, `http.end()` on every path, `millis()` rollover, ArduinoJson 7 sizing, back-to-back race advancement (never before the GP has finished), the season rollover order (final results and summary before switching, with the 3-day fallback), `hasResultsFor()` ownership, the config upgrade path, the BOOT reset and the Improv parser. Nothing sends network traffic from an AsyncTCP handler; Telegram and screenshots are queued for `loop()`.

---

## Display Changes Completed

### Live-session animation

The static 100 × 40 car is now sampled at 70 × 28 pixels. It accelerates left to right, leaving six expanding grey smoke puffs. Each visit plays one 4.2-second pass, including time for the smoke to clear, then advances to event details. Screen advancement is automatic; touch input has since been removed at the user's request. The animation plays again on the next visit while the session is still live.

`include/race_animation.h` renders a narrow strip at up to 25 frames per second with a 640-byte scanline buffer. It allocates no heap and adds no delays. Each composed scanline overwrites the old pixels directly. Real SPI tearing, colour fidelity and frame rate still need checking on hardware.

### Timing and transition corrections

`determinePhase()` used to enter post-race at GP start, which hid the live GP countdown. Phase selection, web schedule classification, post-race expiry tracking and parse diagnostics now use the nominal GP finish for entry. Expiry is still measured as three days from GP start.

Running sessions are checked independently of their local start date, so they stay live across midnight. Screen and phase changes also clear partial-redraw state and cancel the animation, so a digit-only redraw or a late animation completion can't affect the next screen.

---

## Hardening Completed

### Improv serial parser bounds

The parser limits incoming RPC payloads to 118 bytes so the header, payload and checksum fit its 128-byte buffer. Minimum RPC size and every nested credential offset and length are checked before anything is read or a string is built. Unsupported extra parameters, bad checksums and credentials the C-string callbacks can't represent are rejected. Optional callback pointers start null. Partial frames expire after a one-second service gap; header resynchronization and both installer reply patches are kept.

`python3 tests/improv/run_tests.py` passes against the production library with fatal AddressSanitizer and UndefinedBehaviorSanitizer checks. It covers all 256 outer length values, 65,536 nested credential-length combinations, maximum valid credentials, truncation and expiry, checksum rejection, recovery, consecutive installer requests and millisecond rollover. `tests/improv/README.md` describes the continuous-stream truncation limitation and the exact scope. ESP32 UART, browser Web Serial and real provisioning still need device checks; the blocking connection and scan behaviour remains Phase 4 work.

### Touch input retired

The user reported that touch didn't work and asked for it to be removed. Touch initialization and calibration, polling, manual screen advancement, the startup skip prompt and the touch build flags are gone. That retires the held-touch finding by removing the input path rather than claiming calibrated, debounced touch support. Startup completion and normal rotation stay automatic and pass the host display regressions.

---

## Outstanding Findings (1 November 2026, rechecked)

### High – Management access is open by default

By the user's decision in 0.11.0 the web login is optional and off by default, with default password `Password`. Until someone turns it on in Settings, anyone on the LAN can change settings, read the Telegram token and upload firmware. When it's on, the header-time guard and ElegantOTA's native authentication apply HTTP Digest; the origin/CSRF and body-size checks apply either way. Host tests cover the store, BOOT reset and guard; browser sign-in, the hotspot password and physical recovery still need device checks. See [ADMIN_ACCESS.md](ADMIN_ACCESS.md), and the December web security findings above.

`GET /api/config` still returns the Telegram token (to anyone, while login is off). P1.3 needs to remove that read, keep a saved token when the replacement field is blank, add an explicit clear and validate fields. The early request guard already rejects mismatched origins and unsupported or oversized bodies. Shared configuration and filesystem ownership remain Phase 2 work. HTTP authentication doesn't encrypt browser traffic, and outbound HTTPS verification is a separate finding below.

### Medium – HTTPS peer verification is disabled

Device requests in `include/f1_data.h` and `include/telegram_handler.h` use `WiFiClientSecure::setInsecure()`. The connection is encrypted, but nothing establishes that the peer is the real schedule, results or Telegram service. An intercepting peer could supply false data or receive the bot token. Use a maintained trust store or root certificates, with a strategy for time and bootstrap.

### Medium – Schedule cache is replaced before validation

`fetchSchedule()` in `include/f1_data.h` writes a successful HTTP response to `/races.json` before calling `parseSchedule()`, so a malformed HTTP 200 can overwrite a good offline cache (confirmed again in December, above). Parsing checks the JSON array but doesn't fully validate session timestamps: `parseISO8601()` checks the length and then uses `atoi()`, and `addSession()` accepts a zero or invalid epoch. Missing GP fields or malformed dates can therefore produce an invalid race anchor or display.

Parse and validate the schema, calendar fields and session ordering into temporary race data, then commit memory and cache together only on success. Keep the last valid cache if the download or validation fails.

### Medium – Synchronous tasks can pause the animation and installer

`checkNotifications()`, `handleTelegramRequests()`, `checkResultsPolling()` and `checkScheduleRefresh()` in `src/main.cpp` run synchronous HTTPS requests. Results fetches are sequential with a ten-second timeout each, and the schedule timeout is fifteen seconds. Improv Wi-Fi connection attempts can also block for fifteen seconds. During those calls the main loop can't service the animation or serial requests.

The animation itself is cooperative and resumes from elapsed time, so a stall can drop frames or finish the pass the moment control returns. Move slow jobs into bounded steps or a worker and queue if uninterrupted animation or serial responsiveness matters. HTTP/socket behaviour and watchdog handling need device tests.

### Medium – Screenshot buffer and shared state lack lifetime protection

`captureScreenshotToRam()` in `include/screenshot_capture.h` frees the previous screenshot while the asynchronous download filler in `include/web_server.h` takes and copies the global buffer. A recapture during a download can race with that copy and touch freed memory (in practice the RAM path rarely runs; see the December dead-code notes). Request counters and configuration structures are also shared between AsyncTCP and the main loop with no consistent lock or snapshot policy; `volatile` doesn't make those compound operations safe.

Let a download own an immutable snapshot until it completes, reject recapture while a buffer is in use, or synchronize buffer replacement with its readers. Apply the same explicit ownership to configuration and queues.

### Medium – Absent schedules can look like race week

The season-complete part was resolved in 0.10.0: `offSeasonYear()` in `include/f1_data.h` takes priority in `determinePhase()` once the final GP has run, selecting `STATE_SEASON_CHAMPIONS` or `STATE_SEASON_NEXT`, and the next season replaces it when its calendar is published. The `season-expiry` fixture now expects `STATE_SEASON_NEXT`.

Still open: `daysUntilLocalDate()` in `include/time_utils.h` clamps past dates to zero, and a boot with no schedule has no durable no-data state. A temporary status message is later replaced by normal rendering of empty race data. Add an explicit valid-schedule state, and use a signed date difference where phase selection needs to tell past from future. The December post-race-expiry finding is another path into the same clamp.

### Medium – Persistence failures are often reported as success

`saveConfig()` truncates `/config.json` in place, and most callers ignore its return value. `POST /api/config` returns `ok: true` even when saving failed. Notification state is marked in memory after a successful send, so a failed save can allow a duplicate after reboot. Schedule and saved-time writes have similar interruption risks.

Use a checked temporary write and rename for critical files, report failures to the caller and UI, and keep the previous valid file. Don't automatically retry an ambiguous Telegram transport failure as if delivery were known to have failed.

### Low – Web schedule status goes stale without a refresh

The embedded UI polls `/api/status` and updates the countdown text, but only fetches schedule, races and standings at page load or on Refresh, so it can keep showing an old race after the firmware moves on. The browser also marks a session as past at its start, and may show every session as done during the GP, while the TFT uses a nominal live-session window. Poll for schedule changes or reload the relevant data periodically, and apply session durations consistently if live browser status is wanted.

### Low – Fractional standings points are truncated

`StandingEntry::points` is a `uint16_t`, and both device standings fetchers cast the API's floating-point points to it. Fractional points are lost on the TFT, while the browser shows the API value. Store a representation that keeps fractions and format it deliberately.

### Low – Tooling and documentation drift

The car generator is portable: `tools/generate_f1_car.py` derives its paths from `__file__`, the README documents the optional Pillow dependency, and a run from a temporary checkout path reproduces the header and previews. Normal builds use the checked-in header without running the generator.

The documentation was reconciled with 0.11.0 on 18 December 2026 (README, functional spec, Telegram guide, agent notes and `docs/`). Still open: dependency ranges and the shared workflow's `@main` reference mean a later build can resolve different code. Keep released and working behaviour clearly separated, and consider pinning the release tooling to immutable references.

---

## Validation and Limits

The parser-hardening build, `pio run -e cyd`, succeeds with the installed toolchain. It resolves TFT_eSPI `2.5.43`, ArduinoJson `7.4.2`, WiFiManager `2.0.17+sha.4131fe6`, ESPAsyncWebServer `3.10.0`, AsyncTCP `3.4.10`, ElegantOTA `3.1.7` and ezTime `0.8.3`. Application usage is 1,430,393 bytes and static RAM is 55,092 bytes. This is a local development build, not a published release. The retained pre-hardening image and the dependency and toolchain details are in [BASELINE.md](BASELINE.md).

`python3 tools/preview_race_animation.py` produces a replayable browser preview and a static contact sheet from pixels exported by the host renderer. The contact sheet was inspected for the smaller car, the smoke trail, clipping and road alignment; the browser typography is approximate.

`python3 tests/host/run_tests.py` passes with AddressSanitizer and UndefinedBehaviorSanitizer. It runs the real display and time headers with a deterministic clock and hardware/network stubs: GP entry and end, a session crossing local midnight, countdown and full redraws, exact animation completion, phase cancellation, normal timed rotation, live entry near a rotation deadline, clipping, smoke and car composition, pixel cleanup, frame cadence, byte-swap restoration and 32-bit millisecond rollover.

The user reports working automatic startup and live animation, smoothness, text placement and rotation, but later clarified that touch didn't work and the colours still looked grey. Touch is now removed at their request, and the local car is bright red with yellow detailing; both changes need physical confirmation. Their serial log shows 181,048 bytes free heap just after setup, though the exact image identity is unconfirmed. Dedicated session-boundary tests, live network concurrency, notifications and OTA remain unverified. No firmware was flashed by the agent. Apart from changes explicitly described as completed, the findings above are review recommendations.

---

## Optional Visual Directions

A short stationary burnout before the launch would make it more noticeable. A chequered-flag wipe could bridge the exit to event details. A setting for animation speed, or to turn the effect off, would let users choose between motion and a quieter display. The current implementation uses the bright red and yellow livery from the user's hardware feedback and one pass per live-countdown visit.
