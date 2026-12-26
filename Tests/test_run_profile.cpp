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
                "show_map": true,
                "screens": [
                    { "layout": 4, "fields": ["pace", "elev_gain", "grade", "distance"] }
                ]
            }
        ]
    })";

    RunProfile::ProfileSet ps;
    assert(RunProfile::loadFromMemory(sample, std::strlen(sample), ps));
    assert(ps.loaded);
    assert(ps.profileCount == 2);
    assert(ps.activeIndex == 1);
    assert(ps.weightKg > 73.0f && ps.weightKg < 74.0f);

    const RunProfile::Profile* active = ps.active();
    assert(active != nullptr);
    assert(std::strcmp(active->name, "Trail Run") == 0);
    assert(active->showMap);
    assert(active->screenCount == 1);
    assert(active->screens[0].layout == 4);
    assert(active->screens[0].fields[1] == RunProfile::FieldId::ElevGain);
    assert(active->screens[0].fields[2] == RunProfile::FieldId::Grade);
    assert(std::strcmp(RunProfile::fieldLabel(RunProfile::FieldId::ElevGain), "Elev Gain") == 0);

    // Invalid / empty JSON fails cleanly.
    RunProfile::ProfileSet empty;
    assert(!RunProfile::loadFromMemory("{}", 2, empty));
    assert(!empty.loaded);

    std::printf("RunProfileTests PASSED\n");
    return 0;
}
