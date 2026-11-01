"""Adapt synthetic JSON inputs to the host display model, without parsing firmware JSON."""

from datetime import datetime
import json
from pathlib import Path

FIXTURES = Path(__file__).resolve().parents[1] / "fixtures"
SESSIONS = {
    "fp1": "SESSION_FP1",
    "fp2": "SESSION_FP2",
    "fp3": "SESSION_FP3",
    "sprintQualifying": "SESSION_SPRINT_QUALIFYING",
    "sprint": "SESSION_SPRINT",
    "qualifying": "SESSION_QUALIFYING",
    "gp": "SESSION_GP",
}


def epoch(value):
    return int(datetime.fromisoformat(value.replace("Z", "+00:00")).timestamp())


def write_fixture_header(destination):
    cases = json.loads((FIXTURES / "cases.json").read_text())
    output = ["static void runFixtureCases() {",
              "    time_t savedUtc = fakeUtc;",
              "    long savedOffset = fakeLocalOffset;"]
    for case in cases:
        schedule = json.loads((FIXTURES / case["schedule"]).read_text())["races"]
        output += ["    {", f"        // {case['id']}", "        RaceData race = {};",
                   f"        fakeUtc = {epoch(case['at'])};",
                   f"        fakeLocalOffset = {case['utc_offset_seconds']};",
                   f"        seasonCount = {len(schedule)};"]
        for index, race in enumerate(schedule):
            output.append(f"        seasonRaces[{index}].gpTimeUtc = {epoch(race['sessions']['gp'])};")
        if schedule:
            race = schedule[case["current_index"]]
            output += [f"        race.round = {race['round']};",
                       f"        race.isSprint = {'true' if 'sprint' in race['sessions'] else 'false'};",
                       f"        race.gpTimeUtc = {epoch(race['sessions']['gp'])};"]
            for index, (name, value) in enumerate(race["sessions"].items()):
                output += [f"        race.sessions[{index}].type = {SESSIONS[name]};",
                           f"        race.sessions[{index}].utcTime = {epoch(value)};"]
            output += [f"        race.sessionCount = {len(race['sessions'])};",
                       "        race.firstSessionUtc = race.sessions[0].utcTime;"]
        checks = [f"determinePhase(race) == {case['expected_phase']}"]
        if "target" in case:
            output += ["        auto target = getCountdownTarget(race);",
                       "        auto countdown = getCountdownWithSession(target.utcTime, target.sessionType);"]
            checks += [f"target.utcTime == {epoch(case['target'])}",
                       f"countdown.isOnNow == {'true' if case['live'] else 'false'}"]
        output += ["        if (!(" + " && ".join(checks) + ")) {",
                   f"            std::cerr << \"FAIL fixture: {case['id']}\\n\";",
                   "            std::abort();", "        }", "    }"]
    output += ["    fakeUtc = savedUtc;", "    fakeLocalOffset = savedOffset;",
               "    seasonCount = 0;",
               f"    std::cout << \"PASS: {len(cases)} baseline phase/time fixtures "
               "(including two known findings)\\n\";", "}"]
    destination.write_text("\n".join(output) + "\n")
