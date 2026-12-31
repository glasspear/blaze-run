/**
 ******************************************************************************
 * @file    RunProfile.cpp
 * @brief   [BLAZE-RUN] Zero-heap JSON parser for ../SharedData/run_profiles.json.
 ******************************************************************************
 */

#include "RunProfile.hpp"

#include <cstdlib>
#include <cstring>

#include "SDK/Interfaces/IFileSystem.hpp"

namespace RunProfile {

namespace {

constexpr size_t kMaxFileBytes = 4096;

struct Cursor {
    const char* p;
    const char* end;

    void skipWs()
    {
        while (p < end) {
            const char c = *p;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++p;
            } else {
                break;
            }
        }
    }

    bool consume(char ch)
    {
        skipWs();
        if (p < end && *p == ch) {
            ++p;
            return true;
        }
        return false;
    }

    bool readString(char* buf, size_t cap)
    {
        skipWs();
        if (p >= end || *p != '"') {
            return false;
        }
        ++p;
        size_t len = 0;
        while (p < end && *p != '"') {
            char c = *p++;
            if (c == '\\' && p < end) {
                c = *p++;
            }
            // Pure ASCII clamp for watch display labels.
            if (static_cast<unsigned char>(c) >= 0x20 && static_cast<unsigned char>(c) <= 0x7E) {
                if (len + 1 < cap) {
                    buf[len++] = c;
                }
            }
        }
        if (p < end && *p == '"') {
            ++p;
        }
        if (cap > 0) {
            buf[len] = '\0';
        }
        return true;
    }

    bool readBool(bool& val)
    {
        skipWs();
        if (static_cast<size_t>(end - p) >= 4 && std::memcmp(p, "true", 4) == 0) {
            p += 4;
            val = true;
            return true;
        }
        if (static_cast<size_t>(end - p) >= 5 && std::memcmp(p, "false", 5) == 0) {
            p += 5;
            val = false;
            return true;
        }
        return false;
    }

    bool readFloat(float& val)
    {
        skipWs();
        const char* start = p;
        char* numEnd = nullptr;
        char tmp[32];
        size_t n = 0;
        while (p < end && n + 1 < sizeof(tmp)) {
            const char c = *p;
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') {
                tmp[n++] = c;
                ++p;
            } else {
                break;
            }
        }
        if (n == 0) {
            p = start;
            return false;
        }
        tmp[n] = '\0';
        val = std::strtof(tmp, &numEnd);
        return numEnd != tmp;
    }

    bool readInt(int32_t& val)
    {
        float f = 0.0f;
        if (!readFloat(f)) {
            return false;
        }
        val = static_cast<int32_t>(f);
        return true;
    }

    void skipValue()
    {
        skipWs();
        if (p >= end) {
            return;
        }
        const char c = *p;
        if (c == '"') {
            char discard[4];
            readString(discard, sizeof(discard));
            return;
        }
        if (c == '{' || c == '[') {
            const char open = c;
            const char close = (c == '{') ? '}' : ']';
            int depth = 1;
            ++p;
            bool inStr = false;
            while (p < end && depth > 0) {
                const char ch = *p++;
                if (ch == '\\' && inStr && p < end) {
                    ++p;
                    continue;
                }
                if (ch == '"') {
                    inStr = !inStr;
                } else if (!inStr) {
                    if (ch == open) {
                        ++depth;
                    } else if (ch == close) {
                        --depth;
                    }
                }
            }
            return;
        }
        while (p < end) {
            const char ch = *p;
            if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                break;
            }
            ++p;
        }
    }
};

bool parseScreen(Cursor& c, DataScreen& scr)
{
    if (!c.consume('{')) {
        return false;
    }
    scr = DataScreen {};
    uint8_t fieldCount = 0;
    while (c.p < c.end) {
        c.skipWs();
        if (c.consume('}')) {
            break;
        }
        char key[32];
        if (!c.readString(key, sizeof(key)) || !c.consume(':')) {
            return false;
        }
        if (std::strcmp(key, "layout") == 0) {
            int32_t lay = 3;
            if (c.readInt(lay)) {
                if (lay < 1) lay = 1;
                if (lay > static_cast<int32_t>(kMaxFields)) lay = kMaxFields;
                scr.layout = static_cast<uint8_t>(lay);
            } else {
                c.skipValue();
            }
        } else if (std::strcmp(key, "fields") == 0) {
            if (c.consume('[')) {
                while (c.p < c.end) {
                    c.skipWs();
                    if (c.consume(']')) {
                        break;
                    }
                    char name[24];
                    if (c.readString(name, sizeof(name))) {
                        if (fieldCount < kMaxFields) {
                            scr.fields[fieldCount++] = fieldFromName(name);
                        }
                    } else {
                        c.skipValue();
                    }
                    c.consume(',');
                }
            } else {
                c.skipValue();
            }
        } else {
            c.skipValue();
        }
        c.consume(',');
    }
    if (fieldCount > 0 && scr.layout > fieldCount) {
        scr.layout = fieldCount;
    }
    return fieldCount > 0;
}

bool parseProfile(Cursor& c, Profile& prof)
{
    if (!c.consume('{')) {
        return false;
    }
    prof = Profile {};
    while (c.p < c.end) {
        c.skipWs();
        if (c.consume('}')) {
            break;
        }
        char key[32];
        if (!c.readString(key, sizeof(key)) || !c.consume(':')) {
            return false;
        }
        if (std::strcmp(key, "name") == 0) {
            c.readString(prof.name, sizeof(prof.name));
        } else if (std::strcmp(key, "run_type") == 0) {
            char rt[16] = {};
            if (c.readString(rt, sizeof(rt))) {
                prof.runType = runTypeFromName(rt);
            } else {
                c.skipValue();
            }
        } else if (std::strcmp(key, "show_map") == 0) {
            bool b = true;
            if (c.readBool(b)) {
                prof.showMap = b;
            } else {
                c.skipValue();
            }
        } else if (std::strcmp(key, "screens") == 0) {
            if (c.consume('[')) {
                while (c.p < c.end) {
                    c.skipWs();
                    if (c.consume(']')) {
                        break;
                    }
                    DataScreen scr;
                    if (parseScreen(c, scr) && prof.screenCount < kMaxScreens) {
                        prof.screens[prof.screenCount++] = scr;
                    }
                    c.consume(',');
                }
            } else {
                c.skipValue();
            }
        } else {
            c.skipValue();
        }
        c.consume(',');
    }
    if (prof.name[0] == '\0') {
        std::strncpy(prof.name, "Run", sizeof(prof.name) - 1);
    }
    return prof.screenCount > 0;
}

} // namespace

RunType runTypeFromName(const char* name)
{
    if (!name) return RunType::Road;
    if (std::strcmp(name, "trail") == 0 || std::strcmp(name, "Trail") == 0)               return RunType::Trail;
    if (std::strcmp(name, "track") == 0 || std::strcmp(name, "Track") == 0)               return RunType::Track;
    if (std::strcmp(name, "treadmill") == 0 || std::strcmp(name, "Treadmill") == 0)       return RunType::Treadmill;
    if (std::strcmp(name, "indoor_track") == 0 || std::strcmp(name, "Indoor Track") == 0 ||
        std::strcmp(name, "indoor track") == 0)                                           return RunType::IndoorTrack;
    if (std::strcmp(name, "race") == 0 || std::strcmp(name, "Race") == 0)                 return RunType::Race;
    return RunType::Road;
}

FieldId fieldFromName(const char* name)
{
    if (!name) return FieldId::Timer;
    if (std::strcmp(name, "timer") == 0)     return FieldId::Timer;
    if (std::strcmp(name, "distance") == 0)  return FieldId::Distance;
    if (std::strcmp(name, "pace") == 0)      return FieldId::Pace;
    if (std::strcmp(name, "avg_pace") == 0)  return FieldId::AvgPace;
    if (std::strcmp(name, "lap_pace") == 0)  return FieldId::LapPace;
    if (std::strcmp(name, "lap_dist") == 0)  return FieldId::LapDist;
    if (std::strcmp(name, "lap_time") == 0)  return FieldId::LapTime;
    if (std::strcmp(name, "hr") == 0)        return FieldId::Hr;
    if (std::strcmp(name, "hr_zone") == 0)   return FieldId::HrZone;
    if (std::strcmp(name, "cadence") == 0)   return FieldId::Cadence;
    if (std::strcmp(name, "elevation") == 0) return FieldId::Elevation;
    if (std::strcmp(name, "elev_gain") == 0) return FieldId::ElevGain;
    if (std::strcmp(name, "grade") == 0)     return FieldId::Grade;
    if (std::strcmp(name, "speed") == 0)     return FieldId::Speed;
    if (std::strcmp(name, "calories") == 0)  return FieldId::Calories;
    if (std::strcmp(name, "clock") == 0)     return FieldId::Clock;
    if (std::strcmp(name, "battery") == 0)   return FieldId::Battery;
    if (std::strcmp(name, "laps") == 0)      return FieldId::Laps;
    return FieldId::Timer;
}

bool loadFromMemory(const char* json, size_t len, ProfileSet& out)
{
    out = ProfileSet {};
    if (!json || len == 0 || len > kMaxFileBytes) {
        return false;
    }
    Cursor c { json, json + len };
    if (!c.consume('{')) {
        return false;
    }
    while (c.p < c.end) {
        c.skipWs();
        if (c.consume('}')) {
            break;
        }
        char key[32];
        if (!c.readString(key, sizeof(key)) || !c.consume(':')) {
            break;
        }
        if (std::strcmp(key, "active_profile") == 0) {
            int32_t idx = 0;
            if (c.readInt(idx) && idx >= 0) {
                out.activeIndex = static_cast<uint8_t>(idx);
            } else {
                c.skipValue();
            }
        } else if (std::strcmp(key, "weight_kg") == 0) {
            float w = 70.0f;
            if (c.readFloat(w) && w >= 20.0f && w <= 300.0f) {
                out.weightKg = w;
            } else {
                c.skipValue();
            }
        } else if (std::strcmp(key, "profiles") == 0) {
            if (c.consume('[')) {
                while (c.p < c.end) {
                    c.skipWs();
                    if (c.consume(']')) {
                        break;
                    }
                    Profile prof;
                    if (parseProfile(c, prof) && out.profileCount < kMaxProfiles) {
                        out.profiles[out.profileCount++] = prof;
                    }
                    c.consume(',');
                }
            } else {
                c.skipValue();
            }
        } else {
            c.skipValue();
        }
        c.consume(',');
    }
    if (out.profileCount == 0) {
        return false;
    }
    if (out.activeIndex >= out.profileCount) {
        out.activeIndex = 0;
    }
    out.loaded = true;
    return true;
}

bool loadFromFile(SDK::Interface::IFileSystem& fs, ProfileSet& out)
{
    out = ProfileSet {};
    auto f = fs.file(kProfilesPath);
    if (!f || !f->open("r")) {
        return false;
    }
    const size_t size = f->size();
    if (size == 0 || size > kMaxFileBytes) {
        f->close();
        return false;
    }
    char buf[kMaxFileBytes];
    size_t readBytes = 0;
    const bool ok = f->read(buf, size, readBytes) && readBytes > 0;
    f->close();
    if (!ok) {
        return false;
    }
    return loadFromMemory(buf, readBytes, out);
}

} // namespace RunProfile
