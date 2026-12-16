#pragma once
#include "config.h"
#include "types.h"
#include "time_utils.h"
static RaceData races[MAX_RACES];
struct SeasonRace {
    uint8_t round;
    bool isSprint;
    char name[24];
    char location[16];
    time_t gpTimeUtc;
};
static SeasonRace seasonRaces[25];
static uint8_t seasonCount = 0;
static uint16_t scheduleSeason = DEFAULT_SEASON;
static RaceResult podium[MAX_PODIUM];
static StandingEntry driverStandings[MAX_STANDINGS], constructorStandings[MAX_STANDINGS];
static uint8_t podiumCount = 0, driverStandingsCount = 0, constructorStandingsCount = 0;
static uint8_t resultsRound = 0;
static uint16_t resultsSeason = 0;
static uint16_t finalSeason = 0;
static RaceData finalRace;
inline bool hasResultsFor(const RaceData& race) {
    return resultsRound != 0 && resultsRound == race.round &&
           resultsSeason == race.season && podiumCount > 0;
}
inline bool hasSeasonFinal(uint16_t year) { return year != 0 && finalSeason == year; }
inline time_t gpFinishedUtc(time_t utc) { return utc + getSessionDurationSeconds(SESSION_GP); }
// Mirrors include/f1_data.h
inline bool scheduleSeasonFinished() {
    return seasonCount > 0 &&
           nowUTC() >= gpFinishedUtc(seasonRaces[seasonCount - 1].gpTimeUtc);
}
inline uint16_t offSeasonYear() {
    if (seasonCount == 0) return 0;
    if (scheduleSeasonFinished()) return scheduleSeason;
    if (races[1].round == seasonRaces[0].round && races[1].firstSessionUtc > 0 &&
        daysUntilLocalDate(races[1].firstSessionUtc) > COUNTDOWN_WEEK_DAYS) {
        return scheduleSeason - 1;
    }
    return 0;
}
inline RaceData& getCurrentRace() { return races[1]; }
inline RaceData& getPrevRace() { return races[0]; }
inline RaceData& getNextRace() { return races[2]; }
