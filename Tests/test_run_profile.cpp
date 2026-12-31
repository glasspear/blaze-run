#include <cassert>
#include <cstdio>
#include <cstring>

#include "RunProfile.hpp"

int main()
{
    const char* sample = R"({
        "schema_version": 1,
        "active_profile": 1,
        "weight_kg": 73.5,
        "profiles": [
            {
                "id": "road",
                "name": "Road Run",
                "show_map": true,
                "screens": [
                    { "layout": 3, "fields": ["pace", "distance", "timer"] },
                    { "layout": 1, "fields": ["hr"] }
                ]
            },
            {
                "id": "trail",
                "name": "Trail Run",
                "run_type": "trail",
                "show_map": true,
                "screens": [
                    { "layout": 4, "fields": ["pace", "elev_gain", "grade", "distance"] }
                ]
            },
            {
                "id": "treadmill",
                "name": "Treadmill",
                "run_type": "treadmill",
                "show_map": false,
                "screens": [
                    { "layout": 2, "fields": ["timer", "hr"] }
                ]
            },
            {
                "id": "indoor_track",
                "name": "Indoor Track",
                "run_type": "indoor_track",
                "show_map": false,
                "screens": [
                    { "layout": 2, "fields": ["laps", "timer"] }
                ]
            }
        ]
    })";

    RunProfile::ProfileSet ps;
    assert(RunProfile::loadFromMemory(sample, std::strlen(sample), ps));
    assert(ps.loaded);
    assert(ps.profileCount == 4);
    assert(ps.activeIndex == 1);
    assert(ps.weightKg > 73.0f && ps.weightKg < 74.0f);

    const RunProfile::Profile* active = ps.active();
    assert(active != nullptr);
    assert(std::strcmp(active->name, "Trail Run") == 0);
    assert(active->runType == RunProfile::RunType::Trail);
    assert(RunProfile::runTypeUsesGps(active->runType));
    assert(RunProfile::runTypeFitSubSport(active->runType) == 3);
    assert(active->showMap);
    assert(active->screenCount == 1);
    assert(active->screens[0].layout == 4);
    assert(active->screens[0].fields[1] == RunProfile::FieldId::ElevGain);
    assert(active->screens[0].fields[2] == RunProfile::FieldId::Grade);
    assert(std::strcmp(RunProfile::fieldLabel(RunProfile::FieldId::ElevGain), "Elev Gain") == 0);

    assert(ps.profiles[0].runType == RunProfile::RunType::Road);
    assert(RunProfile::runTypeFitSubSport(ps.profiles[0].runType) == 0);
    assert(ps.profiles[2].runType == RunProfile::RunType::Treadmill);
    assert(!RunProfile::runTypeUsesGps(ps.profiles[2].runType));
    assert(RunProfile::runTypeFitSubSport(ps.profiles[2].runType) == 1);
    assert(RunProfile::runTypeFitSubSport(RunProfile::RunType::Track) == 4);
    assert(RunProfile::runTypeUsesGps(RunProfile::RunType::Track));
    assert(std::strcmp(RunProfile::runTypeLabel(RunProfile::RunType::Treadmill), "Treadmill") == 0);

    assert(ps.profiles[3].runType == RunProfile::RunType::IndoorTrack);
    assert(!RunProfile::runTypeUsesGps(ps.profiles[3].runType));
    assert(RunProfile::runTypeFitSubSport(ps.profiles[3].runType) == 4);
    assert(std::strcmp(RunProfile::runTypeLabel(RunProfile::RunType::IndoorTrack), "Indoor Track") == 0);
    assert(ps.profiles[3].screens[0].fields[0] == RunProfile::FieldId::Laps);
    assert(std::strcmp(RunProfile::fieldLabel(RunProfile::FieldId::Laps), "Laps") == 0);
    assert(RunProfile::runTypeFromName("indoor_track") == RunProfile::RunType::IndoorTrack);
    assert(RunProfile::runTypeFromName("race") == RunProfile::RunType::Race);
    assert(RunProfile::runTypeUsesGps(RunProfile::RunType::Race));
    assert(RunProfile::runTypeFitSubSport(RunProfile::RunType::Race) == 0);
    assert(std::strcmp(RunProfile::runTypeLabel(RunProfile::RunType::Race), "Race") == 0);

    // 1:1 lookup by RunType.
    const RunProfile::Profile* indoorProf = ps.forRunType(RunProfile::RunType::IndoorTrack);
    assert(indoorProf != nullptr && std::strcmp(indoorProf->name, "Indoor Track") == 0);
    assert(ps.forRunType(RunProfile::RunType::Race) == nullptr);

    // Invalid / empty JSON fails cleanly.
    RunProfile::ProfileSet empty;
    assert(!RunProfile::loadFromMemory("{}", 2, empty));
    assert(!empty.loaded);

    std::printf("RunProfileTests PASSED\n");
    return 0;
}
