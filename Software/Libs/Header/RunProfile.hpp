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

static constexpr uint8_t kMaxProfiles = 4;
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
    Count
};

struct DataScreen {
    uint8_t layout = 3; // 1..4
    FieldId fields[kMaxFields] = {
        FieldId::Pace, FieldId::Distance, FieldId::Timer, FieldId::Hr
    };
};

struct Profile {
    char       name[kMaxNameLen + 1] = {};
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
        default:                 return "Timer";
    }
}
bool        loadFromMemory(const char* json, size_t len, ProfileSet& out);
bool        loadFromFile(SDK::Interface::IFileSystem& fs, ProfileSet& out);

} // namespace RunProfile

#endif // RUN_PROFILE_HPP
