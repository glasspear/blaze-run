#pragma once

#include <cstdint>
#include <vector>

#include "NavFormat.hpp"

namespace SDK::Interface {
class IFileSystem;
}

namespace Nav {

struct RouteEntry {
    char     filename[64];
    char     name[24];
    uint32_t totalDistDm;
    uint16_t ascentM;
    uint16_t cueCount;
    bool     hasRoads;
};

class RouteLibrary {
public:
    static constexpr size_t kMaxRoutes = 32;
    static constexpr const char* kRoutesDir = "../SharedData/routes";

    void clear() { mEntries.clear(); }
    void scan(SDK::Interface::IFileSystem& fs);

    size_t size() const { return mEntries.size(); }
    bool empty() const { return mEntries.empty(); }
    const RouteEntry& entry(size_t idx) const { return mEntries[idx]; }

private:
    std::vector<RouteEntry> mEntries;
};

struct RouteData {
    UrouteHeader                header {};
    std::vector<UrouteTrackPt>  trackPts;
    std::vector<UrouteCue>      cues;
    std::vector<UrouteRoadSeg>  roadSegs;
    std::vector<UrouteRoadPt>   roadPts;
    std::vector<int16_t>        trackElevDm;
    std::vector<UrouteClimb>    climbs;

    bool valid() const { return trackPts.size() >= 2; }
    void clear();

    bool loadFromMemory(const uint8_t* data, size_t len);
    bool loadFromFile(SDK::Interface::IFileSystem& fs, const char* filename);
};

} // namespace Nav
