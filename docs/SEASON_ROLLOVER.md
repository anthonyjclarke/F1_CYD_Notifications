# Season Rollover

How the device finishes one F1 season and moves to the next. It is automatic: no reflash, web setting or manual step is needed. Applies from firmware 0.10.0.

---

## Overview

The active season is a year saved as `season` in `/config.json`. Every schedule and results URL is built from it:

- Schedule: `https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/<year>.json`
- Results: `https://api.jolpi.ca/ergast/f1/<year>/...`

When the active season's last Grand Prix has run, the device enters the **off-season**. It loads the final results, sends one end-of-season summary to Telegram, and polls the schedule feed for `<year + 1>.json`. When that file appears, it becomes the active season and is saved. The previous season's results stay on screen until the new season's first race week.

---

## Timeline

Worked example: the end of the 2027 season (finale Abu Dhabi, GP 12 Dec 2027 13:00 UTC).

| When                                | What happens                                  |
| :---------------------------------- | :-------------------------------------------- |
| GP start + 2 h                      | Season complete; off-season screens start     |
| GP start + 3 h                      | Final race result and standings requested     |
| Every 30 min until all three arrive | Final results retried                         |
| Final results in                    | Abu Dhabi result + season summary to Telegram |
| Summary sent (or GP + 3 days)       | First check for `2028.json`                   |
| Every 6 h after that                | Repeated until the calendar is published      |
| `2028.json` published               | 2028 active, saved; Telegram announcement     |
| 7 days before 2028's first session  | Off-season ends; normal race-week rotation    |

The same sequence ran at the end of 2026, which moved the test board to 2027.

---

## Step by Step

### 1. Season complete

`scheduleSeasonFinished()` becomes true once the last race in the loaded schedule passes its nominal finish (GP start + 2 h). `offSeasonYear()` then returns the season's year and the display switches to the `STATE_SEASON_*` screens. This stops the countdown from falling back to a session that has already run.

### 2. Final results

`checkSeasonFinalPolling()` waits until GP start + 3 h, then fetches the final race **by round number** rather than Jolpica's `last`, so the second-last race cannot be mistaken for the finale. It then fetches driver and constructor standings, which must be for that round. If any of the three fails it retries every 30 minutes. The normal results poll (`checkResultsPolling()`) stands down during the off-season.

### 3. Display

With final results loaded the display rotates every 10 s:

World Champions → final race result → final driver standings → final constructor standings → next season.

The next-season screen says the calendar is not yet published, or counts down to the opener's first practice. Without final results only the next-season screen is shown.

| Season champions | Next season countdown | Calendar not yet published |
| :---: | :---: | :---: |
| <img src="../images/tft/11_season_champions.png" width="240" alt="Season champions"> | <img src="../images/tft/14_next_season.png" width="240" alt="Next season countdown"> | <img src="../images/tft/15_next_season_unpublished.png" width="240" alt="Calendar not yet published"> |


### 4. Telegram

If Telegram is on, the device sends:

- the normal race-result message for the final round;
- one end-of-season summary (final round winner, champion, top three drivers and constructors, and the next calendar if it is already out);
- one "calendar published" message when the next season loads, unless the summary already covered it.

Each is recorded by year in `/config.json` (`seasonEnd`, `calYear`), so a reboot never repeats them.

### 5. Checking for next season

`checkNextSeasonSchedule()` starts only once the season is **wrapped up**: final results loaded and, with Telegram on, the summary sent. After 3 days it starts regardless. Waiting matters because after the switch the old season is reloaded through Jolpica's `last` race, which must already be the finale.

It then requests `<year + 1>.json` every 6 hours:

| Response                       | Result                              |
| :----------------------------- | :---------------------------------- |
| `404`                          | Not published yet; try again in 6 h |
| Other HTTP error               | Logged; try again in 6 h            |
| File without GP times          | Treated as a placeholder; ignored   |
| File with a GP time on round 1 | Becomes the active season           |

On success the schedule is parsed, cached to `/races.json`, and `season` is saved to `/config.json`.

### 6. Pre-season

The new season is now loaded, but its opener is weeks or months away. While round 1's first session is more than 7 days away, `offSeasonYear()` returns the previous year, so the device keeps showing the previous season's champions and the countdown to the opener. The web UI's standings tabs also stay on the completed season (`standingsSeason` in `/api/races`). Seven days out, the normal race-week rotation starts.

---

## Reboots and Outages

- **Reboot in the off-season:** results are not kept across reboots, so the final results are fetched again on boot. Telegram messages are not repeated.
- **No network:** the device keeps the cached schedule and retries on the normal intervals. Nothing is lost by missing a 6-hour check.
- **Device off for the whole changeover:** on boot it loads the saved season, finds it finished, and runs the same steps straight away.

---

## Fresh Installs and `DEFAULT_SEASON`

`DEFAULT_SEASON` in `include/config.h` is used only when `/config.json` has no `season` key: a new install, a full flash erase, a lost or corrupt config, or an upgrade from firmware older than 0.10.0. It has no effect on a device that already has a saved season.

A device that starts on an old year catches up by itself, one season at a time:

1. It loads the old year, finds it finished, and enters the off-season.
2. It fetches that year's final results and, with Telegram on, sends that year's summary. `seasonEnd` starts at 0, so nothing counts as already sent.
3. It loads the next year. If that season has also finished, it repeats from step 2, waiting 6 hours between switches.

So a stale `DEFAULT_SEASON` costs extra downloads, a delay of 6 hours per stale year, and Telegram summaries for seasons that ended long ago. A fresh install in the middle of a season would briefly show last season's results and send last season's summary.

Keeping `DEFAULT_SEASON` at the year whose calendar is currently published avoids that: a fresh device loads the right calendar straight away. In the pre-season it still sends one summary for the season just completed, which is reasonable for a new device.

---

## Yearly Maintenance (Optional)

None of these are needed for an installed device to roll over.

| Task                                   | Why                                         |
| :------------------------------------- | :------------------------------------------ |
| Set `DEFAULT_SEASON` to the new year   | Fresh installs skip catch-up; badge updates |
| Check the calendar has ≤ 25 rounds     | `seasonRaces[25]` drops extra rounds        |
| Glance at the sprint flags in the feed | Early sportstimes files can change          |

The schedule is re-fetched daily during the season, so corrections in the sportstimes feed reach the device without any action.

---

## Checking Progress

`GET /api/status` reports `season` (the active year) and `offSeason` (the year being shown, or `0` in season). `GET /api/races` reports `season` and `standingsSeason`.

Serial log lines at `DEBUG_LEVEL` 3:

| Log line                                    | Meaning                    |
| :------------------------------------------ | :------------------------- |
| `[Main] Off-season — fetching <y> final`    | Final results requested    |
| `[Main] <y> final results: ready`           | Final results loaded       |
| `[Telegram] Sending end-of-season summary`  | Summary being sent         |
| `[F1] Checking for the <y> calendar...`     | 6-hourly check running     |
| `[F1] <y> calendar not published yet`       | Feed returned `404`        |
| `[F1] <y> calendar ... no GP times yet`     | Placeholder file ignored   |
| `[F1] <y> calendar published - N races`     | Switched to the new season |
| `[Telegram] Sending <y> calendar published` | Announcement being sent    |

There is no web control to change the season by hand. If a device is on the wrong year, check its clock first (`ntpSynced` in `/api/info`): the rollover depends on the current time.
