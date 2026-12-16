# F1 CYD Notifications – Code Analysis

## Scope and Assessment

Reviewed on 1 November 2026 against the local `0.10.0-dev` working tree. The review covered first-party firmware, embedded web UI, vendored Improv source, configuration, asset generation, build/release integration and operational documentation. Generated binaries and third-party PlatformIO libraries were not exhaustively audited. No live schedule API, Telegram account, device firmware or deployment was changed.

The firmware has clear feature boundaries, fixed-size race storage, useful debug logging and careful notification/result ownership. Its main structural constraint is that implementation and global state largely live in headers. The scheduler uses `millis()` timers, but several jobs execute synchronous network/filesystem work once selected. Responsiveness therefore depends on those operations finishing quickly.

The most urgent remaining finding is unauthenticated local management access. HTTPS trust, schedule validation/cache integrity and shared-buffer synchronization follow. Serial parser bounds checks now have a source fix and sanitizer-backed regression evidence, described below. These are source-level observations; they are not claims of exploitation or a complete security audit.

The phased roadmap in [Implementation Plan](IMPLEMENTATION_PLAN.md) maps every finding to implementation tasks, dependencies, acceptance checks and release milestones, and records completed work separately from outstanding hardware acceptance. The local build and migration contract are recorded in [Baseline](BASELINE.md).

---

## Display Changes Completed

### Live-session animation

The static 100 × 40 car is now sampled at 70 × 28 pixels, accelerates left to right and leaves six expanding gray smoke puffs. Each visit plays one 4.2-second pass, including time for the smoke to leave, then advances to event details. Screen advancement is automatic; touch input has since been removed at the user's request. The animation repeats on the next visit while the session remains active.

`include/race_animation.h` renders a narrow strip at up to 25 frames per second with a 640-byte scanline buffer. It does not allocate heap memory or add delays. Each composed scanline replaces the old pixels directly. Actual SPI tearing, color fidelity and frame rate still require hardware verification.

### Timing and transition corrections

`determinePhase()` previously entered post-race at GP start, hiding the live GP countdown. Display phase selection, web schedule classification, post-race expiry tracking and parse diagnostics now use the nominal GP finish for entry. The existing three-day expiry remains measured from GP start.

Running sessions are checked independently of their local start date so they remain live across midnight. Screen and phase changes also clear partial-redraw state and cancel animation, preventing a digit-only redraw or a delayed animation completion from affecting the next screen.

---

## Hardening Completed

### Improv serial parser bounds

The parser now limits incoming RPC payloads to 118 bytes so the header, payload and checksum fit its 128-byte buffer. Minimum RPC size and all nested credential offsets/lengths are checked before reading or constructing strings. Unsupported extra parameters, invalid checksums and credentials that cannot be represented by the C-string callbacks are rejected. Optional callback pointers start null. Partial frames expire after a one-second service gap; header resynchronization and both installer reply patches are retained.

`python3 tests/improv/run_tests.py` passes against the production library with fatal AddressSanitizer and UndefinedBehaviorSanitizer checks. Coverage includes all 256 outer length values, 65,536 nested credential-length combinations, maximum valid credentials, truncation/expiry, checksum rejection, recovery, consecutive installer requests and millisecond rollover. See `tests/improv/README.md` for the continuous-stream truncation limitation and exact test scope. ESP32 UART, browser Web Serial and actual provisioning still need device regression checks; the existing blocking connection/scan behavior remains Phase 4 work.

---

### Touch input retired

The user reports nonfunctional touch and explicitly requests its removal. Touch initialization/calibration, polling, manual screen advancement, the startup skip prompt and touch build flags are removed. The held-touch finding is retired by removing the input path, rather than claiming calibrated/debounced touch support. Startup completion and normal rotation remain automatic and pass the host display regressions.

---

## Outstanding Findings

### High – Management access changes await hardware qualification

P1.2 now implements per-device administrator credentials, header-time protection of management routes and uploads, ElegantOTA native authentication and a password-protected setup AP. Public schedule viewing uses a minimal status endpoint rather than diagnostics. BOOT reveal/reset and screenshot suppression keep credential setup/recovery local. Host tests cover the credential, button and early-guard policy, but native browser/Digest, provisioning, OTA, capture blocking and physical recovery still require device qualification. This finding remains open pending that acceptance; see `docs/ADMIN_ACCESS.md`.

`GET /api/config` still returns the Telegram token to authenticated administrators. P1.3 must remove that read, preserve a saved token on blank replacement, add explicit clear and validate fields. The early request guard already rejects mismatched origins and unsupported/oversized bodies. Shared configuration/filesystem ownership remains Phase 2 work. HTTP authentication does not encrypt browser traffic; outbound HTTPS verification is a separate remaining finding below.

### Medium – HTTPS peer verification is disabled

Device requests in `include/f1_data.h` and `include/telegram_handler.h` use `WiFiClientSecure::setInsecure()`. HTTPS encrypts the connection but does not establish that the peer is the intended schedule/results/Telegram service. An intercepting peer could supply false data or receive the bot token. Use an appropriate maintained trust store or root certificates with a time/bootstrap strategy.

### Medium – Schedule cache is replaced before validation

`fetchSchedule()` in `include/f1_data.h` writes a successful HTTP response to `/races.json` before calling `parseSchedule()`. A malformed HTTP 200 response can overwrite a good offline cache. Parsing verifies the JSON array but does not fully validate session timestamps: `parseISO8601()` checks length and then uses `atoi()`, and `addSession()` accepts a zero/invalid parsed epoch. Missing GP fields or malformed dates can therefore produce an invalid race anchor or display.

Validate schema, calendar fields and required session ordering into temporary race data, then commit memory and cache atomically after success. Keep the last valid cache if download or validation fails.

### Medium – Synchronous tasks can pause the animation and installer

`checkNotifications()`, `handleTelegramRequests()`, `checkResultsPolling()` and `checkScheduleRefresh()` run synchronous HTTPS requests from `src/main.cpp`. Results fetches are sequential, with a ten-second timeout for each request, and the schedule timeout is fifteen seconds. Improv Wi-Fi connection attempts can also block for fifteen seconds. These calls prevent the main loop from servicing animation and serial requests during that time.

The new animation itself is cooperative and resumes from elapsed time, so a stall can skip frames or finish the pass immediately when control returns. Move slow jobs to bounded steps or an appropriate worker/queue design if uninterrupted animation or serial responsiveness is required. HTTP/socket behavior and watchdog handling need device tests.

### Medium – Screenshot buffer and shared state lack lifetime protection

`captureScreenshotToRam()` in `include/screenshot_capture.h` frees the previous screenshot while the asynchronous download filler in `include/web_server.h` obtains and copies the global buffer. A recapture overlapping a download can race with that copy, potentially accessing freed memory. Request counters and configuration structures are also shared across AsyncTCP and the main loop without a consistent lock/snapshot policy; `volatile` does not make those compound operations safe.

Give downloads ownership of an immutable snapshot until completion, reject recapture while a buffer is in use, or synchronize buffer replacement and readers. Apply a similar explicit ownership policy to configuration and queues.

### Medium – Absent schedules can look like race week

The season-complete part of this finding is resolved in 0.10.0. `offSeasonYear()` in `include/f1_data.h` takes priority in `determinePhase()` once the final GP has run, selecting `STATE_SEASON_CHAMPIONS` / `STATE_SEASON_NEXT`. The next season replaces it when its calendar is published. The `season-expiry` fixture now expects `STATE_SEASON_NEXT`.

Still open: `daysUntilLocalDate()` in `include/time_utils.h` clamps past dates to zero, and a boot with no schedule lacks a durable no-data display state. A temporary status message is later replaced by normal rendering of empty race data. Add an explicit valid-schedule state, and use a signed date delta where phase selection needs to distinguish past from future.

### Medium – Persistence failures are often reported as success

`saveConfig()` truncates `/config.json` in place, and most callers ignore its return value. `POST /api/config` returns `ok: true` even if saving failed. Notification state is marked in memory after a successful send, but a failed save can allow a duplicate after reboot. Schedule and saved-time writes have similar interruption risks.

Use a checked temporary write and rename for critical files, report failures to the caller/UI, and retain the prior valid file. Do not automatically retry an ambiguous Telegram transport failure as though delivery were known to have failed.

### Low – Web schedule status becomes stale without refresh

The embedded UI polls `/api/status` and updates countdown text, but fetches schedule/races/standings only at page load or explicit Refresh. It can retain an old race across automatic firmware schedule changes. The browser also classifies a session as past at its start and may show all sessions as done during the GP, even though the TFT uses a nominal live-session window. Poll schedule ownership changes or periodically reload relevant data, and apply session durations consistently if live browser status is desired.

### Low – Fractional standings points are truncated

`StandingEntry::points` is `uint16_t`, and both device standings fetchers cast API floating-point points to that type. Fractional points would be lost on the TFT, while the browser displays the original API value. Store a representation that preserves fractional values and format it deliberately.

### Low – Tooling and documentation drift

The car generator's portability issue is resolved: `tools/generate_f1_car.py` derives paths from `__file__`, and the README documents optional Pillow use. A temporary checkout-path run reproduces the header and previews. Normal firmware builds use the checked-in header without running the generator. The remaining documentation and dependency/workflow drift below is still open.

`CLAUDE.md`, `README.md` and portions of `FUNCTIONAL_SPEC.md` describe older versions or removed behavior, including bot initialization, the unused results cache and an old upcoming-only calendar model. Dependency ranges and the shared workflow's `@main` reference also mean a later build can resolve different code. Keep released versus working behavior explicit and consider immutable release tooling references.

---

## Validation and Limits

The parser-hardening build, `pio run -e cyd`, succeeds with the installed toolchain. It resolves TFT_eSPI `2.5.43`, ArduinoJson `7.4.2`, WiFiManager `2.0.17+sha.4131fe6`, ESPAsyncWebServer `3.10.0`, AsyncTCP `3.4.10`, ElegantOTA `3.1.7` and ezTime `0.8.3`. Application usage is 1,430,393 bytes; static RAM is 55,092 bytes. This is a local development build, not a published release. The retained pre-hardening image and dependency/toolchain details are recorded in `docs/BASELINE.md`.

`python3 tools/preview_race_animation.py` produces a replayable browser preview and a static contact sheet using pixels exported by the host renderer. The contact sheet was visually inspected for the smaller car, smoke trail, clipping and road alignment; browser typography is an approximation.

`python3 tests/host/run_tests.py` passes with AddressSanitizer and UndefinedBehaviorSanitizer. It exercises actual display/time headers with deterministic clock and hardware/network stubs: GP entry/end, a session crossing local midnight, countdown and full redraws, exact animation completion, phase cancellation, ordinary timed rotation, live entry near a rotation deadline, clipping, smoke/car composition, pixel cleanup, frame cadence, byte-swap restoration and 32-bit millisecond rollover.

The user reports working automatic startup/live animation, smoothness, text placement and rotation, but later clarifies that touch is nonfunctional and colors still appear grey. Touch is now removed at their request, and the local car is bright red with yellow detailing. These changes need physical confirmation. Their serial log supplies 181,048 bytes free heap immediately after setup; exact image identity is unconfirmed. Dedicated session-boundary tests, live network concurrency, notifications and OTA remain unverified. No firmware was flashed by the agent. The outstanding findings above remain review recommendations except for changes explicitly described as completed.

---

## Optional Visual Directions

A short stationary burnout before acceleration would make the launch more noticeable. A checkered-flag wipe could bridge the exit to event details. A setting for animation speed or enabling/disabling the effect would let users choose between motion and a quieter display. The current implementation uses bright red/yellow livery after user hardware feedback and one pass per live-countdown visit.
