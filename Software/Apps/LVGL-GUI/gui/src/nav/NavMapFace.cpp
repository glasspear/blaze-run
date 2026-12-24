#include "gui/nav/NavMapFace.hpp"
#include "gui/nav/NavDraw.hpp"
#include "gui/theme/Theme.hpp"

#include <cmath>
#include <cstdio>

using namespace SDK::GUI;
using F = Theme::Font;

namespace {

constexpr int32_t kAnchorX = 120;
constexpr int32_t kAnchorY = 134;
constexpr float   kDegToRad = 0.017453292519943295f;

// Colors (chosen for crisp ABGR2222 watch display contrast).
constexpr uint32_t kColRoadPath  = 0x555555;
constexpr uint32_t kColRoadMinor = 0x808080;
constexpr uint32_t kColRoadMajor = 0xAAAAAA;
constexpr uint32_t kColWaterway  = 0x0055AA;
constexpr uint32_t kColRouteDone = 0x005555;
constexpr uint32_t kColRoute     = 0x00FF55;
constexpr uint32_t kColCrumb     = 0xAA5500;
constexpr uint32_t kColOffBg     = 0xAA0000;
constexpr uint32_t kColHudBg     = 0x000000;

void formatDistShort(char* buf, size_t n, float distM, bool imperial) {
    if (imperial) {
        const float ft = distM * 3.28084f;
        if (ft < 1000.0f) {
            std::snprintf(buf, n, "%d ft", static_cast<int>(ft));
        } else {
            std::snprintf(buf, n, "%.2f mi", distM / 1609.344f);
        }
    } else if (distM < 1000.0f) {
        std::snprintf(buf, n, "%d m", static_cast<int>(distM));
    } else {
        std::snprintf(buf, n, "%.2f km", distM / 1000.0f);
    }
}

void drawArrowCb(lv_event_t* e) {
    auto* snap = static_cast<const Nav::Snapshot*>(lv_event_get_user_data(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    if (!snap || !layer) {
        return;
    }
    if (snap->offCourse) {
        const float rel = snap->returnBearingDeg - snap->headingDeg;
        NavDraw::drawRotatedArrow(layer, 18, 18, 14, rel, Theme::rgb(0xFFAA00), 4);
    } else {
        NavDraw::drawTurnArrow(
            layer, 18, 18, 14,
            static_cast<Nav::TurnType>(snap->nextCueType),
            Theme::rgb(0xFFFFFF), 4);
    }
}

} // namespace

NavMapFace::NavMapFace(lv_obj_t* parent) {
    mRoot = Theme::container(parent, 0, 0, 240, 240);
    lv_obj_set_style_bg_color(mRoot, Theme::rgb(0x000000), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mRoot, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_event_cb(mRoot, &NavMapFace::drawEventCb, LV_EVENT_DRAW_MAIN, this);

    // Top status pill (zoom + remaining distance, or OFF COURSE).
    mTopBar = lv_obj_create(mRoot);
    lv_obj_remove_style_all(mTopBar);
    lv_obj_set_pos(mTopBar, 34, 6);
    lv_obj_set_size(mTopBar, 172, 26);
    lv_obj_set_style_radius(mTopBar, 13, LV_PART_MAIN);
    lv_obj_set_style_bg_color(mTopBar, Theme::rgb(kColHudBg), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mTopBar, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_color(mTopBar, Theme::rgb(0x555555), LV_PART_MAIN);
    lv_obj_set_style_border_width(mTopBar, 1, LV_PART_MAIN);
    mTopLabel = Theme::label(mTopBar, F::Regular16, "250m", 0, 3, 172);

    // Bottom turn cue overlay bar.
    mBottomBar = lv_obj_create(mRoot);
    lv_obj_remove_style_all(mBottomBar);
    lv_obj_set_pos(mBottomBar, 10, 178);
    lv_obj_set_size(mBottomBar, 220, 54);
    lv_obj_set_style_radius(mBottomBar, 12, LV_PART_MAIN);
    lv_obj_set_style_bg_color(mBottomBar, Theme::rgb(kColHudBg), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mBottomBar, LV_OPA_90, LV_PART_MAIN);
    lv_obj_set_style_border_color(mBottomBar, Theme::rgb(0x555555), LV_PART_MAIN);
    lv_obj_set_style_border_width(mBottomBar, 1, LV_PART_MAIN);

    mArrowBox = Theme::container(mBottomBar, 6, 9, 36, 36);
    lv_obj_add_event_cb(mArrowBox, &drawArrowCb, LV_EVENT_DRAW_MAIN, &mSnap);

    mBottomDist = Theme::label(mBottomBar, F::SemiBold25, "--", 46, 2, 168, LV_TEXT_ALIGN_LEFT);
    mBottomText = Theme::label(mBottomBar, F::Regular18, "Follow route", 46, 29, 168, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(mBottomText, LV_LABEL_LONG_DOT);
}

void NavMapFace::setRoute(const Nav::RouteData* route) {
    mRoute = (route && route->valid()) ? route : nullptr;
    lv_obj_invalidate(mRoot);
}

void NavMapFace::setNavData(const Nav::Snapshot& snap,
                            const Nav::BreadcrumbPt* breadcrumbs,
                            uint16_t breadcrumbCount,
                            bool imperial) {
    mSnap = snap;
    mBreadcrumbs = breadcrumbs;
    mBreadcrumbCount = breadcrumbCount;
    mImperial = imperial;

    char topBuf[40];
    if (snap.offCourse) {
        lv_obj_set_style_bg_color(mTopBar, Theme::rgb(kColOffBg), LV_PART_MAIN);
        std::snprintf(topBuf, sizeof(topBuf), "OFF COURSE %dm", static_cast<int>(snap.crossTrackM));
    } else {
        lv_obj_set_style_bg_color(mTopBar, Theme::rgb(kColHudBg), LV_PART_MAIN);
        char remBuf[16];
        formatDistShort(remBuf, sizeof(remBuf), snap.distRemainingM, imperial);
        std::snprintf(topBuf, sizeof(topBuf), "%um | %s", snap.zoomRadiusM, remBuf);
    }
    lv_label_set_text(mTopLabel, topBuf);

    if (snap.offCourse) {
        lv_label_set_text(mBottomDist, "Return to route");
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d m away", static_cast<int>(snap.crossTrackM));
        lv_label_set_text(mBottomText, buf);
    } else if (snap.hasNextCue) {
        char distBuf[20];
        formatDistShort(distBuf, sizeof(distBuf), snap.distToNextCueM, imperial);
        lv_label_set_text(mBottomDist, distBuf);
        lv_label_set_text(mBottomText, snap.nextCueText);
    } else {
        lv_label_set_text(mBottomDist, "Route");
        lv_label_set_text(mBottomText, mRoute ? mRoute->header.name : "No route");
    }

    lv_obj_invalidate(mRoot);
    lv_obj_invalidate(mArrowBox);
}

void NavMapFace::drawEventCb(lv_event_t* e) {
    auto* self = static_cast<NavMapFace*>(lv_event_get_user_data(e));
    if (self) {
        self->onDraw(lv_event_get_layer(e));
    }
}

void NavMapFace::onDraw(lv_layer_t* layer) {
    if (!layer || !mRoute || !mRoute->valid()) {
        return;
    }

    const float zoomM = (mSnap.zoomRadiusM >= 50) ? static_cast<float>(mSnap.zoomRadiusM) : 250.0f;
    const float pxPerDm = 11.0f / zoomM; // ~110 px radius for zoomRadiusM meters
    const float headingRad = mSnap.headingDeg * kDegToRad;
    const float cosH = std::cos(headingRad);
    const float sinH = std::sin(headingRad);

    // Center on runner position if available, else route start.
    const int32_t cxDm = mSnap.hasPosition ? mSnap.runnerXDm : mRoute->trackPts[0].xDm;
    const int32_t cyDm = mSnap.hasPosition ? mSnap.runnerYDm : mRoute->trackPts[0].yDm;

    auto toScreen = [&](int32_t xDm, int32_t yDm, int32_t& sx, int32_t& sy) {
        const float dx = static_cast<float>(xDm - cxDm);
        const float dy = static_cast<float>(yDm - cyDm);
        // Rotate heading-up: forward aligns with -Y (up on watch screen).
        const float rx = dx * cosH - dy * sinH;
        const float ry = dx * sinH + dy * cosH;
        sx = kAnchorX + static_cast<int32_t>(rx * pxPerDm);
        sy = kAnchorY - static_cast<int32_t>(ry * pxPerDm);
    };

    const int32_t cullRadiusDm = static_cast<int32_t>(zoomM * 16.0f);

    // 1. OSM corridor roads underneath.
    for (const auto& seg : mRoute->roadSegs) {
        if (seg.ptCount < 2) {
            continue;
        }
        if (seg.maxXDm < cxDm - cullRadiusDm || seg.minXDm > cxDm + cullRadiusDm ||
            seg.maxYDm < cyDm - cullRadiusDm || seg.minYDm > cyDm + cullRadiusDm) {
            continue;
        }
        lv_color_t col = Theme::rgb(kColRoadMinor);
        int32_t width = 1;
        switch (static_cast<Nav::RoadClass>(seg.roadClass)) {
            case Nav::RoadClass::Path:     col = Theme::rgb(kColRoadPath);  width = 1; break;
            case Nav::RoadClass::Minor:    col = Theme::rgb(kColRoadMinor); width = 1; break;
            case Nav::RoadClass::Major:    col = Theme::rgb(kColRoadMajor); width = 2; break;
            case Nav::RoadClass::Waterway: col = Theme::rgb(kColWaterway);  width = 2; break;
        }
        const size_t start = seg.startPt;
        const size_t end = start + seg.ptCount;
        if (end > mRoute->roadPts.size()) {
            continue;
        }
        for (size_t i = start + 1; i < end; ++i) {
            int32_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
            toScreen(mRoute->roadPts[i - 1].xDm, mRoute->roadPts[i - 1].yDm, x1, y1);
            toScreen(mRoute->roadPts[i].xDm, mRoute->roadPts[i].yDm, x2, y2);
            if ((x1 < -16 && x2 < -16) || (x1 > 256 && x2 > 256) ||
                (y1 < -16 && y2 < -16) || (y1 > 256 && y2 > 256)) {
                continue;
            }
            NavDraw::drawLine(layer, x1, y1, x2, y2, col, width);
        }
    }

    // 2. Completed route segments (muted teal underneath).
    const size_t ptCount = mRoute->trackPts.size();
    const size_t splitIdx = (mSnap.routeIdx < ptCount) ? mSnap.routeIdx : 0;
    const lv_color_t doneCol = Theme::rgb(kColRouteDone);
    for (size_t i = 1; i <= splitIdx && i < ptCount; ++i) {
        int32_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        toScreen(mRoute->trackPts[i - 1].xDm, mRoute->trackPts[i - 1].yDm, x1, y1);
        toScreen(mRoute->trackPts[i].xDm, mRoute->trackPts[i].yDm, x2, y2);
        if ((x1 < -20 && x2 < -20) || (x1 > 260 && x2 > 260) ||
            (y1 < -20 && y2 < -20) || (y1 > 260 && y2 > 260)) {
            continue;
        }
        NavDraw::drawLine(layer, x1, y1, x2, y2, doneCol, 3);
    }

    // 3. Breadcrumb trail already run (underneath upcoming route so out-and-back return stays bright).
    if (mBreadcrumbs && mBreadcrumbCount >= 2) {
        const lv_color_t crumbCol = Theme::rgb(kColCrumb);
        for (uint16_t i = 1; i < mBreadcrumbCount; ++i) {
            int32_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
            toScreen(mBreadcrumbs[i - 1].xDm, mBreadcrumbs[i - 1].yDm, x1, y1);
            toScreen(mBreadcrumbs[i].xDm, mBreadcrumbs[i].yDm, x2, y2);
            NavDraw::drawLine(layer, x1, y1, x2, y2, crumbCol, 2);
        }
    }

    // 4. Upcoming route segments on top in bright green + white direction chevrons every 30 px.
    const lv_color_t routeCol = Theme::rgb(kColRoute);
    const lv_color_t chevronCol = Theme::rgb(0xFFFFFF);
    const size_t startUpcoming = (splitIdx + 1 < ptCount) ? (splitIdx + 1) : ptCount;
    for (size_t i = startUpcoming; i < ptCount; ++i) {
        int32_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        toScreen(mRoute->trackPts[i - 1].xDm, mRoute->trackPts[i - 1].yDm, x1, y1);
        toScreen(mRoute->trackPts[i].xDm, mRoute->trackPts[i].yDm, x2, y2);
        if ((x1 < -20 && x2 < -20) || (x1 > 260 && x2 > 260) ||
            (y1 < -20 && y2 < -20) || (y1 > 260 && y2 > 260)) {
            continue;
        }
        NavDraw::drawLine(layer, x1, y1, x2, y2, routeCol, 5);
    }

    float accumPx = 15.0f;
    for (size_t i = startUpcoming; i < ptCount; ++i) {
        int32_t x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        toScreen(mRoute->trackPts[i - 1].xDm, mRoute->trackPts[i - 1].yDm, x1, y1);
        toScreen(mRoute->trackPts[i].xDm, mRoute->trackPts[i].yDm, x2, y2);
        const float dx = static_cast<float>(x2 - x1);
        const float dy = static_cast<float>(y2 - y1);
        const float segLen = std::sqrt(dx * dx + dy * dy);
        if (segLen < 1.0f) {
            continue;
        }
        const float ux = dx / segLen;
        const float uy = dy / segLen;
        float pos = accumPx;
        while (pos <= segLen) {
            const int32_t px = x1 + static_cast<int32_t>(ux * pos);
            const int32_t py = y1 + static_cast<int32_t>(uy * pos);
            if (px >= 18 && px <= 222 && py >= 38 && py <= 184) {
                NavDraw::drawChevron(layer, px, py, ux, uy, 5, chevronCol, 2);
            }
            pos += 30.0f;
        }
        accumPx = pos - segLen;
    }

    // 5. Runner chevron anchored at (120, 148) pointing straight up.
    const lv_color_t white = Theme::rgb(0xFFFFFF);
    const lv_color_t green = Theme::rgb(0x00FF55);
    NavDraw::drawLine(layer, kAnchorX, kAnchorY - 9, kAnchorX - 7, kAnchorY + 6, white, 4);
    NavDraw::drawLine(layer, kAnchorX, kAnchorY - 9, kAnchorX + 7, kAnchorY + 6, white, 4);
    NavDraw::drawLine(layer, kAnchorX, kAnchorY - 7, kAnchorX - 5, kAnchorY + 5, green, 2);
    NavDraw::drawLine(layer, kAnchorX, kAnchorY - 7, kAnchorX + 5, kAnchorY + 5, green, 2);
}
