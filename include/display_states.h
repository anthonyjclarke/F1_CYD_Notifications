#pragma once

#include "config.h"
#include "types.h"
#include "debug.h"
#include "time_utils.h"
#include "display_renderer.h"
#include "f1_data.h"

static DisplayState currentDisplayState = STATE_IDLE;
static unsigned long lastDisplayChange = 0;
static bool displayNeedsRedraw = true;
static bool displayPartialUpdate = false;  // true = only countdown digits need refresh
static bool startupDisplayActive = false;

// Human-readable state name for debug output
static const char* stateName(DisplayState s) {
    switch (s) {
        case STATE_IDLE:                   return "IDLE";
        case STATE_RACE_WEEK_COUNTDOWN:     return "RACE_WEEK_COUNTDOWN";
        case STATE_RACE_WEEK_EVENT_DETAILS: return "RACE_WEEK_EVENT_DETAILS";
        case STATE_RACE_WEEK_SCHEDULE:     return "RACE_WEEK_SCHEDULE";
        case STATE_POST_RACE_WINNER:       return "POST_RACE_WINNER";
        case STATE_POST_RACE_DRIVERS:      return "POST_RACE_DRIVERS";
        case STATE_POST_RACE_CONSTRUCTORS: return "POST_RACE_CONSTRUCTORS";
        case STATE_POST_RACE_NEXT_RACE:    return "POST_RACE_NEXT_RACE";
        case STATE_SEASON_CHAMPIONS:       return "SEASON_CHAMPIONS";
        case STATE_SEASON_NEXT:            return "SEASON_NEXT";
        default:                           return "UNKNOWN";
    }
}

// Force a full redraw on next update
void requestRedraw() {
    displayNeedsRedraw = true;
    displayPartialUpdate = false;
}

// Helper: compare local dates (return true if same day in local timezone)
static bool isSameLocalDay(time_t utc1, time_t utc2) {
    tmElements_t tm1, tm2;
    breakTime(myTZ.tzTime(utc1, UTC_TIME), tm1);
    breakTime(myTZ.tzTime(utc2, UTC_TIME), tm2);
    return (tm1.Year == tm2.Year && tm1.Month == tm2.Month && tm1.Day == tm2.Day);
}

// Structure to hold both countdown target and session type
struct CountdownTarget {
    time_t utcTime;
    SessionType sessionType;
};

// Determine the countdown target: if today is an event day in the race weekend,
// count down to the next/current session on that day; otherwise to first session
static CountdownTarget getCountdownTarget(RaceData& race) {
    time_t now = nowUTC();

    // Check if any session is scheduled for today (local date)
    for (uint8_t i = 0; i < race.sessionCount; i++) {
        time_t sessionTime = race.sessions[i].utcTime;
        SessionType sessionType = race.sessions[i].type;

        // A running session remains live even if it crosses local midnight.
        if (sessionTime > 0 && now >= sessionTime &&
            now < sessionTime + getSessionDurationSeconds(sessionType)) {
            return {sessionTime, sessionType};
        }

        // Otherwise select the next session on today's local date.
        if (sessionTime > now && isSameLocalDay(now, sessionTime)) {
            return {sessionTime, sessionType};
        }
    }

    // No event today - find the next upcoming session in the season
    // First check if there are future sessions in the current race
    for (uint8_t i = 0; i < race.sessionCount; i++) {
        if (race.sessions[i].utcTime > now) {
            return {race.sessions[i].utcTime, race.sessions[i].type};
        }
    }

    // No future sessions in current race - check upcoming races
    for (uint8_t i = 0; i < seasonCount; i++) {
        if (seasonRaces[i].gpTimeUtc > now) {
            // For upcoming races, return the GP time as the target
            return {seasonRaces[i].gpTimeUtc, SESSION_GP};
        }
    }

    // Fallback: no future sessions found anywhere — likely a bad clock or stale schedule.
    // Returning firstSessionUtc causes the countdown to display the race's first session
    // (which may be in the past). The warn helps diagnose NTP / schedule issues.
    DBG_WARN("[Display] getCountdownTarget: no future sessions found — clock or schedule may be wrong (now=%ld)", (long)nowUTC());
    return {race.firstSessionUtc, race.sessions[0].type};
}

// Determine what phase we're in based on current time and race data
DisplayState determinePhase(RaceData& race) {
#if FORCE_POST_RACE_TEST_DISPLAYS
    (void)race;
    return STATE_POST_RACE_WINNER;
#else
    // Off-season (last GP run, or next season loaded but not yet in race week): the
    // champions rotation once final results are loaded, else the next-season screen.
    uint16_t offYear = offSeasonYear();
    if (offYear) {
        return hasSeasonFinal(offYear) ? STATE_SEASON_CHAMPIONS : STATE_SEASON_NEXT;
    }

    time_t now = nowUTC();
    long secsAfterGP = now - race.gpTimeUtc;
    int daysToFirst = daysUntilLocalDate(race.firstSessionUtc);
    int daysAfterGP = secsAfterGP / 86400;

    if (race.gpTimeUtc > 0 && now >= gpFinishedUtc(race.gpTimeUtc) &&
        daysAfterGP < POST_RACE_DAYS) {
        // Post-race window
        return STATE_POST_RACE_WINNER;
    } else if (daysToFirst >= 0 && daysToFirst <= COUNTDOWN_WEEK_DAYS) {
        // Race week
        return STATE_RACE_WEEK_COUNTDOWN;
    } else {
        // Idle - between races
        return STATE_IDLE;
    }
#endif
}

// One boot-only pass, independent of the schedule phase and rotation timer.
void startStartupDisplay() {
    drawStartupScreen();
    raceAnimation.start(millis());
    startupDisplayActive = true;
}

static void finishStartupDisplay(RaceData& race) {
    raceAnimation.stop();
    startupDisplayActive = false;
    currentDisplayState = determinePhase(race);
    lastDisplayChange = millis();
    requestRedraw();
}

// Advance to next display state within the current phase
void advanceDisplayState(DisplayState phase) {
    DisplayState prev = currentDisplayState;
    raceAnimation.stop();

    switch (phase) {
        case STATE_RACE_WEEK_COUNTDOWN:
        case STATE_RACE_WEEK_EVENT_DETAILS:
        case STATE_RACE_WEEK_SCHEDULE:
            if (hasResultsFor(getPrevRace())) {
                // Combined rotation: countdown → event details → schedule → winner → drivers → constructors → countdown
                switch (currentDisplayState) {
                    case STATE_RACE_WEEK_COUNTDOWN:     currentDisplayState = STATE_RACE_WEEK_EVENT_DETAILS; break;
                    case STATE_RACE_WEEK_EVENT_DETAILS: currentDisplayState = STATE_RACE_WEEK_SCHEDULE; break;
                    case STATE_RACE_WEEK_SCHEDULE:      currentDisplayState = STATE_POST_RACE_WINNER; break;
                    case STATE_POST_RACE_WINNER:        currentDisplayState = STATE_POST_RACE_DRIVERS; break;
                    case STATE_POST_RACE_DRIVERS:       currentDisplayState = STATE_POST_RACE_CONSTRUCTORS; break;
                    case STATE_POST_RACE_CONSTRUCTORS:  currentDisplayState = STATE_RACE_WEEK_COUNTDOWN; break;
                    default:                            currentDisplayState = STATE_RACE_WEEK_COUNTDOWN; break;
                }
            } else {
                // Standard rotation: countdown → event details → schedule → countdown
                switch (currentDisplayState) {
                    case STATE_RACE_WEEK_COUNTDOWN:     currentDisplayState = STATE_RACE_WEEK_EVENT_DETAILS; break;
                    case STATE_RACE_WEEK_EVENT_DETAILS: currentDisplayState = STATE_RACE_WEEK_SCHEDULE; break;
                    case STATE_RACE_WEEK_SCHEDULE:      currentDisplayState = STATE_RACE_WEEK_COUNTDOWN; break;
                    default:                            currentDisplayState = STATE_RACE_WEEK_COUNTDOWN; break;
                }
            }
            break;

        case STATE_POST_RACE_WINNER:
        case STATE_POST_RACE_DRIVERS:
        case STATE_POST_RACE_CONSTRUCTORS:
        case STATE_POST_RACE_NEXT_RACE:
            // Rotate: winner → drivers → constructors → next race → winner
            switch (currentDisplayState) {
                case STATE_POST_RACE_WINNER:       currentDisplayState = STATE_POST_RACE_DRIVERS; break;
                case STATE_POST_RACE_DRIVERS:      currentDisplayState = STATE_POST_RACE_CONSTRUCTORS; break;
                case STATE_POST_RACE_CONSTRUCTORS: currentDisplayState = STATE_POST_RACE_NEXT_RACE; break;
                case STATE_POST_RACE_NEXT_RACE:    currentDisplayState = STATE_POST_RACE_WINNER; break;
                default:                           currentDisplayState = STATE_POST_RACE_WINNER; break;
            }
            break;

        case STATE_SEASON_CHAMPIONS:
            // Off-season: champions → final race → final drivers → final constructors → next season
            switch (currentDisplayState) {
                case STATE_SEASON_CHAMPIONS:       currentDisplayState = STATE_POST_RACE_WINNER; break;
                case STATE_POST_RACE_WINNER:       currentDisplayState = STATE_POST_RACE_DRIVERS; break;
                case STATE_POST_RACE_DRIVERS:      currentDisplayState = STATE_POST_RACE_CONSTRUCTORS; break;
                case STATE_POST_RACE_CONSTRUCTORS: currentDisplayState = STATE_SEASON_NEXT; break;
                default:                           currentDisplayState = STATE_SEASON_CHAMPIONS; break;
            }
            break;

        case STATE_SEASON_NEXT:
            currentDisplayState = STATE_SEASON_NEXT;  // single screen until final results load
            break;

        default:
            currentDisplayState = STATE_IDLE;
            break;
    }

    DBG_INFO("[Display] Screen change: %s → %s", stateName(prev), stateName(currentDisplayState));
    displayNeedsRedraw = true;
    displayPartialUpdate = false;
}

// Render the current display state.
// phase is passed in to distinguish combined race-week+results mode from pure post-race.
void renderCurrentState(RaceData& race, DisplayState phase) {
    if (!displayNeedsRedraw) return;
    bool partial = displayPartialUpdate;
    displayNeedsRedraw = false;
    displayPartialUpdate = false;

    switch (currentDisplayState) {
        case STATE_IDLE: {
            CountdownTarget target = getCountdownTarget(race);
            Countdown cd = getCountdownWithSession(target.utcTime, target.sessionType);
            drawCountdown(race, cd, partial);
            break;
        }
        case STATE_RACE_WEEK_COUNTDOWN: {
            CountdownTarget target = getCountdownTarget(race);
            Countdown cd = getCountdownWithSession(target.utcTime, target.sessionType);
            drawCountdown(race, cd, partial);
            break;
        }
        case STATE_RACE_WEEK_EVENT_DETAILS:
            drawEventDetails(race);
            break;

        case STATE_RACE_WEEK_SCHEDULE:
            drawScheduleTable(race);
            break;

        case STATE_POST_RACE_WINNER:
            // In combined race-week mode races[1] is the new race; use races[0] for previous race title.
            // Off-season: the completed season's final race.
            if (phase == STATE_SEASON_CHAMPIONS) drawRaceWinner(finalRace);
            else drawRaceWinner(phase == STATE_RACE_WEEK_COUNTDOWN ? getPrevRace() : race);
            break;

        case STATE_POST_RACE_DRIVERS:
            if (phase == STATE_SEASON_CHAMPIONS) drawDriverStandings("FINAL DRIVER STANDINGS");
            else drawDriverStandings();
            break;

        case STATE_POST_RACE_CONSTRUCTORS:
            if (phase == STATE_SEASON_CHAMPIONS) drawConstructorStandings("FINAL CONSTRUCTOR STANDINGS");
            else drawConstructorStandings();
            break;

        case STATE_SEASON_CHAMPIONS:
            drawSeasonChampions(finalSeason);
            break;

        case STATE_SEASON_NEXT: {
            uint16_t offYear = offSeasonYear();
            drawSeasonNext(offYear ? offYear : scheduleSeason, partial);
            break;
        }

        case STATE_POST_RACE_NEXT_RACE: {
            RaceData& nextRace = getNextRace();
            CountdownTarget target = getCountdownTarget(nextRace);
            Countdown cd = getCountdownWithSession(target.utcTime, target.sessionType);
            drawCountdown(nextRace, cd, partial);
            break;
        }
    }
}

// Main display update - call from loop()
void updateDisplay(RaceData& race) {
    // Boot intro owns the screen until its single pass finishes.
    if (startupDisplayActive) {
        if (!raceAnimation.update(tft, millis())) return;
        finishStartupDisplay(race);
    }

    DisplayState phase = determinePhase(race);
    unsigned long rotateInterval = (phase >= STATE_POST_RACE_WINNER)
                                   ? POST_RACE_ROTATE_MS
                                   : DISPLAY_ROTATE_MS;

    // Check if phase changed (e.g., transition from race-week to post-race)
    bool phaseChanged = false;
    if (phase == STATE_IDLE && currentDisplayState != STATE_IDLE) {
        phaseChanged = true;
    } else if (phase == STATE_RACE_WEEK_COUNTDOWN &&
               currentDisplayState != STATE_RACE_WEEK_COUNTDOWN &&
               currentDisplayState != STATE_RACE_WEEK_EVENT_DETAILS &&
               currentDisplayState != STATE_RACE_WEEK_SCHEDULE &&
               // Don't reset if showing previous race results in combined mode
               !(hasResultsFor(getPrevRace()) && (
                   currentDisplayState == STATE_POST_RACE_WINNER ||
                   currentDisplayState == STATE_POST_RACE_DRIVERS ||
                   currentDisplayState == STATE_POST_RACE_CONSTRUCTORS))) {
        phaseChanged = true;
    } else if (phase == STATE_POST_RACE_WINNER &&
               currentDisplayState != STATE_POST_RACE_WINNER &&
               currentDisplayState != STATE_POST_RACE_DRIVERS &&
               currentDisplayState != STATE_POST_RACE_CONSTRUCTORS &&
               currentDisplayState != STATE_POST_RACE_NEXT_RACE) {
        phaseChanged = true;
    } else if (phase == STATE_SEASON_CHAMPIONS &&
               currentDisplayState != STATE_SEASON_CHAMPIONS &&
               currentDisplayState != STATE_POST_RACE_WINNER &&
               currentDisplayState != STATE_POST_RACE_DRIVERS &&
               currentDisplayState != STATE_POST_RACE_CONSTRUCTORS &&
               currentDisplayState != STATE_SEASON_NEXT) {
        phaseChanged = true;
    } else if (phase == STATE_SEASON_NEXT && currentDisplayState != STATE_SEASON_NEXT) {
        phaseChanged = true;
    }

    if (phaseChanged) {
        raceAnimation.stop();
        DBG_INFO("[Display] Phase change: %s → %s", stateName(currentDisplayState), stateName(phase));
        currentDisplayState = phase;
        displayNeedsRedraw = true;
        displayPartialUpdate = false;
        lastDisplayChange = millis();
    }

    // Countdown state: update digits every second without full-screen flicker
    if (currentDisplayState == STATE_IDLE ||
        currentDisplayState == STATE_RACE_WEEK_COUNTDOWN ||
        currentDisplayState == STATE_POST_RACE_NEXT_RACE ||
        currentDisplayState == STATE_SEASON_NEXT) {
        static unsigned long lastCountdownUpdate = 0;
        if (millis() - lastCountdownUpdate >= COUNTDOWN_UPDATE_MS) {
            lastCountdownUpdate = millis();
            if (!displayNeedsRedraw) {          // don't override a pending full redraw
                displayNeedsRedraw = true;
                displayPartialUpdate = true;    // digits only — no fillScreen
            }
        }
    }

    // Rotate between screens
    if (!raceAnimation.isActive() && currentDisplayState != STATE_IDLE &&
        phase != STATE_SEASON_NEXT &&
        millis() - lastDisplayChange >= rotateInterval) {
        lastDisplayChange = millis();
        advanceDisplayState(phase);
    }

    renderCurrentState(race, phase);

    // Animation owns the live countdown's duration. Service one frame per loop
    // pass, then render the next screen immediately after the complete pass.
    if (raceAnimation.update(tft, millis())) {
        lastDisplayChange = millis();
        advanceDisplayState(phase);
        renderCurrentState(race, phase);
    }
}
