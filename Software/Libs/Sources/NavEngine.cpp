#include "NavEngine.hpp"

#include <cmath>
#include <cstring>

namespace Nav {

namespace {

constexpr double kRadToDeg = 57.29577951308232;
constexpr double kDegToRad = 0.017453292519943295;

float wrap360(float deg) {
    while (deg < 0.0f) {
        deg += 360.0f;
    }
    while (deg >= 360.0f) {
        deg -= 360.0f;
    }
    return deg;
}

float smoothHeading(float prevDeg, float targetDeg, float alpha) {
    float diff = targetDeg - prevDeg;
    while (diff > 180.0f) {
        diff -= 360.0f;
    }
    while (diff <= -180.0f) {
        diff += 360.0f;
    }
    return wrap360(prevDeg + diff * alpha);
}

uint16_t manualZoomMeters(MapZoomMode mode) {
    switch (mode) {
        case MapZoomMode::M100: return 100;
        case MapZoomMode::M250: return 250;
        case MapZoomMode::M500: return 500;
        default:                return NavEngine::kZoomCruiseM;
    }
}

void copyText(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    while (i + 1 < dstSize && src[i] != '\0') {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

} // namespace

void NavEngine::reset(const RouteData* route) {
    mRoute = (route && route->valid()) ? route : nullptr;
    mSnap = Snapshot {};
    mSnap.hasRoute = (mRoute != nullptr);
    mSnap.zoomRadiusM = manualZoomMeters(mZoomMode);
    mHasPrevPos = false;
    mHasHeading = false;
    mPrevXDm = 0;
    mPrevYDm = 0;
    mAlongDistM = 0.0f;
    mRouteIdx = 0;
    mNextCueIdx = 0;
    mOffCourseTicks = 0;
    mBreadcrumbCount = 0;
    std::memset(mCueAlerted, 0, sizeof(mCueAlerted));

    if (mRoute) {
        mSnap.distRemainingM = static_cast<float>(mRoute->header.totalDistDm) * 0.1f;
        if (!mRoute->cues.empty()) {
            mSnap.hasNextCue = true;
            mSnap.nextCueIdx = 0;
            mSnap.nextCueType = mRoute->cues[0].turnType;
            mSnap.distToNextCueM = static_cast<float>(mRoute->cues[0].distDm) * 0.1f;
            copyText(mSnap.nextCueText, sizeof(mSnap.nextCueText), mRoute->cues[0].text);
        }
    }
}

void NavEngine::setZoomMode(MapZoomMode mode) {
    mZoomMode = mode;
    if (mode != MapZoomMode::Auto) {
        mSnap.zoomRadiusM = manualZoomMeters(mode);
    }
}

TickEvents NavEngine::update(double latDeg, double lonDeg, float speedMps, bool recordingActive) {
    TickEvents ev {};
    if (!mRoute || !mRoute->valid()) {
        mSnap.hasRoute = false;
        return ev;
    }

    int32_t xDm = 0;
    int32_t yDm = 0;
    projectToDm(
        latDeg,
        lonDeg,
        mRoute->header.originLatE7,
        mRoute->header.originLonE7,
        mRoute->header.cosLatQ15,
        xDm,
        yDm);

    mSnap.hasRoute = true;
    mSnap.hasPosition = true;
    mSnap.runnerXDm = xDm;
    mSnap.runnerYDm = yDm;

    // Heading-over-ground smoothing when moving >= 0.8 m/s.
    if (mHasPrevPos) {
        const float dxM = static_cast<float>(xDm - mPrevXDm) * 0.1f;
        const float dyM = static_cast<float>(yDm - mPrevYDm) * 0.1f;
        const float moveM = std::sqrt(dxM * dxM + dyM * dyM);
        if (speedMps >= 0.8f && moveM >= 1.0f) {
            const float rawDeg = wrap360(static_cast<float>(std::atan2(dxM, dyM) * kRadToDeg));
            mSnap.headingDeg = (!mHasHeading && mBreadcrumbCount == 0)
                                   ? rawDeg
                                   : smoothHeading(mSnap.headingDeg, rawDeg, 0.35f);
            mHasHeading = true;
            mPrevXDm = xDm;
            mPrevYDm = yDm;
        }
    } else {
        mHasPrevPos = true;
        mPrevXDm = xDm;
        mPrevYDm = yDm;
    }

    // Append breadcrumb point when spaced >= 8 m apart.
    if (recordingActive && mBreadcrumbCount < kMaxBreadcrumb) {
        bool append = (mBreadcrumbCount == 0);
        if (!append) {
            const BreadcrumbPt& last = mBreadcrumb[mBreadcrumbCount - 1];
            const float dxM = static_cast<float>(xDm - last.xDm) * 0.1f;
            const float dyM = static_cast<float>(yDm - last.yDm) * 0.1f;
            append = (dxM * dxM + dyM * dyM) >= (kBreadcrumbSpacingM * kBreadcrumbSpacingM);
        }
        if (append) {
            mBreadcrumb[mBreadcrumbCount++] = { xDm, yDm };
        }
    }

    // Snap runner to nearest route segment using a distance-along window +
    // heading-aware scoring so overlapping out-and-back legs never jump early.
    const auto& pts = mRoute->trackPts;
    const size_t n = pts.size();
    const float winMinM = (mAlongDistM > 60.0f) ? (mAlongDistM - 60.0f) : 0.0f;
    const float winMaxM = mAlongDistM + 300.0f;

    auto findNearest = [&](bool useAlongWindow,
                           size_t& bestIdx, float& bestDistM,
                           float& bestProjX, float& bestProjY, float& bestAlongM) {
        bestIdx = mRouteIdx;
        bestDistM = 1e9f;
        bestProjX = static_cast<float>(pts[bestIdx].xDm) * 0.1f;
        bestProjY = static_cast<float>(pts[bestIdx].yDm) * 0.1f;
        bestAlongM = static_cast<float>(pts[bestIdx].cumDistDm) * 0.1f;
        float bestScore = 1e9f;

        const float px = static_cast<float>(xDm) * 0.1f;
        const float py = static_cast<float>(yDm) * 0.1f;
        const size_t segEnd = (n > 1) ? (n - 1) : 0;
        for (size_t i = 0; i < segEnd; ++i) {
            const float d0 = static_cast<float>(pts[i].cumDistDm) * 0.1f;
            const float d1 = static_cast<float>(pts[i + 1].cumDistDm) * 0.1f;
            if (useAlongWindow && (d1 < winMinM || d0 > winMaxM)) {
                continue;
            }
            const float ax = static_cast<float>(pts[i].xDm) * 0.1f;
            const float ay = static_cast<float>(pts[i].yDm) * 0.1f;
            const float bx = static_cast<float>(pts[i + 1].xDm) * 0.1f;
            const float by = static_cast<float>(pts[i + 1].yDm) * 0.1f;
            const float dx = bx - ax;
            const float dy = by - ay;
            const float lenSq = dx * dx + dy * dy;
            float t = (lenSq > 1e-4f) ? (((px - ax) * dx + (py - ay) * dy) / lenSq) : 0.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            const float qx = ax + t * dx;
            const float qy = ay + t * dy;
            const float d = std::sqrt((px - qx) * (px - qx) + (py - qy) * (py - qy));
            const float candAlong = d0 + t * (d1 - d0);

            float headingPenalty = 0.0f;
            if (mHasHeading && lenSq > 1e-4f) {
                const float segDeg = wrap360(static_cast<float>(std::atan2(dx, dy) * kRadToDeg));
                const float cosDiff = static_cast<float>(std::cos((segDeg - mSnap.headingDeg) * kDegToRad));
                if (cosDiff < -0.25f) {
                    headingPenalty = 45.0f;
                } else if (cosDiff < 0.25f) {
                    headingPenalty = 12.0f;
                }
            }
            const float continuityPenalty = 0.02f * std::fabs(candAlong - mAlongDistM);
            const float score = d + headingPenalty + continuityPenalty;
            if (score < bestScore) {
                bestScore = score;
                bestDistM = d;
                bestIdx = i;
                bestProjX = qx;
                bestProjY = qy;
                bestAlongM = candAlong;
            }
        }
    };

    size_t bestIdx = mRouteIdx;
    float bestDistM = 1e9f;
    float bestProjX = 0.0f;
    float bestProjY = 0.0f;
    float alongDistM = 0.0f;
    findNearest(true, bestIdx, bestDistM, bestProjX, bestProjY, alongDistM);
    if (bestDistM > kOffCourseEnterM) {
        findNearest(false, bestIdx, bestDistM, bestProjX, bestProjY, alongDistM);
    }

    mAlongDistM = alongDistM;
    mRouteIdx = static_cast<uint16_t>(bestIdx);
    mSnap.routeIdx = mRouteIdx;
    mSnap.crossTrackM = bestDistM;

    const float totalDistM = static_cast<float>(mRoute->header.totalDistDm) * 0.1f;
    mSnap.distRemainingM = (totalDistM > alongDistM) ? (totalDistM - alongDistM) : 0.0f;

    // Bearing back to route when off-course.
    const float toRouteDx = bestProjX - static_cast<float>(xDm) * 0.1f;
    const float toRouteDy = bestProjY - static_cast<float>(yDm) * 0.1f;
    mSnap.returnBearingDeg = wrap360(static_cast<float>(std::atan2(toRouteDx, toRouteDy) * kRadToDeg));

    // Off-course detection with debounce + hysteresis.
    if (!mSnap.offCourse) {
        if (bestDistM > kOffCourseEnterM) {
            if (++mOffCourseTicks >= kOffCourseDebounceTicks) {
                mSnap.offCourse = true;
                mOffCourseTicks = 0;
                ev.offCourseEntered = true;
                ev.alert.isOffCourse = true;
                ev.alert.turnType = static_cast<uint8_t>(TurnType::Info);
                ev.alert.distanceM = bestDistM;
                ev.alert.returnBearingDeg = mSnap.returnBearingDeg;
                copyText(ev.alert.text, sizeof(ev.alert.text), "Off course");
            }
        } else {
            mOffCourseTicks = 0;
        }
    } else if (bestDistM < kOffCourseClearM) {
        mSnap.offCourse = false;
        mOffCourseTicks = 0;
        ev.backOnCourse = true;
    }

    // Advance next cue and fire approach popup once within kCueAlertDistM.
    const auto& cues = mRoute->cues;
    while (mNextCueIdx < cues.size()) {
        const auto& cue = cues[mNextCueIdx];
        const float cueDistAlongM = static_cast<float>(cue.distDm) * 0.1f;
        const float distAlongToCue = cueDistAlongM - alongDistM;
        const float dxM = static_cast<float>(cue.xDm - xDm) * 0.1f;
        const float dyM = static_cast<float>(cue.yDm - yDm) * 0.1f;
        const float directDistM = std::sqrt(dxM * dxM + dyM * dyM);

        if (distAlongToCue < -kCuePassDistM && mNextCueIdx + 1 < cues.size()) {
            ++mNextCueIdx;
            continue;
        }

        mSnap.hasNextCue = true;
        mSnap.nextCueIdx = mNextCueIdx;
        mSnap.nextCueType = cue.turnType;
        mSnap.distToNextCueM = (distAlongToCue > 0.0f) ? distAlongToCue : directDistM;
        copyText(mSnap.nextCueText, sizeof(mSnap.nextCueText), cue.text);

        if (!mCueAlerted[mNextCueIdx] && !ev.offCourseEntered &&
            distAlongToCue <= kCueAlertDistM && distAlongToCue >= -kCuePassDistM) {
            mCueAlerted[mNextCueIdx] = true;
            ev.turnAlertFired = true;
            ev.alert.isOffCourse = false;
            ev.alert.turnType = cue.turnType;
            ev.alert.distanceM = (distAlongToCue > 0.0f) ? distAlongToCue : 0.0f;
            ev.alert.returnBearingDeg = mSnap.returnBearingDeg;
            copyText(ev.alert.text, sizeof(ev.alert.text), cue.text);
        }
        break;
    }

    if (mNextCueIdx >= cues.size()) {
        mSnap.hasNextCue = false;
    }

    // Effective zoom radius.
    if (mZoomMode == MapZoomMode::Auto) {
        const bool closeToTurn = mSnap.hasNextCue && mSnap.distToNextCueM <= kAutoZoomCloseM;
        mSnap.zoomRadiusM = (closeToTurn || mSnap.offCourse) ? kZoomCloseM : kZoomCruiseM;
    } else {
        mSnap.zoomRadiusM = manualZoomMeters(mZoomMode);
    }

    // Climb View tracking (from .uroute v2 climbs + trackElevDm).
    const auto& climbs = mRoute->climbs;
    mSnap.climbCount = static_cast<uint8_t>(climbs.size() > 255 ? 255 : climbs.size());
    mSnap.onClimb = false;
    mSnap.climbIdx = 0;
    mSnap.climbProgressQ8 = 0;
    mSnap.climbDistRemM = 0;
    mSnap.climbGainRemM = 0;
    mSnap.climbAvgGradeBp = 0;

    if (!climbs.empty()) {
        int activeOrNext = -1;
        for (size_t i = 0; i < climbs.size(); ++i) {
            const float endM = static_cast<float>(climbs[i].endDistDm) * 0.1f;
            if (alongDistM <= endM) {
                activeOrNext = static_cast<int>(i);
                break;
            }
        }
        if (activeOrNext < 0) {
            activeOrNext = static_cast<int>(climbs.size() - 1);
        }
        const UrouteClimb& c = climbs[static_cast<size_t>(activeOrNext)];
        const float startM = static_cast<float>(c.startDistDm) * 0.1f;
        const float endM = static_cast<float>(c.endDistDm) * 0.1f;
        const float lenM = (endM > startM) ? (endM - startM) : 1.0f;

        mSnap.climbIdx = static_cast<uint8_t>(activeOrNext);
        mSnap.climbAvgGradeBp = c.avgGradeBp;

        if (alongDistM >= startM && alongDistM <= endM) {
            mSnap.onClimb = true;
            const float frac = (alongDistM - startM) / lenM;
            const float remDist = endM - alongDistM;
            mSnap.climbProgressQ8 = static_cast<uint8_t>(frac * 255.0f + 0.5f);
            mSnap.climbDistRemM = static_cast<uint16_t>(remDist > 65535.0f ? 65535.0f : remDist);
            const float estGainRem = static_cast<float>(c.gainM) * (1.0f - frac);
            mSnap.climbGainRemM = static_cast<uint16_t>(estGainRem > 0.0f ? estGainRem + 0.5f : 0.0f);
        } else if (alongDistM < startM) {
            const float toStart = startM - alongDistM;
            mSnap.climbDistRemM = static_cast<uint16_t>(toStart > 65535.0f ? 65535.0f : toStart);
            mSnap.climbGainRemM = c.gainM;
        }
    }

    return ev;
}

} // namespace Nav
