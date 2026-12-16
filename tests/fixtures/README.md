# Synthetic Regression Fixtures

## Inputs and Timelines

These inputs are synthetic and do not describe the real 2026 calendar. All session timestamps use UTC. `cases.json` supplies explicit clock values, local UTC offsets, current-race indices and expected display phases. Standard and sprint weekends, consecutive weekends, a GP crossing local midnight and the nominal GP start/end and post-race expiry boundaries are represented.

Run `python3 tests/host/run_tests.py` from the repository root. The runner adapts valid fixture sessions to `RaceData` and exercises the unchanged production display/time headers with sanitizers. It uses the host timezone stub's fixed offsets; this is not a test of ezTime's DST rules. The explicit current-race index is supplied by the fixture, so these checks do not validate `parseSchedule()` or its race-ownership decisions. `expected_parser_round` records the expectation for a future parser harness.

`standard.json` has a later second round, so its post-race cases stay mid-season; once the last GP of a schedule has run, the display is off-season instead. `season_complete.json` covers that: with no final results loaded it expects `STATE_SEASON_NEXT`.

The no-schedule case deliberately characterizes existing incorrect race-week classification. Its `known_finding` and `intended_phase` fields keep the current result distinct from the intended Phase 3 behavior. A passing baseline suite does not resolve that finding.

---

## Malformed Inputs and Configuration Migration

`schedules/malformed_syntax.json` is deliberately invalid JSON. `schedules/malformed_fields.json` contains invalid dates, a missing GP and a duplicate round. These inputs are retained for the production parser/cache tests in P3.1; the display fixture adapter does not parse them.

The configuration fixtures contain an obviously synthetic bot token and chat ID. `legacy_0_6_2.json` has neither `notGp` nor `resGp` and includes the legacy results notification bit. `legacy_no_results.json` omits that bit. `current.json` has both GP ownership fields and `minimal.json` tests missing optional settings. These are inputs for the persistence and notification migration harness in Phase 2; current display tests do not load or migrate configuration.

Keep real credentials, downloaded user configurations and live notification history out of this directory.
