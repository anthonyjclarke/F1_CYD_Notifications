# F1 CYD Notifications – Phased Implementation Plan

## Objective and Current Position

Address the findings in `docs/CODE_ANALYSIS.md` in small, independently reviewable changes that keep installed settings and notification history and improve the live-session experience.

The working tree implements the smaller car, smoke trail, automatic screen advancement, startup title/credits intro, GP phase correction and midnight-session detection. Firmware compilation and host display tests pass. After the user's hardware report (P0.3), the car is now red and touch input is removed; both changes await device confirmation. Evidence is recorded under each phase. An unchecked task may have local work done while its hardware acceptance is pending.

Work through the phases in order, 0 to 7; Phase 6 is optional and can be left out of a reliability release. Hardware checks happen throughout, and Phase 7 gathers release evidence rather than deferring validation to the end.

This is a roadmap. It does not authorize flashing, sending test messages, changing connected services or publishing releases.

---

## Phase 0 – Establish the Baseline and Compatibility Contract

**Priority:** prerequisite. **Effort:** small. **Dependency:** none.

### Work

- [x] P0.1 – Record the working firmware version, resolved dependencies, application size, static RAM and hardware boot heap. Keep the existing animation changes separate from later fixes in the review history.
- [x] P0.2 – Create deterministic fixtures for standard and sprint weekends, consecutive race weekends, a midnight session, no schedule, a malformed schedule, season completion and older configuration formats, using synthetic credentials and notification history.
- [x] P0.3 – Validate the current animation on a CYD: car size, smoke placement, colors, smoothness, automatic screen advancement and normal rotation. Touch was removed after the later hardware report. Record the board, firmware build and observed limitations.
- [ ] P0.4 – Document the migration contract: preserve `PROJECT_NAME`, `min_spiffs.csv`, existing Wi-Fi credentials, timezone, brightness, Telegram credentials and the notification deduplication fields. Keep a known-good application image for recovery.

### Acceptance and Deliverable

The project has a reproducible local baseline, fixtures for the important time boundaries and a recorded hardware result for the existing animation, and compatibility expectations are written down before any configuration or threading change. Deliver a baseline test record and fixtures; leave the partition layout alone.

### Progress and Evidence – 1 November 2026

P0.1: [Baseline](BASELINE.md) records the passing build, dependency graph, application and static RAM figures and the separately saved startup patch. The user identifies the PCB as `ESP32-2432S028`, revision unknown. Their diagnostics screenshot shows `v0.10.0-dev`, build label `Nov 1 2026 11:01:20`, on `app0`, with 173 KB free heap, a 120 KB minimum and a 108 KB largest free block at three minutes uptime. A later serial log records 181,048 bytes free immediately after setup, but has no build timestamp or image hash; tying the running binary to the retained recovery image is P0.4 work.

P0.2: `tests/fixtures/` holds the synthetic inputs, with 17 passing sanitizer-backed phase/time cases; its README names the parser, migration and DST coverage later phases still owe.

P0.3: automatic animation and rotation work, with limitations. A later report overrode the earlier broad pass on touch: it does not work, and the user asked for it to be removed. The silver-blue car still looked grey, so the local asset now has bright red bodywork with yellow detailing. Touch code, build flags and manual advancement are gone; the intro and screens advance automatically. Physical appearance and the dedicated session-boundary/redraw checks are pending.

P0.4: the migration contract is documented and a local application image is retained with its SHA-256, but that file is not yet matched to a hardware-proven known-good image, so Phase 0 acceptance is incomplete. The parser work that follows is independently reviewable and changes no storage or configuration format.

---

## Phase 1 – Close the Immediate Security Gaps

**Priority:** highest. **Effort:** medium to large. **Dependency:** Phase 0. Parser bounds checks should be the first implementation change.

### Work

- [x] P1.1 – Harden `lib/ImprovWiFi/src/ImprovWiFiLibrary.cpp`: enforce frame capacity before writing, validate the minimum RPC length and nested credential lengths, reject oversized or truncated packets, and recover cleanly for the next valid packet. Keep the existing installer compatibility patches.
- [ ] P1.2 – Define and implement local management access in `include/web_server.h` and `include/wifi_setup.h`. Recommended policy: public schedule viewing; authentication for settings, diagnostics, screenshots, Telegram actions and OTA; per-device administrator credentials with a documented physical recovery path that does not depend on touch input. Check which authentication features the installed web server and ElegantOTA actually support before choosing how to integrate them. Do not invent a cryptographic protocol or ship shared default credentials.
- [ ] P1.3 – Stop returning the Telegram token from `GET /api/config`. Return a configured flag instead, keep the saved token when the replacement field is blank, and provide a separate explicit clear action. Validate setting lengths and ranges, reject oversized input, and add request-origin and CSRF protection suited to the chosen authentication mechanism. Keep secrets out of logs, diagnostics and screenshots used for documentation.
- [ ] P1.4 – Replace `setInsecure()` with maintained certificate trust for device HTTPS requests. While the clock is unconfirmed, use the existing cached schedule and defer requests whose certificates cannot be validated; never silently disable verification. Include a certificate update strategy and a secure first-time provisioning/recovery flow, with any setup secret shown locally rather than shared across devices.

### Acceptance and Deliverable

Malformed serial frames pass sanitizer-backed tests without memory errors, and back-to-back valid installer requests still work. Unauthenticated management and update requests are denied, secret reads are gone, and invalid cross-origin state-changing requests are rejected. Existing devices have a tested way to establish administrator access without losing settings or being locked out.

On hardware, verify initial setup, Wi-Fi changes, authenticated web OTA, mDNS/IP access, valid HTTPS, an untrusted certificate and unavailable NTP. Document that HTTP authentication on a trusted LAN does not encrypt browser traffic. Deliver parser hardening separately from the management-access and certificate-trust changes so each can be reviewed and diagnosed on its own.

### Progress and Evidence – 1 November 2026

P1.1 source hardening and automated acceptance pass. `python3 tests/improv/run_tests.py` compiles the production library with fatal AddressSanitizer/UndefinedBehaviorSanitizer checks and exercises every outer payload length value, exact frame capacity, 65,536 nested credential-length combinations, invalid checksums, truncated frames, one-second expiry, recovery, timer rollover and consecutive installer replies. Both installer compatibility patches are intact; `tests/improv/README.md` lists coverage and limits.

The hardened firmware builds at 1,430,393 application bytes (20 above the retained baseline) with static RAM unchanged at 55,092 bytes, and the display/startup regressions and 17 baseline phase/time cases pass. Web Serial provisioning and Wi-Fi changes still need CYD checks: the P1.1 tick covers source and automated acceptance, not Phase 1 hardware qualification. P1.2–P1.4 and overall Phase 1 acceptance remain open.

The original P1.2 implementation added per-device NVS credentials, a public schedule/minimal-info path, a header-time request guard, native ElegantOTA authentication, protected setup Wi-Fi, local-only password display, and BOOT reveal/recovery that needs neither touch nor a settings erase. The 0.11.0 revision (a user decision) makes the login optional and off by default, with password `Password`; both the login and the password are set in Settings. It removes the generated password, the TFT reveal and the secret-screen capture block. The early guard also makes the request-origin/CSRF decisions and enforces the body budgets relevant to P1.3; token redaction, preservation and clearing, and settings validation, remain P1.3 work.

`python3 tests/admin/run_tests.py` passes with fatal sanitizers against the production credential, button and guard headers, and the existing display and parser suites still pass. The embedded client was exercised with DOM/fetch stubs for public viewing, a cancelled login and authenticated settings. Native browser/Digest behavior, real provisioning, screen layout and capture blocking, BOOT recovery and authenticated OTA still need hardware checks, so P1.2 stays unchecked. [Web Login and Recovery](ADMIN_ACCESS.md) covers the policy and recovery steps. Earlier completed work was committed separately as `175ac74` and `17f1e0f`; the unrelated IDE edit stays outside those commits.

---

## Phase 2 – Make Shared State and Persistence Safe

**Priority:** high. **Effort:** large. **Dependency:** Phase 1; the parser fix can ship on its own before this phase.

### Work

- [ ] P2.1 – Give configuration, notification state and filesystem writes a single owner. Async handlers validate and enqueue bounded commands; the owner applies them and publishes read-only snapshots. Use request IDs, explicit busy/error results and completion status. Stop relying on `volatile` for synchronization.
- [ ] P2.2 – Protect screenshot lifetime in `include/screenshot_capture.h` and the download handlers. Suggested first version: keep one immutable capture while downloads use it and reject a recapture with a clear busy response. Acquire and release ownership safely through completion, disconnect and error paths. Do not hold a lock while streaming, and do not copy the whole image just to avoid synchronization.
- [ ] P2.3 – Add checked persistence to `include/config_manager.h`: write a temporary file, verify its contents, commit while keeping a recovery copy, and recover incomplete operations on boot. Verify how LittleFS replacement actually behaves under interrupted writes. Pass write/commit failures back to callers and web status instead of always reporting success.
- [ ] P2.4 – Define durable notification intent and outcome handling, preserving `notGp`, `resGp` and the legacy migration behavior. If delivery is ambiguous, or a confirmed send cannot be persisted, keep an explicit uncertain state and do not resend automatically until it is reconciled. If durable intent cannot be recorded, defer the automatic send and report the failure locally. A deliberate user Resend stays a separate action.

### Acceptance and Deliverable

Concurrent settings requests, captures and downloads neither corrupt memory nor expose half-updated configuration. Queue overflow and busy responses behave predictably. Simulated write, open and rename failures leave a recoverable configuration and show as failures in the UI.

Reset and power-interruption tests cover each persistence boundary and notification outcome, and notifications sent before a migration stay suppressed after it. Document the tradeoff for uncertain delivery: a Telegram POST cannot be exactly-once across a lost reply and a power failure. Deliver ownership/queue changes, screenshot lifetime protection and persistence/notification recovery as separate review units.

---

## Phase 3 – Correct Schedule, Time and Result Modeling

**Priority:** high. **Effort:** medium. **Dependency:** Phase 2 for ownership and checked cache commits.

### Work

- [ ] P3.1 – Parse incoming schedules into bounded temporary data. Validate required fields, supported session types, ISO date syntax and ranges, nonzero timestamps, ordering and race identifiers, and enforce a response-size budget. Publish new race data and replace `/races.json` only after validation; on failure keep the last valid in-memory and cached data.
- [ ] P3.2 – (Season-complete part done in 0.10.0: `STATE_SEASON_CHAMPIONS` / `STATE_SEASON_NEXT`, with next-season recovery by feed probe. The no-schedule state is still open.) Add explicit no-schedule and season-complete states to `include/types.h`, `include/display_states.h` and `include/display_renderer.h`. Tell a valid but stale offline schedule apart from unavailable data. Keep automatic recovery when a valid refresh arrives.
- [ ] P3.3 – Separate the signed local-date differences used for phase selection from nonnegative countdown formatting. Keep active-session detection across midnight, the nominal GP end, the existing post-race expiry anchor, and the rule that the next weekend cannot take ownership before the current GP finishes. Verify NTP recovery, timezone/DST changes and consecutive weekends against fixtures.
- [ ] P3.4 – Preserve fractional championship points at an explicitly supported precision, such as fixed-point tenths if the API data contract allows it. Validate that values are representable instead of silently truncating them. Keep the round ownership checks for podium and standings, and match fetch limits to display capacity.

### Acceptance and Deliverable

A malformed or oversized HTTP 200 response cannot replace a good schedule. With no usable schedule the display stays informative instead of rendering a zero-valued race. A completed season has a stable final state, and a new valid season can take over without erasing settings.

Fixture tests cover GP start/end, post-race expiry, first-session boundaries, midnight, DST, fallback time recovery, sprint weekends and consecutive races. Fractional points survive parsing and fit the TFT columns. Deliver cache validation before the new states, then the time and result model changes.

---

## Phase 4 – Keep the Display and Installer Responsive

**Priority:** medium to high. **Effort:** large. **Dependency:** Phases 2 and 3.

### Work

- [ ] P4.1 – Measure main-loop service gaps and frame intervals without logging secrets or flooding serial output. Record before/after results for normal operation, schedule refresh, results polling, Telegram requests, Wi-Fi loss and a slow or unreachable server.
- [ ] P4.2 – Move blocking HTTPS operations behind one bounded network worker with command/result queues. Snapshot inputs before dispatch and apply results through the state owner. Keep TFT access in its current context, serialize Telegram attempts, and keep the single-POST and Markdown-rejection retry rules. Do not run one worker per service or overlap several large TLS allocations.
- [ ] P4.3 – Bound each job's connection/read time, queue size, retry/backoff and memory use. Tag results with the race/configuration generation they were requested for, so a late response cannot overwrite newer state. Handle Wi-Fi/configuration changes and stale jobs without publishing partial results or triggering unintended message retries.
- [ ] P4.4 – Rework the Improv connection wait and Wi-Fi scan so serial and display servicing continue while provisioning progresses. Preserve protocol reply order, failed-credential restoration and reboot behavior. Coordinate worker shutdown with OTA, and keep screenshot capture pauses explicit and bounded.

### Acceptance and Deliverable

Slow or failed network requests no longer stall the animation for seconds. Proposed hardware targets: a 95th-percentile animation service gap of at most 50 ms in normal operation, no gap above 100 ms under the defined network stress workload, and an Improv device-info reply within one second. Confirm they are feasible on the baseline board before treating them as release commitments; intentional capture and OTA transitions are measured separately.

Run long hardware checks with repeated failures and reconnects, and confirm there is no progressive heap loss, watchdog reset, queue growth, stale-race publication or duplicate automatic send. Deliver the measurements first, then migrate one network job at a time, and change provisioning behavior last.

---

## Phase 5 – Simplify Input, Align Browser Behavior and Maintain Tools

**Priority:** medium. **Effort:** medium. **Dependency:** Phase 3 for state semantics and Phase 4 for responsive input; the portable tooling cleanup can happen earlier.

### Work

- [x] P5.1 – Remove the nonfunctional touch input at the user's request, replacing the original touch calibration/debounce task. Remove initialization, polling, manual advancement, skip prompts and touch build flags; keep automatic intro completion and screen rotation.
- [ ] P5.2 – Publish a schedule generation/ownership marker and nominal live-session status through the device API. The browser refreshes schedule data when the marker changes or on a bounded poll, rebuilds active-session rows and cards at boundaries, and recovers from a lost connection without a page reload.
- [ ] P5.3 – Keep fetching historical winners and full browser standings directly from Jolpica. Refresh them at a sensible cadence or on a relevant round change, with bounded retries and visible stale/error states. One browser refresh must not turn into extra device HTTPS requests.
- [ ] P5.4 – Make `tools/generate_f1_car.py` resolve paths from its own location and document its optional Pillow dependency. Reconcile `README.md`, `CLAUDE.md`, `FUNCTIONAL_SPEC.md` and `AGENTS.md` with the implemented behavior. Pin validated release dependencies and the shared workflow to reviewed versions/commits, and document how those pins are updated.

### Acceptance and Deliverable

The intro and display rotation advance automatically, with no touch input or skip prompts. An open browser follows session and race transitions by itself, including during a GP, after a reconnect and at season completion. Settings stay usable with the Phase 1 secret-preservation behavior.

The asset generator runs from a different checkout path, normal firmware builds do not need Pillow, and release documentation keeps implemented behavior apart from planned work. Validate a build with the chosen pins and record the resolved dependency set. Deliver touch removal, browser consistency and maintenance cleanup separately.

### Progress and Evidence – 1 November 2026

P5.1 is implemented, at the user's explicit request. Production code and build flags no longer enable touch, and host checks cover automatic startup completion, normal rotation and phase cancellation. The local build passes at 1,428,693 application bytes and 55,068 static RAM bytes, with TFT_eSPI's expected warning that touch functions are unavailable. Device confirmation is part of hardware qualification.

The portable-generator part of P5.4 was done while brightening the car: paths resolve from `__file__`, and the README documents the optional Pillow dependency. A run from a temporary checkout path reproduced the header and previews. Documentation reconciliation and dependency/workflow pinning are unfinished, so P5.4 stays open.

---

## Phase 6 – Add Optional Animation Polish

**Priority:** optional. **Effort:** small to medium. **Dependency:** Phases 2, 4 and 5. Finish the reliability work before adding more motion.

### Recommended Sequence

Implement the enable/disable preference first, defaulting to the existing 4.2-second effect. When it is disabled, show a small static car and use normal screen rotation. Add a bounded speed preference next. Define its value as the total animation duration, including any later launch/exit effects, so screen timing stays predictable.

Then try a short stationary burnout of about 300–500 ms inside that total: the car pauses while the smoke grows, then accelerates across the screen. Phase changes stay immediate. Avoid a second animation timer that could advance the screen twice.

Treat the checkered-flag wipe as a separate opt-in experiment, to try only after the burnout has been reviewed on the panel. Keep it brief and confined to a transition region, and keep the simple car exit if the wipe hurts readability or smoothness.

### Acceptance and Deliverable

Preferences persist safely, older configurations get compatible defaults, and invalid duration values are rejected. Each selected effect completes once, advances once, cancels on a phase change and survives millisecond rollover. Preview and hardware checks confirm that the car, smoke and text stay clear at every supported speed without a larger frame-buffer allocation.

Deliver preference controls, the burnout and any retained flag wipe as separate changes; each can be dropped without delaying the reliability release.

---

## Phase 7 – Release Qualification and Recovery

**Priority:** required before publishing. **Effort:** medium. **Dependency:** all selected phases; the optional animation effects need not be selected.

### Work

- [ ] P7.1 – Run the final firmware build, host sanitizer regressions, parser malformed-input tests, schedule/state fixtures, persistence failure tests and browser checks. Record application size, static RAM, boot/minimum heap, largest free block and observed frame timing against Phase 0.
- [ ] P7.2 – Validate fresh provisioning and an upgrade from a representative existing firmware and configuration. Confirm that Wi-Fi, administrator setup, Telegram settings, saved notification history, timezone, brightness and the cached schedule survive the intended update path. Exercise administrator recovery and interrupted-write recovery without changing partitions.
- [ ] P7.3 – Run hardware stress and soak checks covering slow HTTPS, certificate rejection, unavailable NTP, Wi-Fi reconnect, concurrent screenshot/download requests, automatic rotation, OTA from both application slots and a session/race boundary. Use synthetic timelines where waiting for a real weekend is impractical, and keep simulated time distinct from live-service validation.
- [ ] P7.4 – Update `CHANGELOG.md`, the user setup/recovery instructions and `docs/WEB_INSTALLER.md` with the evidence and any limitations. Build the release through the established CI/tag flow, and only once publishing is authorized. Keep the known-good image and verify the rollback path before release.

### Acceptance and Deliverable

Every selected finding links to implementation and test evidence, remaining limitations are stated, settings migration and recovery are demonstrated, and the release fits the existing application slots. Host tests alone do not justify claiming a complete security audit or uninterrupted animation.

Older firmware may not understand new configuration fields or authentication state. Test and document backward compatibility, or provide a recoverable backup/restore procedure, before calling rollback safe. Recovery must not depend on publishing a merged image that erases NVS.

---

## Suggested Release Boundaries

Ship Phase 1 as an early hardening milestone once its own upgrade, recovery and hardware checks pass. Group the ownership, persistence and data corrections of Phases 2–3 into a reliability milestone, then the responsiveness, browser and input work of Phases 4–5. Phase 6 is an optional visual milestone.

These are scope boundaries, not promised version numbers or dates. Apply the relevant Phase 7 checks to every published milestone, and do not let a large architectural change hold up an independently validated parser fix.

---

## Finding Coverage and Completion Tracking

The serial parser, management access and HTTPS trust findings map to Phase 1. Screenshot lifetime/shared state and persistence map to Phase 2; schedule validation, missing/expired data and fractional points to Phase 3; blocking runtime work to Phase 4; touch removal, stale browser state and tooling/documentation drift to Phase 5; and burnout, flag wipe and animation preferences to Phase 6.

For each task ID, record the implementation change, the automated result, hardware evidence where it applies and any remaining limitation. Update `docs/CODE_ANALYSIS.md` only when a finding is actually resolved: a planned task or a passing compile is not evidence of resolution. Leave each checkbox open until its acceptance conditions are met.
