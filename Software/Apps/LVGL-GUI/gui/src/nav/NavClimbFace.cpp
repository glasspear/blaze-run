#include "gui/nav/NavClimbFace.hpp"

#include <algorithm>
#include <cstdio>

#include "gui/Assets.hpp"
#include "gui/theme/Theme.hpp"

namespace {

constexpr int32_t kGraphX = 24;
constexpr int32_t kGraphY = 66;
constexpr int32_t kGraphW = 192;
constexpr int32_t kGraphH = 104;

lv_color_t gradeColor(float gradePct) {
    if (gradePct >= 8.0f) {
        return lv_color_make(0xFF, 0x44, 0x44); // steep red
    }
    if (gradePct >= 4.0f) {
        return lv_color_make(0xFF, 0xAA, 0x00); // moderate amber
    }
    return lv_color_make(0x00, 0xCC, 0x66); // runnable green
}

} // namespace

NavClimbFace::NavClimbFace(lv_obj_t* parent) {
    mRoot = lv_obj_create(parent);
    lv_obj_remove_style_all(mRoot);
    lv_obj_set_size(mRoot, 240, 240);
    lv_obj_set_style_bg_color(mRoot, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(mRoot, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(mRoot, &NavClimbFace::drawEventCb, LV_EVENT_DRAW_MAIN, this);

    mTopLabel = lv_label_create(mRoot);
    lv_obj_set_style_text_font(mTopLabel, &poppins_semibold_20, 0);
    lv_obj_set_style_text_color(mTopLabel, lv_color_make(0xFF, 0xAA, 0x00), 0);
    lv_label_set_text(mTopLabel, "CLIMB");
    lv_obj_align(mTopLabel, LV_ALIGN_TOP_MID, 0, 18);

    mGradeLabel = lv_label_create(mRoot);
    lv_obj_set_style_text_font(mGradeLabel, &poppins_regular_18, 0);
    lv_obj_set_style_text_color(mGradeLabel, lv_color_white(), 0);
    lv_label_set_text(mGradeLabel, "0.0%");
    lv_obj_align(mGradeLabel, LV_ALIGN_TOP_MID, 0, 42);

    mDistLabel = lv_label_create(mRoot);
    lv_obj_set_style_text_font(mDistLabel, &poppins_semibold_25, 0);
    lv_obj_set_style_text_color(mDistLabel, lv_color_white(), 0);
    lv_label_set_text(mDistLabel, "--");
    lv_obj_align(mDistLabel, LV_ALIGN_BOTTOM_MID, -46, -28);

    mGainLabel = lv_label_create(mRoot);
    lv_obj_set_style_text_font(mGainLabel, &poppins_semibold_25, 0);
    lv_obj_set_style_text_color(mGainLabel, lv_color_make(0x00, 0xCC, 0x66), 0);
    lv_label_set_text(mGainLabel, "--");
    lv_obj_align(mGainLabel, LV_ALIGN_BOTTOM_MID, 46, -28);
}

void NavClimbFace::setRoute(const Nav::RouteData* route) {
    mRoute = route;
    lv_obj_invalidate(mRoot);
}

void NavClimbFace::setNavData(const Nav::Snapshot& snap, bool imperial) {
    mSnap = snap;
    mImperial = imperial;

    char buf[32];
    if (snap.climbCount == 0) {
        lv_label_set_text(mTopLabel, "CLIMBS");
        lv_label_set_text(mGradeLabel, "None");
        lv_label_set_text(mDistLabel, "--");
        lv_label_set_text(mGainLabel, "--");
        lv_obj_invalidate(mRoot);
        return;
    }

    if (snap.onClimb) {
        std::snprintf(buf, sizeof(buf), "CLIMB %u/%u",
                      static_cast<unsigned>(snap.climbIdx + 1),
                      static_cast<unsigned>(snap.climbCount));
        lv_obj_set_style_text_color(mTopLabel, lv_color_make(0xFF, 0xAA, 0x00), 0);
    } else {
        std::snprintf(buf, sizeof(buf), "NEXT %u/%u",
                      static_cast<unsigned>(snap.climbIdx + 1),
                      static_cast<unsigned>(snap.climbCount));
        lv_obj_set_style_text_color(mTopLabel, lv_color_make(0x00, 0xCC, 0xAA), 0);
    }
    lv_label_set_text(mTopLabel, buf);

    const float avgPct = static_cast<float>(snap.climbAvgGradeBp) * 0.01f;
    std::snprintf(buf, sizeof(buf), "%.1f%% avg", avgPct);
    lv_label_set_text(mGradeLabel, buf);

    if (imperial) {
        const float mi = static_cast<float>(snap.climbDistRemM) / 1609.344f;
        if (mi >= 0.25f) {
            std::snprintf(buf, sizeof(buf), "%.2f mi", mi);
        } else {
            const int ft = static_cast<int>(static_cast<float>(snap.climbDistRemM) * 3.28084f + 0.5f);
            std::snprintf(buf, sizeof(buf), "%d ft", ft);
        }
        lv_label_set_text(mDistLabel, buf);
        const int gainFt = static_cast<int>(static_cast<float>(snap.climbGainRemM) * 3.28084f + 0.5f);
        std::snprintf(buf, sizeof(buf), "+%d ft", gainFt);
        lv_label_set_text(mGainLabel, buf);
    } else {
        if (snap.climbDistRemM >= 1000) {
            std::snprintf(buf, sizeof(buf), "%.2f km", static_cast<float>(snap.climbDistRemM) * 0.001f);
        } else {
            std::snprintf(buf, sizeof(buf), "%u m", static_cast<unsigned>(snap.climbDistRemM));
        }
        lv_label_set_text(mDistLabel, buf);
        std::snprintf(buf, sizeof(buf), "+%u m", static_cast<unsigned>(snap.climbGainRemM));
        lv_label_set_text(mGainLabel, buf);
    }

    lv_obj_invalidate(mRoot);
}

void NavClimbFace::drawEventCb(lv_event_t* e) {
    auto* self = static_cast<NavClimbFace*>(lv_event_get_user_data(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    if (self && layer) {
        self->onDraw(layer);
    }
}

void NavClimbFace::onDraw(lv_layer_t* layer) {
    if (!mRoute || mRoute->climbs.empty() || mRoute->trackElevDm.size() < 2) {
        return;
    }
    const size_t ci = std::min(static_cast<size_t>(mSnap.climbIdx), mRoute->climbs.size() - 1);
    const Nav::UrouteClimb& c = mRoute->climbs[ci];
    const size_t sIdx = std::min(static_cast<size_t>(c.startIdx), mRoute->trackElevDm.size() - 1);
    const size_t eIdx = std::min(static_cast<size_t>(c.endIdx), mRoute->trackElevDm.size() - 1);
    if (eIdx <= sIdx) {
        return;
    }

    int16_t minEle = 32767;
    int16_t maxEle = -32767;
    for (size_t i = sIdx; i <= eIdx; ++i) {
        const int16_t e = mRoute->trackElevDm[i];
        if (e == Nav::kInvalidElevDm) {
            continue;
        }
        if (e < minEle) minEle = e;
        if (e > maxEle) maxEle = e;
    }
    if (maxEle <= minEle) {
        return;
    }

    const float spanEle = static_cast<float>(maxEle - minEle);
    const uint32_t startDm = mRoute->trackPts[sIdx].cumDistDm;
    const uint32_t endDm = mRoute->trackPts[eIdx].cumDistDm;
    const float spanDist = static_cast<float>(endDm > startDm ? (endDm - startDm) : 1);

    // Subtle baseline.
    lv_draw_line_dsc_t baseDsc;
    lv_draw_line_dsc_init(&baseDsc);
    baseDsc.color = lv_color_make(0x44, 0x44, 0x44);
    baseDsc.width = 1;
    baseDsc.p1 = { static_cast<lv_value_precise_t>(kGraphX), static_cast<lv_value_precise_t>(kGraphY + kGraphH) };
    baseDsc.p2 = { static_cast<lv_value_precise_t>(kGraphX + kGraphW), static_cast<lv_value_precise_t>(kGraphY + kGraphH) };
    lv_draw_line(layer, &baseDsc);

    // Sample up to 32 segments across the climb, color-coded by grade.
    constexpr size_t kSteps = 32;
    int32_t prevX = kGraphX;
    int32_t prevY = kGraphY + kGraphH;
    int16_t prevEle = mRoute->trackElevDm[sIdx];
    uint32_t prevDistDm = startDm;
    bool havePrev = (prevEle != Nav::kInvalidElevDm);
    if (havePrev) {
        prevY = kGraphY + kGraphH - static_cast<int32_t>((static_cast<float>(prevEle - minEle) / spanEle) * kGraphH);
    }

    for (size_t step = 1; step <= kSteps; ++step) {
        const size_t idx = sIdx + (step * (eIdx - sIdx)) / kSteps;
        const int16_t e = mRoute->trackElevDm[idx];
        if (e == Nav::kInvalidElevDm) {
            continue;
        }
        const uint32_t d = mRoute->trackPts[idx].cumDistDm;
        const float xf = static_cast<float>(d - startDm) / spanDist;
        const int32_t x = kGraphX + static_cast<int32_t>(xf * kGraphW);
        const int32_t y = kGraphY + kGraphH - static_cast<int32_t>((static_cast<float>(e - minEle) / spanEle) * kGraphH);

        if (havePrev) {
            const float runM = static_cast<float>(d > prevDistDm ? (d - prevDistDm) : 1) * 0.1f;
            const float riseM = static_cast<float>(e - prevEle) * 0.1f;
            const float gPct = (riseM / runM) * 100.0f;

            lv_draw_line_dsc_t segDsc;
            lv_draw_line_dsc_init(&segDsc);
            segDsc.color = gradeColor(gPct);
            segDsc.width = 4;
            segDsc.round_start = 1;
            segDsc.round_end = 1;
            segDsc.p1 = { static_cast<lv_value_precise_t>(prevX), static_cast<lv_value_precise_t>(prevY) };
            segDsc.p2 = { static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(y) };
            lv_draw_line(layer, &segDsc);
        }
        prevX = x;
        prevY = y;
        prevEle = e;
        prevDistDm = d;
        havePrev = true;
    }

    // Current position marker when on the climb.
    if (mSnap.onClimb) {
        const float frac = static_cast<float>(mSnap.climbProgressQ8) / 255.0f;
        const int32_t mx = kGraphX + static_cast<int32_t>(frac * kGraphW);
        lv_draw_line_dsc_t curDsc;
        lv_draw_line_dsc_init(&curDsc);
        curDsc.color = lv_color_white();
        curDsc.width = 2;
        curDsc.p1 = { static_cast<lv_value_precise_t>(mx), static_cast<lv_value_precise_t>(kGraphY) };
        curDsc.p2 = { static_cast<lv_value_precise_t>(mx), static_cast<lv_value_precise_t>(kGraphY + kGraphH) };
        lv_draw_line(layer, &curDsc);

        const size_t curIdx = sIdx + static_cast<size_t>(frac * static_cast<float>(eIdx - sIdx));
        const int16_t curEle = mRoute->trackElevDm[curIdx];
        if (curEle != Nav::kInvalidElevDm) {
            const int32_t my = kGraphY + kGraphH - static_cast<int32_t>((static_cast<float>(curEle - minEle) / spanEle) * kGraphH);
            lv_draw_rect_dsc_t dotDsc;
            lv_draw_rect_dsc_init(&dotDsc);
            dotDsc.bg_color = lv_color_white();
            dotDsc.bg_opa = LV_OPA_COVER;
            dotDsc.radius = LV_RADIUS_CIRCLE;
            lv_area_t dotArea = { mx - 4, my - 4, mx + 4, my + 4 };
            lv_draw_rect(layer, &dotDsc, &dotArea);
        }
    }
}
