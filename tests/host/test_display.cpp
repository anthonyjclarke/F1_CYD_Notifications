#include "f1_data.h"
#include "display_states.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include "baseline_fixtures.h"

static bool drew(const char* text) {
    return std::find(tft.labels.begin(), tft.labels.end(), text) != tft.labels.end();
}

static RaceData makeRace(time_t gp) {
    RaceData race = {};
    strlcpy(race.name, "Test Grand Prix", sizeof(race.name));
    strlcpy(race.location, "Test circuit", sizeof(race.location));
    race.round = 10;
    race.gpTimeUtc = gp;
    race.firstSessionUtc = gp - 2 * 86400;
    race.sessionCount = 1;
    race.sessions[0].type = SESSION_GP;
    race.sessions[0].utcTime = gp;
    return race;
}

int main(int argc, char** argv) {
    runFixtureCases();
    time_t gp = fakeUtc;
    races[1] = makeRace(gp);
    RaceData& race = getCurrentRace();

    // GP starts in race-week mode; only its nominal end starts post-race.
    fakeUtc = gp - 1;
    assert(determinePhase(race) == STATE_RACE_WEEK_COUNTDOWN);
    fakeUtc = gp;
    assert(determinePhase(race) == STATE_RACE_WEEK_COUNTDOWN);
    fakeUtc = gp + 7199;
    assert(determinePhase(race) == STATE_RACE_WEEK_COUNTDOWN);
    fakeUtc = gp + 7200;
    assert(determinePhase(race) == STATE_POST_RACE_WINNER);

    // Every supported session uses its own nominal live window.
    for (int type = SESSION_FP1; type <= SESSION_GP; ++type) {
        race.sessions[0].type = static_cast<SessionType>(type);
        uint16_t duration = getSessionDurationSeconds(race.sessions[0].type);
        fakeUtc = gp + duration - 1;
        assert(getCountdownTarget(race).utcTime == gp);
        assert(getCountdownWithSession(gp, race.sessions[0].type).isOnNow);
        fakeUtc = gp + duration;
        assert(!getCountdownWithSession(gp, race.sessions[0].type).isOnNow);
    }

    // The start date can differ from today's local date while still live.
    fakeLocalOffset = 11 * 3600;
    race = makeRace(gp + 12 * 3600 + 30 * 60);  // 23:30 local
    fakeUtc = race.gpTimeUtc + 3600;            // 00:30 local tomorrow
    assert(!isSameLocalDay(fakeUtc, race.gpTimeUtc));
    assert(getCountdownTarget(race).utcTime == race.gpTimeUtc);
    assert(getCountdownWithSession(race.gpTimeUtc, SESSION_GP).isOnNow);

    race = makeRace(gp);
    fakeLocalOffset = 0;
    fakeUtc = gp + 100;
    fakeMillis = 10000;
    currentDisplayState = STATE_RACE_WEEK_COUNTDOWN;
    lastDisplayChange = fakeMillis;
    requestRedraw();
    updateDisplay(race);
    assert(raceAnimation.isActive());
    assert(tft.imageRows == 56);
    int fullRedraws = tft.fills;

    // A normal one-second update and an explicit redraw cannot restart the pass.
    fakeMillis += 1000;
    updateDisplay(race);
    assert(tft.fills == fullRedraws);
    requestRedraw();
    fakeMillis += 1000;
    updateDisplay(race);
    fakeMillis = 14199;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    fakeMillis = 14200;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_EVENT_DETAILS);
    assert(!raceAnimation.isActive());
    assert(std::find(tft.labels.begin(), tft.labels.end(), "RACE DETAILS") != tft.labels.end());

    // Re-entering starts a fresh pass.
    currentDisplayState = STATE_RACE_WEEK_COUNTDOWN;
    requestRedraw();
    updateDisplay(race);
    assert(raceAnimation.isActive());

    // A live session ending during a pass cancels it for post-race immediately.
    currentDisplayState = STATE_RACE_WEEK_COUNTDOWN;
    requestRedraw();
    updateDisplay(race);
    fakeUtc = gp + 7200;
    updateDisplay(race);
    assert(currentDisplayState == STATE_POST_RACE_WINNER);
    assert(!raceAnimation.isActive());

    // Countdown -> event details -> schedule still uses normal timed rotation.
    fakeUtc = gp - 3600;
    fakeMillis = 30000;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    assert(!raceAnimation.isActive());
    fakeMillis += DISPLAY_ROTATE_MS;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_EVENT_DETAILS);
    fakeMillis += DISPLAY_ROTATE_MS;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_SCHEDULE);

    // A late live transition owns its full duration beyond the old 8s deadline.
    currentDisplayState = STATE_RACE_WEEK_COUNTDOWN;
    lastDisplayChange = fakeMillis;
    requestRedraw();
    updateDisplay(race);
    fakeMillis += DISPLAY_ROTATE_MS - 1000;
    fakeUtc = gp;
    updateDisplay(race);
    assert(raceAnimation.isActive());
    fakeMillis += 1000;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);

    // The boot intro survives redraw requests and millis rollover. Its exit
    // clears partial-update state and starts a fresh normal rotation interval.
    fakeUtc = gp - 3600;
    fakeMillis = UINT32_MAX - 1000;
    uint32_t introStart = fakeMillis;
    displayPartialUpdate = true;
    tft.labels.clear();
    startStartupDisplay();
    assert(startupDisplayActive);
    assert(drew("2027 SEASON"));  // release marker from DEFAULT_SEASON
    fullRedraws = tft.fills;
    int introRows = tft.imageRows;
    updateDisplay(race);
    assert(tft.imageRows == introRows + 56);
    requestRedraw();
    fakeMillis = introStart + ON_NOW_ANIMATION_MS - 1;
    updateDisplay(race);
    assert(startupDisplayActive);
    assert(tft.fills == fullRedraws);
    fakeMillis = introStart + ON_NOW_ANIMATION_MS;
    updateDisplay(race);
    assert(!startupDisplayActive && !raceAnimation.isActive());
    assert(!displayPartialUpdate);
    assert(tft.fills == fullRedraws + 1);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    fakeMillis += DISPLAY_ROTATE_MS - 1;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    ++fakeMillis;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_EVENT_DETAILS);

    // If boot ends during a live session, the regular live pass starts fresh.
    fakeUtc = gp;
    startStartupDisplay();
    fakeMillis += ON_NOW_ANIMATION_MS;
    updateDisplay(race);
    assert(!startupDisplayActive && raceAnimation.isActive());
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    fakeMillis += ON_NOW_ANIMATION_MS - 1;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    ++fakeMillis;
    updateDisplay(race);
    assert(currentDisplayState == STATE_RACE_WEEK_EVENT_DETAILS);

    // A GP ending during the intro selects post-race at completion.
    fakeUtc = gp + 7199;
    startStartupDisplay();
    fakeUtc = gp + 7200;
    updateDisplay(race);
    assert(startupDisplayActive);
    fakeMillis += ON_NOW_ANIMATION_MS;
    updateDisplay(race);
    assert(!startupDisplayActive && !raceAnimation.isActive());
    assert(currentDisplayState == STATE_POST_RACE_WINNER);

    // Off-season: the last GP of the loaded season has run, final results not loaded yet.
    // One static screen - no rotation, and the 1 s tick redraws nothing on the same day.
    seasonCount = 1;
    seasonRaces[0].round = race.round;
    seasonRaces[0].gpTimeUtc = gp;
    scheduleSeason = 2026;
    race.season = 2026;
    fakeUtc = gp + 7200;
    assert(offSeasonYear() == 2026);
    assert(determinePhase(race) == STATE_SEASON_NEXT);
    updateDisplay(race);
    assert(currentDisplayState == STATE_SEASON_NEXT);
    assert(drew("2026 SEASON COMPLETE") && drew("Final results loading..."));
    int offSeasonFills = tft.fills;
    for (int i = 0; i < 25; ++i) {
        fakeMillis += 1000;
        updateDisplay(race);
    }
    assert(currentDisplayState == STATE_SEASON_NEXT && tft.fills == offSeasonFills);

    // Final results loaded: champions → final race → final standings → next season → champions.
    finalSeason = 2026;
    finalRace = race;
    resultsRound = race.round;
    resultsSeason = 2026;
    podiumCount = driverStandingsCount = constructorStandingsCount = 1;
    strlcpy(driverStandings[0].name, "Test Champion", sizeof(driverStandings[0].name));
    strlcpy(constructorStandings[0].name, "Test Team", sizeof(constructorStandings[0].name));
    assert(determinePhase(race) == STATE_SEASON_CHAMPIONS);
    const DisplayState offSeasonOrder[] = {STATE_SEASON_CHAMPIONS, STATE_POST_RACE_WINNER,
        STATE_POST_RACE_DRIVERS, STATE_POST_RACE_CONSTRUCTORS, STATE_SEASON_NEXT,
        STATE_SEASON_CHAMPIONS};
    tft.labels.clear();
    for (DisplayState expected : offSeasonOrder) {
        fakeMillis += POST_RACE_ROTATE_MS;
        updateDisplay(race);
        assert(currentDisplayState == expected);
    }
    assert(drew("2026 WORLD CHAMPIONS") && drew("Test Champion") && drew("Test Team"));
    assert(drew("FINAL DRIVER STANDINGS") && drew("FINAL CONSTRUCTOR STANDINGS"));
    assert(!drew("Results pending..."));  // final race podium belongs to finalRace

    // Next calendar published: 2027 loaded, opener > 7 days out - still 2026's off-season.
    scheduleSeason = 2027;
    RaceData opener = makeRace(gp + 90 * 86400L);
    opener.round = 1;
    opener.season = 2027;
    races[0] = races[1] = opener;
    seasonRaces[0].round = 1;
    seasonRaces[0].gpTimeUtc = opener.gpTimeUtc;
    resultsRound = 1;                    // same round number, other season
    assert(!hasResultsFor(opener));
    resultsRound = race.round;
    fakeUtc = opener.firstSessionUtc - 8 * 86400L;
    assert(offSeasonYear() == 2026);
    assert(determinePhase(races[1]) == STATE_SEASON_CHAMPIONS);
    tft.labels.clear();
    drawSeasonNext(2026);
    assert(drew("2027 SEASON - 1 RACES") && drew("8") && drew("DAYS TO FIRST PRACTICE"));

    // Opener's race week begins: normal race-week rotation takes over.
    fakeUtc = opener.firstSessionUtc - 7 * 86400L;
    assert(offSeasonYear() == 0);
    assert(determinePhase(races[1]) == STATE_RACE_WEEK_COUNTDOWN);
    updateDisplay(races[1]);
    assert(currentDisplayState == STATE_RACE_WEEK_COUNTDOWN);
    seasonCount = 0;

    // Real framebuffer composition: clipped edges, cadence, byte-order restore,
    // no leftover car/smoke, single completion, and uint32 millis wraparound.
    TFT_eSPI frame;
    RaceAnimation animation;
    uint32_t start = UINT32_MAX - 100;
    animation.start(start);
    assert(!animation.update(frame, start));
    int rows = frame.imageRows;
    assert(!animation.update(frame, start + 1));
    assert(frame.imageRows == rows);
    assert(!frame.getSwapBytes());
    std::ofstream preview;
    if (argc > 1) preview.open(argv[1], std::ios::binary);
    bool sawCar = false, sawSmoke = false;
    for (uint32_t elapsed = ON_NOW_FRAME_MS; elapsed < ON_NOW_ANIMATION_MS;
         elapsed += ON_NOW_FRAME_MS) {
        assert(!animation.update(frame, start + elapsed));
        for (int y = 94; y < 150; ++y) {
            for (int x = 0; x < SCREEN_WIDTH; ++x) {
                uint16_t pixel = frame.pixels[y * SCREEN_WIDTH + x];
                sawCar |= pixel == frame.color565(255, 40, 32);  // Bright red bodywork
                sawSmoke |= pixel == frame.color565(150, 150, 150);
                if (preview.is_open()) {
                    char rgb[] = {char(((pixel >> 11) & 31) * 255 / 31),
                                  char(((pixel >> 5) & 63) * 255 / 63),
                                  char((pixel & 31) * 255 / 31)};
                    preview.write(rgb, 3);
                }
            }
        }
    }
    assert(sawCar && sawSmoke);
    for (int y = 94; y < 150; ++y)
        for (int x = 0; x < SCREEN_WIDTH; ++x)
            assert(frame.pixels[y * SCREEN_WIDTH + x] == (y == 136 ? COLOR_GRID : COLOR_BG));
    assert(animation.update(frame, start + ON_NOW_ANIMATION_MS));
    assert(!animation.update(frame, start + ON_NOW_ANIMATION_MS + 1));
    std::cout << "PASS: GP timing, midnight, redraws, completion, phase change, "
                 "normal rotation, late start, startup transitions, off-season, frame composition "
                 "and millis wraparound\n";
}
