# Season Rollover

How the device finishes one F1 season and moves to the next. From firmware 0.10.0 this is automatic: no reflash, web setting or manual step is needed.

---

## Overview

The active season is a year saved as `season` in `/config.json`, and every schedule and results URL is built from it:

- Schedule: `https://raw.githubusercontent.com/sportstimes/f1/main/_db/f1/<year>.json`
- Results: `https://api.jolpi.ca/ergast/f1/<year>/...`

Once the active season's last Grand Prix has run, the device enters the **off-season**. It loads the final results, sends one end-of-season summary to Telegram and polls the schedule feed for `<year + 1>.json`. When that file appears it becomes the active season and is saved. The previous season's results stay on screen until the new season's first race week.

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

The same sequence ran at the end of 2026 and moved the test board to 2027.

---

## Step by Step

### 1. Season complete

`scheduleSeasonFinished()` becomes true once the last race in the loaded schedule passes its nominal finish (GP start + 2 h). `offSeasonYear()` then returns the season's year and the display switches to the `STATE_SEASON_*` screens, so the countdown cannot fall back to a session that has already run.

### 2. Final results

`checkSeasonFinalPolling()` waits until GP start + 3 h, then fetches the final race **by round number** rather than Jolpica's `last`, so the second-last race cannot pass for the finale. It then fetches the driver and constructor standings, which must be for that round. If any of the three requests fails, it retries every 30 minutes. For a season that is no longer the loaded one (the pre-season case below), it asks for Jolpica's `last` race instead. The normal results poll, `checkResultsPolling()`, stands down during the off-season.

### 3. Display

With final results loaded, the display rotates every 10 s:

World Champions → final race result → final driver standings → final constructor standings → next season.

The next-season screen either says the calendar is not yet published or counts down to the opener's first practice. Without final results, only the next-season screen is shown.

| Season champions | Next season countdown | Calendar not yet published |
| :---: | :---: | :---: |
| <img src="../images/tft/11_season_champions.png" width="240" alt="Season champions"> | <img src="../images/tft/14_next_season.png" width="240" alt="Next season countdown"> | <img src="../images/tft/15_next_season_unpublished.png" width="240" alt="Calendar not yet published"> |

### 4. Telegram

If Telegram is on, the device sends the normal race-result message for the final round, then one end-of-season summary: final round winner, champion, top three drivers and constructors, and the next calendar if it is already out. When the next season loads it sends one "calendar published" message, unless the summary already covered it. Each message is recorded by year in `/config.json` (`seasonEnd`, `calYear`), so a reboot never repeats it.

### 5. Checking for next season

`checkNextSeasonSchedule()` starts only once the season is **wrapped up**: final results loaded and, with Telegram on, the summary sent. After 3 days it starts regardless. The wait matters because after the switch the old season is reloaded through Jolpica's `last` race, which must already be the finale.

From then on it requests `<year + 1>.json` every 6 hours:

| Response                       | Result                              |
| :----------------------------- | :---------------------------------- |
| `404`                          | Not published yet; try again in 6 h |
| Other HTTP error               | Logged; try again in 6 h            |
| File without GP times          | Treated as a placeholder; ignored   |
| File with a GP time on round 1 | Becomes the active season           |

On success the schedule is parsed, cached to `/races.json`, and `season` is saved to `/config.json`.

### 6. Pre-season

The new season is now loaded, but its opener may be weeks or months away. While round 1's first session is more than 7 days off, `offSeasonYear()` returns the previous year, so the device keeps showing the previous season's champions and the countdown to the opener. The web UI's standings tabs also stay on the completed season (`standingsSeason` in `/api/races`). Seven days out, the normal race-week rotation starts.

---

## Reboots and Outages

- **Reboot in the off-season:** results are not kept across reboots, so the final results are fetched again on boot. Telegram messages are not repeated.
- **No network:** the device keeps the cached schedule and retries on the normal intervals. Missing a 6-hour check loses nothing.
- **Device off for the whole changeover:** on boot it loads the saved season, finds it finished, and runs the same steps straight away.

---

## Fresh Installs and `DEFAULT_SEASON`

`DEFAULT_SEASON` in `include/config.h` is used only when `/config.json` has no `season` key: a new install, a full flash erase, a lost or corrupt config, or an upgrade from firmware older than 0.10.0. It has no effect on a device that already has a saved season.

A device that starts on an old year catches up by itself, one season at a time:

1. It loads the old year, finds it finished, and enters the off-season.
2. It fetches that year's final results and, with Telegram on, sends that year's summary. `seasonEnd` starts at 0, so nothing counts as already sent.
3. It loads the next year. If that season has also finished, it repeats from step 2, waiting 6 hours between switches.

A stale `DEFAULT_SEASON` therefore costs extra downloads, a 6-hour delay per stale year, and Telegram summaries for seasons that ended long ago. A fresh install in the middle of a season would briefly show last season's results and send last season's summary.

Keeping `DEFAULT_SEASON` at the year whose calendar is currently published avoids this, because a fresh device loads the right calendar straight away. In the pre-season it still sends one summary for the season just completed, which is reasonable for a new device.

---

## Yearly Maintenance (Optional)

An installed device rolls over without any of these.

| Task                                   | Why                                         |
| :------------------------------------- | :------------------------------------------ |
| Set `DEFAULT_SEASON` to the new year   | Fresh installs skip catch-up; badge updates |
| Check the calendar has ≤ 25 rounds     | `seasonRaces[25]` drops extra rounds        |
| Glance at the sprint flags in the feed | Early sportstimes files can change          |

The schedule is re-fetched daily during the season, so corrections in the sportstimes feed reach the device without any action.

---

## Checking Progress

`GET /api/status` reports `season` (the active year) and `offSeason` (the year being shown, or `0` in season). `GET /api/races` reports `season` and `standingsSeason`.

Serial log lines at `DEBUG_LEVEL` 3, where `<y>` is the year, `<drv>` the champion's driver code, `<code>` the HTTP status and `N` the race count:

| Log line                                                       | Meaning                          |
| :------------------------------------------------------------- | :------------------------------- |
| `[Main] Off-season — fetching <y> final results`               | Final results requested          |
| `[Main] <y> final results: ready (champion <drv>)`             | Loaded (`not yet` if incomplete) |
| `[Telegram] Sending end-of-season summary for <y>`             | Summary being sent               |
| `[F1] Checking for the <y> calendar...`                        | 6-hourly check running           |
| `[F1] <y> calendar not published yet`                          | Feed returned `404`              |
| `[F1] <y> calendar check HTTP <code>`                          | Other HTTP error                 |
| `[F1] <y> calendar present but has no GP times yet`            | Placeholder file ignored         |
| `[F1] <y> calendar published - N races, now the active season` | Switched to the new season       |
| `[Telegram] Sending <y> calendar published message`            | Announcement being sent          |

There is no web control to change the season by hand. If a device is on the wrong year, check its clock first (`ntpSynced` in `/api/info`), because the rollover depends on the current time.
