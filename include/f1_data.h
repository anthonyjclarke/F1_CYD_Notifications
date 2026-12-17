#pragma once

#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "config.h"
#include "types.h"
#include "debug.h"
#include "time_utils.h"
#include "config_manager.h"

// Race schedule fetched from sportstimes/f1 GitHub JSON feed (https://github.com/sportstimes/f1).
// Post-race results, driver standings, and constructor standings fetched from
// Jolpica F1 API (https://github.com/jolpica/jolpica-f1) — Ergast-compatible endpoint.

// --- Global race data ---
static RaceData races[MAX_RACES];       // prev, current, next
static uint8_t currentRaceIdx = 1;      // Index into races[] for current/next race
static uint8_t totalRacesLoaded = 0;
static uint16_t scheduleSeason = DEFAULT_SEASON;  // Year of the loaded schedule (from config.json)

// --- Compact full-season race list (all rounds, past and future, populated by parseSchedule) ---
struct SeasonRace {
    uint8_t  round;
    bool     isSprint;
    char     name[24];
    char     location[16];
    time_t   gpTimeUtc;
};
static SeasonRace seasonRaces[25];
static uint8_t seasonCount = 0;

// --- Post-race data ---
static RaceResult podium[MAX_PODIUM];
static StandingEntry driverStandings[MAX_STANDINGS];
static StandingEntry constructorStandings[MAX_STANDINGS];
static uint8_t podiumCount = 0;
static uint8_t driverStandingsCount = 0;
static uint8_t constructorStandingsCount = 0;
static uint8_t resultsRound = 0;        // Round the podium/standings were fetched for (0 = none)
static uint16_t resultsSeason = 0;      // Season of resultsRound - round numbers repeat every year

// --- End-of-season data: podium/standings above hold the FINAL results of finalSeason ---
static uint16_t finalSeason = 0;        // 0 = final results not loaded
static RaceData finalRace;              // Name/round of finalSeason's last race (winner screen)

// True if the podium in memory belongs to this race. A bare "results available" flag
// stayed true after the next race took over, so that race's results were never polled.
bool hasResultsFor(const RaceData& race) {
    return resultsRound != 0 && resultsRound == race.round &&
           resultsSeason == race.season && podiumCount > 0;
}

bool hasSeasonFinal(uint16_t year) {
    return year != 0 && finalSeason == year;
}

// GP start + nominal race duration: the point a GP counts as run
time_t gpFinishedUtc(time_t gpUtc) {
    return gpUtc + getSessionDurationSeconds(SESSION_GP);
}

// --- Helpers ---

static const char* sessionLabel(SessionType type) {
    switch (type) {
        case SESSION_FP1:               return "Free Practice 1";
        case SESSION_FP2:               return "Free Practice 2";
        case SESSION_FP3:               return "Free Practice 3";
        case SESSION_SPRINT_QUALIFYING: return "Sprint Qualifying";
        case SESSION_SPRINT:            return "Sprint";
        case SESSION_QUALIFYING:        return "Qualifying";
        case SESSION_GP:                return "Race";
        default:                        return "Unknown";
    }
}

// Parse ISO 8601 UTC string to time_t: "2026-03-14T01:30:00Z"
static time_t parseISO8601(const char* iso) {
    if (!iso || strlen(iso) < 19) return 0;
    tmElements_t tm;
    tm.Year   = atoi(iso) - 1970;
    tm.Month  = atoi(iso + 5);
    tm.Day    = atoi(iso + 8);
    tm.Hour   = atoi(iso + 11);
    tm.Minute = atoi(iso + 14);
    tm.Second = atoi(iso + 17);
    return makeTime(tm);
}

// Add a session to a race
static void addSession(RaceData& race, SessionType type, const char* isoTime) {
    if (!isoTime || race.sessionCount >= MAX_SESSIONS) return;
    SessionInfo& s = race.sessions[race.sessionCount];
    s.type = type;
    s.utcTime = parseISO8601(isoTime);
    strlcpy(s.label, sessionLabel(type), sizeof(s.label));
    formatLocalDay(s.utcTime, s.dayAbbrev, sizeof(s.dayAbbrev));
    formatLocalTime(s.utcTime, s.localTime, sizeof(s.localTime));
    DBG_VERBOSE("[F1]   + %s  %s %s", s.label, s.dayAbbrev, s.localTime);
    race.sessionCount++;
}

// Recalculate session times for a race after timezone change
static void updateSessionTimesForRace(RaceData& race) {
    for (uint8_t i = 0; i < race.sessionCount; i++) {
        SessionInfo& s = race.sessions[i];
        formatLocalDay(s.utcTime, s.dayAbbrev, sizeof(s.dayAbbrev));
        formatLocalTime(s.utcTime, s.localTime, sizeof(s.localTime));
    }
    DBG_INFO("[F1] Updated session times for race '%s' after timezone change", race.name);
}

// Parse the sportstimes JSON and find relevant races
bool parseSchedule(const String& json) {
    DBG_INFO("[F1] Parsing schedule JSON (%d bytes)", json.length());

    JsonDocument filter;
    JsonObject rf = filter["races"][0].to<JsonObject>();
    rf["name"]     = true;
    rf["location"] = true;
    rf["round"]    = true;
    rf["sessions"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json, DeserializationOption::Filter(filter));
    if (err) {
        DBG_ERROR("[F1] JSON parse error: %s", err.c_str());
        return false;
    }

    JsonArray racesArr = doc["races"].as<JsonArray>();
    if (racesArr.isNull() || racesArr.size() == 0) {
        DBG_ERROR("[F1] No races found in JSON");
        return false;
    }

    DBG_VERBOSE("[F1] Total races in feed: %d", racesArr.size());

    // Find the current/next race based on GP time
    time_t now = nowUTC();
    int nextIdx = -1;

    for (int i = 0; i < (int)racesArr.size(); i++) {
        const char* gpTime = racesArr[i]["sessions"]["gp"];
        time_t gp = parseISO8601(gpTime);
        // Find first race where GP hasn't happened yet (or within post-race window)
        if (gp + (POST_RACE_DAYS * 86400L) > now) {
            nextIdx = i;
            break;
        }
    }

    if (nextIdx < 0) {
        // Season is over, use last race
        nextIdx = racesArr.size() - 1;
        DBG_WARN("[F1] Season appears over, defaulting to last race");
    }

    // If the found race's GP has finished but the NEXT race is already within the
    // countdown window, advance nextIdx so the next race becomes current and the
    // post-race race becomes prev. This enables the combined race-week + results
    // rotation instead of the pure post-race rotation during the overlap period.
    // Never before the GP has run: on back-to-back weekends the next FP1 is 7 days
    // out from the Friday, and advancing then lost this race's quali/race reminders.
    time_t foundGp = parseISO8601(racesArr[nextIdx]["sessions"]["gp"]);
    if (now >= gpFinishedUtc(foundGp) && nextIdx + 1 < (int)racesArr.size()) {
        JsonObjectConst nextSessions = racesArr[nextIdx + 1]["sessions"].as<JsonObjectConst>();
        const char* nextFp1 = nextSessions["fp1"] | nextSessions["gp"] | (const char*)nullptr;
        if (nextFp1) {
            time_t nextFirst = parseISO8601(nextFp1);
            int daysToNext = daysUntilLocalDate(nextFirst);
            if (daysToNext >= 0 && daysToNext <= COUNTDOWN_WEEK_DAYS) {
                DBG_INFO("[F1] R%d is within countdown window (%d days) — advancing current to R%d",
                         racesArr[nextIdx + 1]["round"].as<int>(), daysToNext,
                         racesArr[nextIdx + 1]["round"].as<int>());
                nextIdx++;
            }
        }
    }

    // Load prev, current, next
    int indices[MAX_RACES];
    indices[0] = (nextIdx > 0) ? nextIdx - 1 : 0;           // Previous
    indices[1] = nextIdx;                                      // Current/next
    indices[2] = (nextIdx < (int)racesArr.size() - 1) ? nextIdx + 1 : nextIdx;  // Next after

    totalRacesLoaded = 0;
    for (int r = 0; r < MAX_RACES; r++) {
        JsonObject race = racesArr[indices[r]];
        RaceData& rd = races[r];
        memset(&rd, 0, sizeof(RaceData));

        strlcpy(rd.name,     race["name"]     | "Unknown", sizeof(rd.name));
        strlcpy(rd.location, race["location"] | "",        sizeof(rd.location));
        rd.round = race["round"] | 0;
        rd.season = scheduleSeason;

        JsonObjectConst sessions = race["sessions"].as<JsonObjectConst>();
        rd.isSprint = !sessions["sprint"].isNull();

        DBG_VERBOSE("[F1] R%d %s (%s%s)", rd.round, rd.name, rd.location,
                    rd.isSprint ? " - Sprint" : "");

        if (rd.isSprint) {
            addSession(rd, SESSION_FP1,               sessions["fp1"]);
            addSession(rd, SESSION_SPRINT_QUALIFYING,  sessions["sprintQualifying"]);
            addSession(rd, SESSION_SPRINT,             sessions["sprint"]);
            addSession(rd, SESSION_QUALIFYING,         sessions["qualifying"]);
            addSession(rd, SESSION_GP,                 sessions["gp"]);
        } else {
            addSession(rd, SESSION_FP1,       sessions["fp1"]);
            addSession(rd, SESSION_FP2,       sessions["fp2"]);
            addSession(rd, SESSION_FP3,       sessions["fp3"]);
            addSession(rd, SESSION_QUALIFYING, sessions["qualifying"]);
            addSession(rd, SESSION_GP,         sessions["gp"]);
        }

        // Set first/last session times
        if (rd.sessionCount > 0) {
            rd.firstSessionUtc = rd.sessions[0].utcTime;
            rd.gpTimeUtc = rd.sessions[rd.sessionCount - 1].utcTime;
        }
        totalRacesLoaded++;
    }

    // Determine if races[1] is in its post-race window (helps label the log correctly)
    bool r1InPostRace = (races[1].gpTimeUtc > 0 &&
                         now >= gpFinishedUtc(races[1].gpTimeUtc) &&
                         (now - races[1].gpTimeUtc) < (POST_RACE_DAYS * 86400L));

    DBG_INFO("[F1] Loaded %d races. %s: R%d %s (%s)",
             totalRacesLoaded,
             r1InPostRace ? "Post-Race" : "Current",
             races[1].round, races[1].name,
             races[1].isSprint ? "Sprint weekend" : "Standard weekend");

    // Log first session and GP timing for races[1] (current/post-race)
    if (races[1].sessionCount > 0) {
        char firstLocal[48];
        char gpLocal[48];
        formatLocalFullDate(races[1].firstSessionUtc, firstLocal, sizeof(firstLocal));
        formatLocalFullDate(races[1].gpTimeUtc, gpLocal, sizeof(gpLocal));
        DBG_INFO("[F1] %s race first session (UTC): %ld",
                 r1InPostRace ? "Post-Race" : "Current", (long)races[1].firstSessionUtc);
        DBG_INFO("[F1] %s race first session (local): %s",
                 r1InPostRace ? "Post-Race" : "Current", firstLocal);
        DBG_INFO("[F1] %s race GP (local): %s",
                 r1InPostRace ? "Post-Race" : "Current", gpLocal);
    }

    // Log next race timing (races[2]) — the upcoming event to count down to
    if (races[2].round != races[1].round && races[2].sessionCount > 0) {
        char nextFirst[48];
        char nextGP[48];
        formatLocalFullDate(races[2].firstSessionUtc, nextFirst, sizeof(nextFirst));
        formatLocalFullDate(races[2].gpTimeUtc, nextGP, sizeof(nextGP));
        DBG_INFO("[F1] Next Race: R%d %s (%s)", races[2].round, races[2].name,
                 races[2].isSprint ? "Sprint weekend" : "Standard weekend");
        DBG_INFO("[F1] Next race first session (local): %s", nextFirst);
        DBG_INFO("[F1] Next race GP (local): %s", nextGP);
    }

    // Populate compact full-season list (completed rounds included for the web UI calendar)
    seasonCount = 0;
    for (int i = 0; i < (int)racesArr.size() && seasonCount < 25; i++) {
        JsonObject r = racesArr[i];
        SeasonRace& ur = seasonRaces[seasonCount];
        ur.round    = r["round"] | 0;
        JsonObjectConst upcomingSessions = r["sessions"].as<JsonObjectConst>();
        ur.isSprint = !upcomingSessions["sprint"].isNull();
        strlcpy(ur.name,     r["name"]     | "Unknown", sizeof(ur.name));
        strlcpy(ur.location, r["location"] | "",        sizeof(ur.location));
        ur.gpTimeUtc = parseISO8601(upcomingSessions["gp"]);
        seasonCount++;
    }
    DBG_INFO("[F1] %u season races: %d (next: R%d)", scheduleSeason, seasonCount,
             racesArr[nextIdx]["round"].as<int>());
    return true;
}

// --- Season state ---

// True once the loaded season's final GP has run
bool scheduleSeasonFinished() {
    return seasonCount > 0 &&
           nowUTC() >= gpFinishedUtc(seasonRaces[seasonCount - 1].gpTimeUtc);
}

// Off-season: the year whose final results the display shows, 0 when in season.
// Either the loaded season is over (next calendar not out yet), or the next season is
// loaded but its first race week hasn't begun - then the previous year is shown.
uint16_t offSeasonYear() {
    if (seasonCount == 0) return 0;
    if (scheduleSeasonFinished()) return scheduleSeason;
    if (races[1].round == seasonRaces[0].round && races[1].firstSessionUtc > 0 &&
        daysUntilLocalDate(races[1].firstSessionUtc) > COUNTDOWN_WEEK_DAYS) {
        return scheduleSeason - 1;
    }
    return 0;
}

// GET a season's schedule JSON. Returns the HTTP code (404 = not published yet).
static int downloadSchedule(uint16_t year, String& json) {
    char url[96];
    snprintf(url, sizeof(url), SCHEDULE_URL_FMT, year);
    WiFiClientSecure client;
    client.setInsecure();  // Skip cert verification for GitHub raw

    HTTPClient http;
    http.begin(client, url);
    http.setTimeout(15000);
    int code = http.GET();
    if (code == 200) json = http.getString();
    http.end();
    return code;
}

// Fetch schedule from GitHub
bool fetchSchedule() {
    DBG_INFO("[F1] Fetching %u schedule from GitHub...", scheduleSeason);
    String json;
    int code = downloadSchedule(scheduleSeason, json);
    if (code != 200) {
        DBG_WARN("[F1] Schedule fetch HTTP %d", code);
        return false;
    }
    DBG_INFO("[F1] Schedule received (%d bytes)", json.length());

    // Parse first: a truncated or malformed 200 must not replace a good /races.json.
    // parseSchedule() leaves the loaded races untouched when it returns false.
    if (!parseSchedule(json)) {
        DBG_WARN("[F1] Downloaded schedule rejected - keeping the cached copy");
        return false;
    }
    cacheSchedule(json);
    return true;
}

// Off-season: look for next year's calendar on the feed. When it is there (and has GP
// times), it becomes the loaded schedule and the cache. The caller persists the season.
bool fetchNextSeasonSchedule() {
    uint16_t next = scheduleSeason + 1;
    DBG_INFO("[F1] Checking for the %u calendar...", next);
    String json;
    int code = downloadSchedule(next, json);
    if (code == 404) {
        DBG_INFO("[F1] %u calendar not published yet", next);
        return false;
    }
    if (code != 200) {
        DBG_WARN("[F1] %u calendar check HTTP %d", next, code);
        return false;
    }

    // Validate before switching: a placeholder file without GP times must not replace
    // a good schedule (parseSchedule only rejects unparsable or empty feeds).
    JsonDocument filter;
    filter["races"][0]["sessions"]["gp"] = true;
    JsonDocument doc;
    if (deserializeJson(doc, json, DeserializationOption::Filter(filter)) ||
        doc["races"].size() == 0 ||
        parseISO8601(doc["races"][0]["sessions"]["gp"] | (const char*)nullptr) == 0) {
        DBG_WARN("[F1] %u calendar present but has no GP times yet", next);
        return false;
    }

    uint16_t prev = scheduleSeason;
    scheduleSeason = next;
    if (!parseSchedule(json)) {
        scheduleSeason = prev;
        return false;
    }
    cacheSchedule(json);
    DBG_INFO("[F1] %u calendar published - %d races, now the active season", next, seasonCount);
    return true;
}

// Load schedule from cache
bool loadScheduleFromCache() {
    DBG_INFO("[F1] Loading schedule from cache");
    String json = loadCachedSchedule();
    if (json.isEmpty()) {
        DBG_WARN("[F1] No cached schedule available");
        return false;
    }
    return parseSchedule(json);
}

// Fetch race results from Jolpica API. round 0 = the season's last race ("last");
// info (optional) receives that race's season, round and name.
bool fetchRaceResults(uint16_t season, uint8_t round, RaceData* info = nullptr) {
    DBG_INFO("[F1] Fetching %u results for R%d", season, round);
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    char base[48];
    snprintf(base, sizeof(base), JOLPICA_URL_FMT, season);
    char roundStr[8];
    if (round) snprintf(roundStr, sizeof(roundStr), "%u", round);
    else       strlcpy(roundStr, "last", sizeof(roundStr));
    char url[128];
    snprintf(url, sizeof(url), "%s/%s/results.json?limit=%d", base, roundStr, MAX_PODIUM);
    http.begin(client, url);
    http.setTimeout(10000);
    int code = http.GET();

    if (code != 200) {
        DBG_WARN("[F1] Race results HTTP %d", code);
        http.end();
        return false;
    }

    String json = http.getString();
    http.end();

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    if (err) {
        DBG_ERROR("[F1] Results parse error: %s", err.c_str());
        return false;
    }

    JsonObject raceObj = doc["MRData"]["RaceTable"]["Races"][0];
    JsonArray results = raceObj["Results"];
    if (results.isNull() || results.size() == 0) {
        DBG_WARN("[F1] No results data in response (race may still be running)");
        return false;
    }

    if (info) {
        memset(info, 0, sizeof(RaceData));
        info->season = season;
        info->round  = raceObj["round"].as<int>();
        // Jolpica says "Abu Dhabi Grand Prix"; the schedule feed (and every screen) says "Abu Dhabi"
        strlcpy(info->name, raceObj["raceName"] | "", sizeof(info->name));
        char* gp = strstr(info->name, " Grand Prix");
        if (gp) *gp = '\0';
        strlcpy(info->location, raceObj["Circuit"]["Location"]["locality"] | "", sizeof(info->location));
    }

    podiumCount = 0;
    for (JsonObject r : results) {
        if (podiumCount >= MAX_PODIUM) break;
        RaceResult& p = podium[podiumCount];
        p.position = r["position"].as<int>();
        strlcpy(p.driverCode, r["Driver"]["code"] | "???", sizeof(p.driverCode));
        snprintf(p.driverName, sizeof(p.driverName), "%s %s",
                 r["Driver"]["givenName"] | "",
                 r["Driver"]["familyName"] | "");
        strlcpy(p.constructor, r["Constructor"]["name"] | "", sizeof(p.constructor));
        podiumCount++;
    }

    DBG_INFO("[F1] Podium: P1=%s  P2=%s  P3=%s",
             podium[0].driverCode,
             podiumCount > 1 ? podium[1].driverCode : "-",
             podiumCount > 2 ? podium[2].driverCode : "-");
    return podiumCount > 0;
}

// Fetch driver standings from Jolpica API. expectRound != 0: fail unless the standings
// are after that round (they can lag the race result by a few hours).
bool fetchDriverStandings(uint16_t season, uint8_t expectRound = 0) {
    DBG_INFO("[F1] Fetching %u driver standings", season);
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    char base[48];
    snprintf(base, sizeof(base), JOLPICA_URL_FMT, season);
    char url[128];
    snprintf(url, sizeof(url), "%s/driverstandings.json?limit=%d", base, STANDINGS_TOP_N);
    http.begin(client, url);
    http.setTimeout(10000);
    int code = http.GET();

    if (code != 200) {
        DBG_WARN("[F1] Driver standings HTTP %d", code);
        http.end();
        return false;
    }

    String json = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, json)) {
        DBG_ERROR("[F1] Driver standings parse error");
        return false;
    }

    JsonObject list = doc["MRData"]["StandingsTable"]["StandingsLists"][0];
    JsonArray standings = list["DriverStandings"];
    if (standings.isNull()) {
        DBG_WARN("[F1] No driver standings in response");
        return false;
    }
    if (expectRound && list["round"].as<int>() != expectRound) {
        DBG_WARN("[F1] Driver standings are after R%d, waiting for R%d",
                 list["round"].as<int>(), expectRound);
        return false;
    }

    driverStandingsCount = 0;
    for (JsonObject s : standings) {
        if (driverStandingsCount >= STANDINGS_TOP_N || driverStandingsCount >= MAX_STANDINGS) break;
        StandingEntry& e = driverStandings[driverStandingsCount];
        e.position = s["position"].as<int>();
        e.points   = (uint16_t)(s["points"].as<float>());
        e.wins     = s["wins"].as<int>();
        strlcpy(e.code, s["Driver"]["code"] | "???", sizeof(e.code));
        snprintf(e.name, sizeof(e.name), "%s %s",
                 s["Driver"]["givenName"] | "",
                 s["Driver"]["familyName"] | "");
        driverStandingsCount++;
    }

    DBG_INFO("[F1] Driver standings Top %d: %d entries. P1: %s (%d pts)",
             STANDINGS_TOP_N,
             driverStandingsCount,
             driverStandingsCount > 0 ? driverStandings[0].code : "?",
             driverStandingsCount > 0 ? driverStandings[0].points : 0);
    return driverStandingsCount > 0;
}

// Fetch constructor standings from Jolpica API. expectRound != 0: fail unless the standings
// are after that round (they can lag the race result by a few hours).
bool fetchConstructorStandings(uint16_t season, uint8_t expectRound = 0) {
    DBG_INFO("[F1] Fetching %u constructor standings", season);
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    char base[48];
    snprintf(base, sizeof(base), JOLPICA_URL_FMT, season);
    char url[128];
    snprintf(url, sizeof(url), "%s/constructorstandings.json?limit=%d", base, STANDINGS_TOP_N);
    http.begin(client, url);
    http.setTimeout(10000);
    int code = http.GET();

    if (code != 200) {
        DBG_WARN("[F1] Constructor standings HTTP %d", code);
        http.end();
        return false;
    }

    String json = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, json)) {
        DBG_ERROR("[F1] Constructor standings parse error");
        return false;
    }

    JsonObject list = doc["MRData"]["StandingsTable"]["StandingsLists"][0];
    JsonArray standings = list["ConstructorStandings"];
    if (standings.isNull()) {
        DBG_WARN("[F1] No constructor standings in response");
        return false;
    }
    if (expectRound && list["round"].as<int>() != expectRound) {
        DBG_WARN("[F1] Constructor standings are after R%d, waiting for R%d",
                 list["round"].as<int>(), expectRound);
        return false;
    }

    constructorStandingsCount = 0;
    for (JsonObject s : standings) {
        if (constructorStandingsCount >= STANDINGS_TOP_N || constructorStandingsCount >= MAX_STANDINGS) break;
        StandingEntry& e = constructorStandings[constructorStandingsCount];
        e.position = s["position"].as<int>();
        e.points   = (uint16_t)(s["points"].as<float>());
        e.wins     = s["wins"].as<int>();
        strlcpy(e.name, s["Constructor"]["name"] | "???", sizeof(e.name));
        strlcpy(e.code, "", sizeof(e.code));  // No code for constructors
        constructorStandingsCount++;
    }

    DBG_INFO("[F1] Constructor standings Top %d: %d entries. P1: %s (%d pts)",
             STANDINGS_TOP_N,
             constructorStandingsCount,
             constructorStandingsCount > 0 ? constructorStandings[0].name : "?",
             constructorStandingsCount > 0 ? constructorStandings[0].points : 0);
    return constructorStandingsCount > 0;
}

// Get the current race data
RaceData& getCurrentRace() {
    return races[currentRaceIdx];
}

// Get the previous race data (used for results display during combined race-week mode)
RaceData& getPrevRace() {
    return races[0];
}

// Get the next race data
RaceData& getNextRace() {
    return races[2];
}
