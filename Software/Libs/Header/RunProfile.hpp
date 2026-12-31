/**
 ******************************************************************************
 * @file    RunProfile.hpp
 * @brief   [BLAZE-RUN] Configurable run data screen profiles synced from Blaze
 *          via ../SharedData/run_profiles.json.
 ******************************************************************************
 */

#ifndef RUN_PROFILE_HPP
#define RUN_PROFILE_HPP

#include <cstddef>
#include <cstdint>

namespace SDK::Interface {
class IFileSystem;
}

namespace RunProfile {

static constexpr uint8_t kMaxProfiles = 6;
static constexpr uint8_t kMaxScreens  = 4;
static constexpr uint8_t kMaxFields   = 4;
static constexpr uint8_t kMaxNameLen  = 20;
static constexpr const char* kProfilesPath = "../SharedData/run_profiles.json";

enum class FieldId : uint8_t {
    Timer = 0,
    Distance,
    Pace,
    AvgPace,
    LapPace,
    LapDist,
    LapTime,
    Hr,
    HrZone,
    Cadence,
    Elevation,
    ElevGain,
    Grade,
    Speed,
    Calories,
    Clock,
    Battery,
    Laps,
    Count
};

struct DataScreen {
    uint8_t layout = 3; // 1..4
    FieldId fields[kMaxFields] = {
        FieldId::Pace, FieldId::Distance, FieldId::Timer, FieldId::Hr
    };
};

enum class RunType : uint8_t {
    Road = 0,
    Trail = 1,
    Track = 2,
    Treadmill = 3,
    IndoorTrack = 4,
    Race = 5,
    Count = 6
};

inline bool runTypeUsesGps(RunType t)
{
    return t != RunType::Treadmill && t != RunType::IndoorTrack;
}

inline uint8_t runTypeFitSubSport(RunType t)
{
    switch (t) {
        case RunType::Treadmill:   return 1; // FIT sub_sport treadmill
        case RunType::Trail:       return 3; // FIT sub_sport trail
        case RunType::Track:       return 4; // FIT sub_sport track
        case RunType::IndoorTrack: return 4; // FIT sub_sport track
        case RunType::Race:        return 0; // FIT sub_sport generic (Road)
        default:                   return 0; // FIT sub_sport generic
    }
}

inline const char* runTypeLabel(RunType t)
{
    switch (t) {
        case RunType::Trail:       return "Trail";
        case RunType::Track:       return "Track";
        case RunType::Treadmill:   return "Treadmill";
        case RunType::IndoorTrack: return "Indoor Track";
        case RunType::Race:        return "Race";
        default:                   return "Road";
    }
}

RunType runTypeFromName(const char* name);

struct Profile {
    char       name[kMaxNameLen + 1] = {};
    RunType    runType               = RunType::Road;
    bool       showMap               = true;
    uint8_t    screenCount           = 0;
    DataScreen screens[kMaxScreens]  = {};
};

struct ProfileSet {
    bool    loaded       = false;
    uint8_t activeIndex  = 0;
    uint8_t profileCount = 0;
    float   weightKg     = 70.0f;
    Profile profiles[kMaxProfiles] = {};

    const Profile* active() const
    {
        if (!loaded || profileCount == 0) {
            return nullptr;
        }
        const uint8_t idx = (activeIndex < profileCount) ? activeIndex : 0;
        return &profiles[idx];
    }

    const Profile* forRunType(RunType t) const
    {
        if (!loaded || profileCount == 0) {
            return nullptr;
        }
        for (uint8_t i = 0; i < profileCount; ++i) {
            if (profiles[i].runType == t) {
                return &profiles[i];
            }
        }
        return nullptr;
    }
};

FieldId            fieldFromName(const char* name);
inline const char*  fieldLabel(FieldId id)
{
    switch (id) {
        case FieldId::Timer:     return "Timer";
        case FieldId::Distance:  return "Distance";
        case FieldId::Pace:      return "Pace";
        case FieldId::AvgPace:   return "Avg Pace";
        case FieldId::LapPace:   return "Lap Pace";
        case FieldId::LapDist:   return "Lap Dist";
        case FieldId::LapTime:   return "Lap Time";
        case FieldId::Hr:        return "HR";
        case FieldId::HrZone:    return "HR Zone";
        case FieldId::Cadence:   return "Cadence";
        case FieldId::Elevation: return "Elev";
        case FieldId::ElevGain:  return "Elev Gain";
        case FieldId::Grade:     return "Grade";
        case FieldId::Speed:     return "Speed";
        case FieldId::Calories:  return "Calories";
        case FieldId::Clock:     return "Clock";
        case FieldId::Battery:   return "Battery";
        case FieldId::Laps:      return "Laps";
        default:                 return "Timer";
    }
}
bool        loadFromMemory(const char* json, size_t len, ProfileSet& out);
bool        loadFromFile(SDK::Interface::IFileSystem& fs, ProfileSet& out);

} // namespace RunProfile

#endif // RUN_PROFILE_HPP
