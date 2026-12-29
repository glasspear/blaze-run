#pragma once

#include <cstdint>

#include "NavFormat.hpp"
#include "NavRouteLoader.hpp"

namespace Nav {

struct BreadcrumbPt {
    int32_t xDm;
    int32_t yDm;
};

struct Snapshot {
    bool     hasRoute;
    bool     hasPosition;
    bool     offCourse;
    uint8_t  nextCueType;      ///< Nav::TurnType
    int32_t  runnerXDm;
    int32_t  runnerYDm;
    float    headingDeg;       ///< 0=North, 90=East
    float    returnBearingDeg; ///< Bearing back to nearest route point when off-course
    float    crossTrackM;
    float    distRemainingM;
    float    distToNextCueM;
    uint16_t zoomRadiusM;      ///< Effective viewport radius (m)
    uint16_t nextCueIdx;
    uint16_t routeIdx;
    bool     hasNextCue;
    uint8_t  climbIdx;         ///< 0-based index of active or next climb
    uint8_t  climbCount;       ///< Total climbs on route
    bool     onClimb;          ///< True when inside [startDist, endDist]
    uint8_t  climbProgressQ8;  ///< 0..255 progress along active climb
    uint16_t climbDistRemM;    ///< Distance to summit (or climb start if approaching)
    uint16_t climbGainRemM;    ///< Vertical gain remaining to summit (m)
    int16_t  climbAvgGradeBp;  ///< Average grade of active/next climb (basis points, 0.01%)
    char     nextCueText[48];
};

struct AlertPayload {
    bool    isOffCourse;
    uint8_t turnType;          ///< Nav::TurnType
    float   distanceM;
    float   returnBearingDeg;
    char    text[48];
};

struct TickEvents {
    bool         turnAlertFired  = false;
    bool         offCourseEntered = false;
    bool         backOnCourse    = false;
    AlertPayload alert {};
};

/// Pure C++17 navigation engine (zero SDK/LVGL dependencies).
class NavEngine {
public:
    static constexpr size_t kMaxBreadcrumb = 256;
    static constexpr float  kBreadcrumbSpacingM = 8.0f;
    static constexpr float  kOffCourseEnterM = 35.0f;
    static constexpr float  kOffCourseClearM = 22.0f;
    static constexpr uint8_t kOffCourseDebounceTicks = 3;
    static constexpr float  kCueAlertDistM = 60.0f;
    static constexpr float  kCuePassDistM = 18.0f;
    static constexpr float  kAutoZoomCloseM = 120.0f;
    static constexpr uint16_t kZoomCruiseM = 250;
    static constexpr uint16_t kZoomCloseM = 120;

    void reset(const RouteData* route);
    void setZoomMode(MapZoomMode mode);
    MapZoomMode zoomMode() const { return mZoomMode; }

    TickEvents update(double latDeg, double lonDeg, float speedMps, bool recordingActive);

    const Snapshot& snapshot() const { return mSnap; }
    const BreadcrumbPt* breadcrumbs() const { return mBreadcrumb; }
    size_t breadcrumbCount() const { return mBreadcrumbCount; }

private:
    const RouteData* mRoute = nullptr;
    MapZoomMode      mZoomMode = MapZoomMode::Auto;
    Snapshot         mSnap {};

    bool     mHasPrevPos = false;
    bool     mHasHeading = false;
    int32_t  mPrevXDm = 0;
    int32_t  mPrevYDm = 0;
    float    mAlongDistM = 0.0f;

    uint16_t mRouteIdx = 0;
    uint16_t mNextCueIdx = 0;
    uint8_t  mOffCourseTicks = 0;
    bool     mCueAlerted[kMaxCues] {};

    BreadcrumbPt mBreadcrumb[kMaxBreadcrumb] {};
    size_t       mBreadcrumbCount = 0;
};

} // namespace Nav
