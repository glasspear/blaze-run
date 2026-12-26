/**
 ******************************************************************************
 * @file    CustomDataFace.hpp
 * @brief   [BLAZE-RUN] Configurable 1/2/3/4-field LVGL data screen face driven
 *          by RunProfile::DataScreen synced from Blaze.
 ******************************************************************************
 */

#ifndef CUSTOM_DATA_FACE_HPP
#define CUSTOM_DATA_FACE_HPP

#include <cstdint>

#include "lvgl.h"
#include "RunProfile.hpp"
#include "Track.hpp"

class CustomDataFace
{
public:
    explicit CustomDataFace(lv_obj_t* parent);

    lv_obj_t* root() const { return mRoot; }
    void configure(const RunProfile::DataScreen& screen);
    void update(const Track::Data& data,
                bool imperial,
                bool is12h,
                uint8_t hour,
                uint8_t minute,
                uint8_t batteryPct,
                const uint8_t* hrThresholds,
                uint8_t hrCount);

private:
    struct Slot {
        lv_obj_t* label = nullptr;
        lv_obj_t* value = nullptr;
        lv_obj_t* unit  = nullptr;
    };

    lv_obj_t*              mRoot      = nullptr;
    lv_obj_t*              mHLineMid  = nullptr;
    lv_obj_t*              mHLineTop  = nullptr;
    lv_obj_t*              mHLineBot  = nullptr;
    lv_obj_t*              mVLineMid  = nullptr;
    Slot                   mSlots[RunProfile::kMaxFields] = {};
    RunProfile::DataScreen mScreen {};
};

#endif // CUSTOM_DATA_FACE_HPP
