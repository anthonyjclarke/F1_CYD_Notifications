// Renders every TFT screen with the firmware's own drawing code into raw RGB565
// files. Data is real: the 2027 Bahrain sprint weekend (sportstimes) and the
// 2026 final results/standings (Jolpica, as captured from the device).
#include "f1_data.h"
#include "display_states.h"
#include <cstdlib>
#include <fstream>
#include <string>

static std::string outDir;

static void dump(const std::string& name) {
    std::ofstream out(outDir + "/" + name + ".rgb565", std::ios::binary);
    out.write(reinterpret_cast<const char*>(tft.pixels.data()), tft.pixels.size() * 2);
}

static time_t utc(int y, int mo, int d, int h, int mi) {
    std::tm t = {};
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi;
    return timegm(&t);
}

static void addSession(RaceData& r, SessionType type, const char* label, time_t when) {
    SessionInfo& s = r.sessions[r.sessionCount++];
    s.type = type;
    s.utcTime = when;
    strlcpy(s.label, label, sizeof(s.label));
    formatLocalDay(when, s.dayAbbrev, sizeof(s.dayAbbrev));
    formatLocalTime(when, s.localTime, sizeof(s.localTime));
}

static RaceData bahrain2027() {
    RaceData r = {};
    strlcpy(r.name, "Bahrain", sizeof(r.name));
    strlcpy(r.location, "Sakhir", sizeof(r.location));
    r.season = 2027; r.round = 1; r.isSprint = true;
    addSession(r, SESSION_FP1, "Free Practice 1", utc(2027, 3, 12, 11, 30));
    addSession(r, SESSION_SPRINT_QUALIFYING, "Sprint Qualifying", utc(2027, 3, 12, 15, 30));
    addSession(r, SESSION_SPRINT, "Sprint", utc(2027, 3, 13, 12, 0));
    addSession(r, SESSION_QUALIFYING, "Qualifying", utc(2027, 3, 13, 16, 0));
    addSession(r, SESSION_GP, "Race", utc(2027, 3, 14, 15, 0));
    r.firstSessionUtc = r.sessions[0].utcTime;
    r.gpTimeUtc = r.sessions[4].utcTime;
    return r;
}

static RaceData abuDhabi2026() {
    RaceData r = {};
    strlcpy(r.name, "Abu Dhabi", sizeof(r.name));
    strlcpy(r.location, "Yas Marina", sizeof(r.location));
    r.season = 2026; r.round = 23;
    r.gpTimeUtc = utc(2026, 12, 6, 13, 0);
    r.firstSessionUtc = r.gpTimeUtc - 2 * 86400;
    return r;
}

static void setResults() {
    const char* podiumRows[][2] = {
        {"Max Verstappen", "Red Bull"}, {"Oscar Piastri", "McLaren"},
        {"Andrea Kimi Antonelli", "Mercedes"}, {"George Russell", "Mercedes"},
        {"Lando Norris", "McLaren"}};
    podiumCount = 5;
    for (int i = 0; i < 5; ++i) {
        strlcpy(podium[i].driverName, podiumRows[i][0], sizeof(podium[i].driverName));
        strlcpy(podium[i].constructor, podiumRows[i][1], sizeof(podium[i].constructor));
        podium[i].position = i + 1;
    }
    struct Row { const char* name; uint16_t pts; uint8_t wins; };
    const Row drivers[] = {{"Andrea Kimi Antonelli", 442, 10}, {"Max Verstappen", 341, 0},
        {"George Russell", 294, 0}, {"Lando Norris", 284, 0}, {"Lewis Hamilton", 283, 0},
        {"Charles Leclerc", 262, 0}, {"Oscar Piastri", 200, 0}, {"Isack Hadjar", 130, 0}};
    const Row teams[] = {{"Mercedes", 736, 13}, {"Ferrari", 545, 0}, {"Red Bull", 485, 0},
        {"McLaren", 484, 0}, {"RB F1 Team", 116, 0}, {"Alpine F1 Team", 89, 0},
        {"Haas F1 Team", 32, 0}, {"Audi", 29, 0}};
    driverStandingsCount = constructorStandingsCount = 8;
    for (int i = 0; i < 8; ++i) {
        StandingEntry& d = driverStandings[i];
        strlcpy(d.name, drivers[i].name, sizeof(d.name));
        d.points = drivers[i].pts; d.wins = drivers[i].wins; d.position = i + 1;
        StandingEntry& t = constructorStandings[i];
        strlcpy(t.name, teams[i].name, sizeof(t.name));
        t.points = teams[i].pts; t.wins = teams[i].wins; t.position = i + 1;
    }
    resultsRound = 23;
    resultsSeason = 2026;
}

// Draw the car pass frame by frame (for animated previews), keeping one still.
static void animate(const std::string& name, uint32_t stillMs) {
    for (uint32_t t = 0; t < ON_NOW_ANIMATION_MS; t += ON_NOW_FRAME_MS) {
        raceAnimation.start(0);
        raceAnimation.update(tft, t);
        char buf[16];
        snprintf(buf, sizeof(buf), "_%03u", (unsigned)(t / ON_NOW_FRAME_MS));
        dump(name + buf);
    }
    raceAnimation.start(0);
    raceAnimation.update(tft, stillMs);
    dump(name);
    raceAnimation.stop();
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    outDir = argv[1];
    fakeLocalOffset = 11 * 3600;  // Australia/Sydney (AEDT), the device's zone
    setResults();

    // Boot
    drawSplashScreen();
    dump("01_boot_splash");
    drawStartupScreen();
    animate("02_startup", 2600);

    // Race week: Bahrain 2027 (sprint weekend)
    RaceData bahrain = bahrain2027();
    races[1] = bahrain;
    fakeUtc = utc(2027, 3, 9, 0, 0);  // Tue 9 Mar, 11:00 Sydney
    CountdownTarget target = getCountdownTarget(bahrain);
    Countdown cd = getCountdownWithSession(target.utcTime, target.sessionType);
    drawCountdown(bahrain, cd);
    dump("03_race_week_countdown");
    drawEventDetails(bahrain);
    dump("04_race_details");
    drawScheduleTable(bahrain);
    dump("05_race_schedule");

    fakeUtc = utc(2027, 3, 12, 9, 15);  // 2 h 15 m before FP1
    target = getCountdownTarget(bahrain);
    cd = getCountdownWithSession(target.utcTime, target.sessionType);
    drawCountdown(bahrain, cd);
    dump("06_session_starting_soon");

    fakeUtc = utc(2027, 3, 12, 11, 50);  // FP1 running
    target = getCountdownTarget(bahrain);
    cd = getCountdownWithSession(target.utcTime, target.sessionType);
    drawCountdown(bahrain, cd);
    animate("07_session_on_now", 2600);

    // Post-race: Abu Dhabi 2026 (the season finale)
    RaceData abuDhabi = abuDhabi2026();
    drawRaceWinner(abuDhabi);
    dump("08_race_result");
    drawDriverStandings();
    dump("09_driver_standings");
    drawConstructorStandings();
    dump("10_constructor_standings");

    // Off-season, as on the device on 17 Dec 2026 (2027 calendar already published)
    finalSeason = 2026;
    finalRace = abuDhabi;
    scheduleSeason = 2027;
    seasonCount = 24;
    fakeUtc = utc(2026, 12, 17, 0, 0);  // 11:00 Sydney
    drawSeasonChampions(2026);
    dump("11_season_champions");
    drawDriverStandings("FINAL DRIVER STANDINGS");
    dump("12_final_driver_standings");
    drawConstructorStandings("FINAL CONSTRUCTOR STANDINGS");
    dump("13_final_constructor_standings");
    drawSeasonNext(2026);
    dump("14_next_season");

    // Off-season before the next calendar is published
    scheduleSeason = 2026;
    races[1] = abuDhabi;
    drawSeasonNext(2026);
    dump("15_next_season_unpublished");

    drawAdminResetScreen(false);
    dump("16_reset_web_login");
    return 0;
}
