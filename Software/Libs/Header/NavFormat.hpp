#pragma once

#include <cstddef>
#include <cstdint>

namespace Nav {

static constexpr uint8_t  kMagic[4]          = { 'U', 'R', 'T', '1' };
static constexpr uint16_t kFormatVersion     = 1;
static constexpr uint16_t kMaxTrackPts       = 4096;
static constexpr uint16_t kMaxCues           = 256;
static constexpr uint16_t kMaxRoadSegs       = 1024;
static constexpr uint16_t kMaxRoadPts        = 8192;
static constexpr uint16_t kMaxClimbs         = 32;
static constexpr int16_t  kInvalidElevDm     = -32768;
static constexpr double   kDmPerE7Deg        = 0.1113194908;

static constexpr uint16_t kFlagHasOsmRoads     = 1u << 0;
static constexpr uint16_t kFlagHasCoursePoints = 1u << 1;
static constexpr uint16_t kFlagHasElevation    = 1u << 2;

enum class TurnType : uint8_t {
    Straight    = 0,
    SlightLeft  = 1,
    Left        = 2,
    SharpLeft   = 3,
    SlightRight = 4,
    Right       = 5,
    SharpRight  = 6,
    UTurn       = 7,
    Summit      = 8,
    Water       = 9,
    Info        = 10,
    Finish      = 11,
};

enum class RoadClass : uint8_t {
    Path     = 0,
    Minor    = 1,
    Major    = 2,
    Waterway = 3,
};

enum class MapZoomMode : uint8_t {
    Auto  = 0,
    M100  = 1,
    M250  = 2,
    M500  = 3,
};

#pragma pack(push, 1)

struct UrouteHeader {
    uint8_t  magic[4];
    uint16_t version;
    uint16_t flags;
    uint32_t routeIdHash;
    int32_t  originLatE7;
    int32_t  originLonE7;
    uint16_t cosLatQ15;
    uint16_t numClimbs;
    uint32_t totalDistDm;
    uint16_t ascentM;
    uint16_t descentM;
    uint16_t numTrackPts;
    uint16_t numCues;
    uint16_t numRoadSegs;
    uint16_t numRoadPts;
    char     name[24];
};

struct UrouteTrackPt {
    int32_t  xDm;
    int32_t  yDm;
    uint32_t cumDistDm;
};

struct UrouteCue {
    uint32_t distDm;
    int32_t  xDm;
    int32_t  yDm;
    uint16_t trackIdx;
    uint8_t  turnType;
    uint8_t  flags;
    char     text[48];
};

struct UrouteRoadSeg {
    uint16_t startPt;
    uint16_t ptCount;
    uint8_t  roadClass;
    uint8_t  reserved[3];
    int32_t  minXDm;
    int32_t  minYDm;
    int32_t  maxXDm;
    int32_t  maxYDm;
};

struct UrouteRoadPt {
    int32_t xDm;
    int32_t yDm;
};

struct UrouteClimb {
    uint16_t startIdx;
    uint16_t endIdx;
    uint32_t startDistDm;
    uint32_t endDistDm;
    uint16_t gainM;
    int16_t  avgGradeBp;
};

#pragma pack(pop)

static_assert(sizeof(UrouteHeader) == 64, "UrouteHeader must be 64 bytes");
static_assert(sizeof(UrouteTrackPt) == 12, "UrouteTrackPt must be 12 bytes");
static_assert(sizeof(UrouteCue) == 64, "UrouteCue must be 64 bytes");
static_assert(sizeof(UrouteRoadSeg) == 24, "UrouteRoadSeg must be 24 bytes");
static_assert(sizeof(UrouteRoadPt) == 8, "UrouteRoadPt must be 8 bytes");
static_assert(sizeof(UrouteClimb) == 16, "UrouteClimb must be 16 bytes");

inline uint32_t crc32Update(uint32_t crc, const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (int b = 0; b < 8; ++b) {
            const uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc;
}

inline uint32_t crc32Compute(const uint8_t* data, size_t len) {
    return ~crc32Update(0xFFFFFFFFu, data, len);
}

inline bool isValidHeader(const UrouteHeader& h) {
    if (h.magic[0] != kMagic[0] || h.magic[1] != kMagic[1] ||
        h.magic[2] != kMagic[2] || h.magic[3] != kMagic[3]) {
        return false;
    }
    if (h.version != 1 && h.version != 2) {
        return false;
    }
    if (h.numTrackPts < 2 || h.numTrackPts > kMaxTrackPts) {
        return false;
    }
    if (h.numCues > kMaxCues || h.numRoadSegs > kMaxRoadSegs || h.numRoadPts > kMaxRoadPts) {
        return false;
    }
    if (h.version >= 2 && h.numClimbs > kMaxClimbs) {
        return false;
    }
    if (h.cosLatQ15 == 0 || h.cosLatQ15 > 32768) {
        return false;
    }
    return true;
}

inline size_t expectedFileSize(const UrouteHeader& h) {
    const size_t elevBytes = (h.version >= 2 && (h.flags & kFlagHasElevation) != 0)
        ? static_cast<size_t>(h.numTrackPts) * sizeof(int16_t)
        : 0u;
    const size_t climbBytes = (h.version >= 2)
        ? static_cast<size_t>(h.numClimbs) * sizeof(UrouteClimb)
        : 0u;
    return sizeof(UrouteHeader)
        + static_cast<size_t>(h.numTrackPts) * sizeof(UrouteTrackPt)
        + static_cast<size_t>(h.numCues) * sizeof(UrouteCue)
        + static_cast<size_t>(h.numRoadSegs) * sizeof(UrouteRoadSeg)
        + static_cast<size_t>(h.numRoadPts) * sizeof(UrouteRoadPt)
        + elevBytes
        + climbBytes
        + 4u;
}

inline void projectToDm(
    double latDeg,
    double lonDeg,
    int32_t originLatE7,
    int32_t originLonE7,
    uint16_t cosLatQ15,
    int32_t& outXDm,
    int32_t& outYDm)
{
    const double latE7 = latDeg * 1e7;
    const double lonE7 = lonDeg * 1e7;
    const double dLat  = latE7 - static_cast<double>(originLatE7);
    const double dLon  = lonE7 - static_cast<double>(originLonE7);
    const double cosScale = static_cast<double>(cosLatQ15) / 32768.0;
    const double y = dLat * kDmPerE7Deg;
    const double x = dLon * kDmPerE7Deg * cosScale;
    outYDm = static_cast<int32_t>(y >= 0.0 ? y + 0.5 : y - 0.5);
    outXDm = static_cast<int32_t>(x >= 0.0 ? x + 0.5 : x - 0.5);
}

} // namespace Nav
