# Synthetic Regression Fixtures

## Inputs and Timelines

These inputs are synthetic and do not describe the real 2026 calendar. All session timestamps are UTC. `cases.json` supplies explicit clock values, local UTC offsets, current-race indices and expected display phases. The fixtures include standard and sprint weekends, consecutive weekends, a GP crossing local midnight, and the nominal GP start/end and post-race expiry boundaries.

Run `python3 tests/host/run_tests.py` from the repository root. The runner adapts valid fixture sessions to `RaceData` and runs the unchanged production display/time headers under sanitizers. Two things are not tested here. The host timezone stub uses fixed offsets, so ezTime's DST rules are not exercised. The fixture also supplies the current-race index, so `parseSchedule()` and its race-ownership decisions are not validated; `expected_parser_round` records the expectation for a future parser harness.

`standard.json` has a later second round, so its post-race cases stay mid-season. Once a schedule's last GP has run, the display is in the off-season instead; `season_complete.json` covers that and, with no final results loaded, expects `STATE_SEASON_NEXT`.

The no-schedule case deliberately captures the existing, incorrect race-week classification. Its `known_finding` and `intended_phase` fields keep the current result apart from the intended Phase 3 behavior, and a passing baseline suite does not resolve that finding.

---

## Malformed Inputs and Configuration Migration

`schedules/malformed_syntax.json` is deliberately invalid JSON. `schedules/malformed_fields.json` contains invalid dates, a missing GP and a duplicate round. Both are kept for the production parser/cache tests in P3.1; the display fixture adapter does not parse them.

The configuration fixtures carry an obviously synthetic bot token and chat ID. `legacy_0_6_2.json` has neither `notGp` nor `resGp` and includes the legacy results notification bit; `legacy_no_results.json` omits that bit. `current.json` has both GP ownership fields, and `minimal.json` tests missing optional settings. They are inputs for the Phase 2 persistence and notification migration harness; the current display tests neither load nor migrate configuration.

Keep real credentials, downloaded user configurations and live notification history out of this directory.
