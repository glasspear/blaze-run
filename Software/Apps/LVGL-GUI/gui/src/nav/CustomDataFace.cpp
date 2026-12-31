/**
 ******************************************************************************
 * @file    CustomDataFace.cpp
 * @brief   [BLAZE-RUN] Configurable 1/2/3/4-field LVGL data screen face.
 ******************************************************************************
 */

#include "gui/nav/CustomDataFace.hpp"

#include <cstdio>
#include <cstring>

#include "gui/Format.hpp"
#include "gui/Strings.hpp"
#include "gui/theme/Theme.hpp"

using namespace SDK::GUI;
using F = Theme::Font;

namespace {

uint32_t zoneColor(uint8_t zone)
{
    switch (zone) {
        case 1:  return Color::GRAY;
        case 2:  return Color::CYAN;
        case 3:  return Color::GREEN;
        case 4:  return Color::YELLOW_DARK;
        case 5:  return Color::RED;
        default: return Color::WHITE;
    }
}

uint8_t computeHrZone(float hr, const uint8_t* thresholds, uint8_t count)
{
    if (hr < App::Display::kMinHR || !thresholds || count == 0) {
        return 0;
    }
    for (uint8_t i = 0; i < count; ++i) {
        if (hr < static_cast<float>(thresholds[i])) {
            return static_cast<uint8_t>(i + 1 > 5 ? 5 : i + 1);
        }
    }
    return 5;
}

void formatField(RunProfile::FieldId id,
                 const Track::Data& data,
                 bool imperial,
                 bool is12h,
                 uint8_t hour,
                 uint8_t minute,
                 uint8_t batteryPct,
                 const uint8_t* hrThresholds,
                 uint8_t hrCount,
                 char* valBuf, size_t valCap,
                 char* unitBuf, size_t unitCap,
                 uint32_t& outColor)
{
    outColor = Color::WHITE;
    unitBuf[0] = '\0';

    switch (id) {
        case RunProfile::FieldId::Timer:
            Fmt::hms(valBuf, valCap, data.totalTime);
            break;
        case RunProfile::FieldId::Distance:
            Fmt::distanceTotal(valBuf, valCap, Fmt::distUnits(data.distance, imperial));
            std::strncpy(unitBuf, Fmt::units(imperial), unitCap - 1);
            break;
        case RunProfile::FieldId::Pace:
            Fmt::pace(valBuf, valCap, Fmt::paceUnits(data.pace, imperial));
            std::strncpy(unitBuf, imperial ? "/mi" : "/km", unitCap - 1);
            break;
        case RunProfile::FieldId::AvgPace:
            Fmt::pace(valBuf, valCap, Fmt::paceUnits(data.avgPace, imperial));
            std::strncpy(unitBuf, imperial ? "/mi" : "/km", unitCap - 1);
            break;
        case RunProfile::FieldId::LapPace:
            Fmt::pace(valBuf, valCap, Fmt::paceUnits(data.lapPace, imperial));
            std::strncpy(unitBuf, imperial ? "/mi" : "/km", unitCap - 1);
            break;
        case RunProfile::FieldId::LapDist:
            Fmt::distanceLap(valBuf, valCap, Fmt::distUnits(data.lapDistance, imperial));
            std::strncpy(unitBuf, Fmt::units(imperial), unitCap - 1);
            break;
        case RunProfile::FieldId::LapTime:
            Fmt::hms(valBuf, valCap, data.lapTime);
            break;
        case RunProfile::FieldId::Hr:
            Fmt::heartRate(valBuf, valCap, data.hr);
            std::strncpy(unitBuf, "bpm", unitCap - 1);
            break;
        case RunProfile::FieldId::HrZone: {
            const uint8_t z = computeHrZone(data.hr, hrThresholds, hrCount);
            if (z == 0) {
                std::strncpy(valBuf, Strings::kNoValue, valCap - 1);
            } else {
                std::snprintf(valBuf, valCap, "Z%u", static_cast<unsigned>(z));
                outColor = zoneColor(z);
            }
            break;
        }
        case RunProfile::FieldId::Cadence:
            if (data.cadenceSpm == 0) {
                std::strncpy(valBuf, Strings::kNoValue, valCap - 1);
            } else {
                std::snprintf(valBuf, valCap, "%u", static_cast<unsigned>(data.cadenceSpm));
                std::strncpy(unitBuf, "spm", unitCap - 1);
            }
            break;
        case RunProfile::FieldId::Elevation: {
            const float elev = imperial ? data.elevation * 3.28084f : data.elevation;
            std::snprintf(valBuf, valCap, "%ld", static_cast<long>(elev + (elev >= 0.0f ? 0.5f : -0.5f)));
            std::strncpy(unitBuf, imperial ? "ft" : "m", unitCap - 1);
            break;
        }
        case RunProfile::FieldId::ElevGain: {
            const float gain = imperial ? data.elevGainM * 3.28084f : data.elevGainM;
            std::snprintf(valBuf, valCap, "+%lu", static_cast<unsigned long>(gain < 0.0f ? 0.0f : gain + 0.5f));
            std::strncpy(unitBuf, imperial ? "ft" : "m", unitCap - 1);
            break;
        }
        case RunProfile::FieldId::Grade:
            if (!data.gradeValid) {
                std::strncpy(valBuf, Strings::kNoValue, valCap - 1);
            } else {
                const int32_t g = static_cast<int32_t>(
                    data.gradePct + (data.gradePct >= 0.0f ? 0.5f : -0.5f));
                std::snprintf(valBuf, valCap, "%+ld%%", static_cast<long>(g));
            }
            break;
        case RunProfile::FieldId::Speed: {
            const float spd = imperial ? data.speed * 2.23694f : data.speed * 3.6f;
            if (data.speed < 0.2f) {
                std::strncpy(valBuf, Strings::kNoValue, valCap - 1);
            } else {
                Fmt::fixed(valBuf, valCap, spd, 1);
                std::strncpy(unitBuf, imperial ? "mph" : "km/h", unitCap - 1);
            }
            break;
        }
        case RunProfile::FieldId::Calories:
            std::snprintf(valBuf, valCap, "%u", static_cast<unsigned>(data.calories));
            std::strncpy(unitBuf, "kcal", unitCap - 1);
            break;
        case RunProfile::FieldId::Clock: {
            uint8_t h = hour;
            if (is12h) {
                const uint8_t h12 = (h % 12 == 0) ? 12 : (h % 12);
                std::snprintf(valBuf, valCap, "%u:%02u", static_cast<unsigned>(h12), static_cast<unsigned>(minute));
                std::strncpy(unitBuf, h >= 12 ? "PM" : "AM", unitCap - 1);
            } else {
                std::snprintf(valBuf, valCap, "%02u:%02u", static_cast<unsigned>(h), static_cast<unsigned>(minute));
            }
            break;
        }
        case RunProfile::FieldId::Battery:
            std::snprintf(valBuf, valCap, "%u%%", static_cast<unsigned>(batteryPct));
            break;
        case RunProfile::FieldId::Laps:
            if (data.trackLapM > 0 && data.manualLapMode) {
                std::snprintf(valBuf, valCap, "%u", static_cast<unsigned>(data.manualLapCount));
                std::strncpy(unitBuf, "laps", unitCap - 1);
            } else if (data.trackLapM > 0) {
                const float estLaps = data.distance / static_cast<float>(data.trackLapM);
                Fmt::fixed(valBuf, valCap, estLaps, 1);
                std::strncpy(unitBuf, "~laps", unitCap - 1);
            } else {
                std::snprintf(valBuf, valCap, "%u", static_cast<unsigned>(data.lapNum + 1));
                std::strncpy(unitBuf, "lap", unitCap - 1);
            }
            break;
        default:
            std::strncpy(valBuf, Strings::kNoValue, valCap - 1);
            break;
    }
    valBuf[valCap - 1] = '\0';
    unitBuf[unitCap - 1] = '\0';
}

void placeSlot(lv_obj_t* label, lv_obj_t* value, lv_obj_t* unit,
               F labelFont, F valueFont,
               int32_t x, int32_t w,
               int32_t labelY, int32_t valueY, int32_t unitY,
               bool visible)
{
    Theme::setHidden(label, !visible);
    Theme::setHidden(value, !visible);
    Theme::setHidden(unit, !visible);
    if (!visible) {
        return;
    }
    lv_obj_set_style_text_font(label, Theme::font(labelFont), 0);
    lv_obj_set_pos(label, x, labelY);
    lv_obj_set_width(label, w);

    lv_obj_set_style_text_font(value, Theme::font(valueFont), 0);
    lv_obj_set_pos(value, x, valueY);
    lv_obj_set_width(value, w);

    lv_obj_set_pos(unit, x, unitY);
    lv_obj_set_width(unit, w);
}

} // namespace

CustomDataFace::CustomDataFace(lv_obj_t* parent)
{
    mRoot = Theme::container(parent, 0, 0, 240, 240);
    lv_obj_add_flag(mRoot, LV_OBJ_FLAG_HIDDEN);

    mHLineMid = Theme::hline(mRoot, 35, 119, 170);
    mHLineTop = Theme::hline(mRoot, 35, 79, 170);
    mHLineBot = Theme::hline(mRoot, 35, 159, 170);
    mVLineMid = Theme::vline(mRoot, 119, 79, 80);

    for (uint8_t i = 0; i < RunProfile::kMaxFields; ++i) {
        mSlots[i].label = Theme::label(mRoot, F::Italic18, "", 0, 0, 240);
        mSlots[i].value = Theme::label(mRoot, F::SemiBold35, Strings::kNoValue, 0, 0, 240);
        mSlots[i].unit  = Theme::label(mRoot, F::Regular14, "", 0, 0, 240, LV_TEXT_ALIGN_CENTER, Color::GRAY);
    }
}

void CustomDataFace::configure(const RunProfile::DataScreen& screen)
{
    mScreen = screen;
    const uint8_t lay = (screen.layout >= 1 && screen.layout <= 4) ? screen.layout : 3;

    Theme::setHidden(mHLineMid, lay != 2);
    Theme::setHidden(mHLineTop, lay < 3);
    Theme::setHidden(mHLineBot, lay < 3);
    Theme::setHidden(mVLineMid, lay != 4);

    for (uint8_t i = 0; i < RunProfile::kMaxFields; ++i) {
        lv_label_set_text(mSlots[i].label, i < lay ? RunProfile::fieldLabel(screen.fields[i]) : "");
    }

    if (lay == 1) {
        placeSlot(mSlots[0].label, mSlots[0].value, mSlots[0].unit,
                  F::Italic20, F::SemiBold60, 0, 240, 56, 86, 156, true);
        for (uint8_t i = 1; i < 4; ++i) {
            placeSlot(mSlots[i].label, mSlots[i].value, mSlots[i].unit,
                      F::Italic18, F::SemiBold35, 0, 240, 0, 0, 0, false);
        }
    } else if (lay == 2) {
        placeSlot(mSlots[0].label, mSlots[0].value, mSlots[0].unit,
                  F::Italic18, F::SemiBold40, 0, 240, 30, 54, 98, true);
        placeSlot(mSlots[1].label, mSlots[1].value, mSlots[1].unit,
                  F::Italic18, F::SemiBold40, 0, 240, 130, 154, 198, true);
        for (uint8_t i = 2; i < 4; ++i) {
            placeSlot(mSlots[i].label, mSlots[i].value, mSlots[i].unit,
                      F::Italic18, F::SemiBold35, 0, 240, 0, 0, 0, false);
        }
    } else if (lay == 3) {
        placeSlot(mSlots[0].label, mSlots[0].value, mSlots[0].unit,
                  F::Italic18, F::SemiBold35, 0, 240, 10, 30, 62, true);
        placeSlot(mSlots[1].label, mSlots[1].value, mSlots[1].unit,
                  F::Italic18, F::SemiBold35, 0, 240, 86, 108, 141, true);
        placeSlot(mSlots[2].label, mSlots[2].value, mSlots[2].unit,
                  F::Italic18, F::SemiBold35, 0, 240, 164, 184, 217, true);
        placeSlot(mSlots[3].label, mSlots[3].value, mSlots[3].unit,
                  F::Italic18, F::SemiBold35, 0, 240, 0, 0, 0, false);
    } else {
        placeSlot(mSlots[0].label, mSlots[0].value, mSlots[0].unit,
                  F::Italic18, F::SemiBold35, 0, 240, 10, 30, 62, true);
        placeSlot(mSlots[1].label, mSlots[1].value, mSlots[1].unit,
                  F::Italic18, F::SemiBold30, 6, 110, 86, 109, 140, true);
        placeSlot(mSlots[2].label, mSlots[2].value, mSlots[2].unit,
                  F::Italic18, F::SemiBold30, 124, 110, 86, 109, 140, true);
        placeSlot(mSlots[3].label, mSlots[3].value, mSlots[3].unit,
                  F::Italic18, F::SemiBold35, 0, 240, 164, 184, 217, true);
    }
}

void CustomDataFace::update(const Track::Data& data,
                            bool imperial,
                            bool is12h,
                            uint8_t hour,
                            uint8_t minute,
                            uint8_t batteryPct,
                            const uint8_t* hrThresholds,
                            uint8_t hrCount)
{
    const uint8_t lay = (mScreen.layout >= 1 && mScreen.layout <= 4) ? mScreen.layout : 3;
    char valBuf[24];
    char unitBuf[12];
    for (uint8_t i = 0; i < lay; ++i) {
        uint32_t col = Color::WHITE;
        formatField(mScreen.fields[i], data, imperial, is12h, hour, minute, batteryPct,
                    hrThresholds, hrCount, valBuf, sizeof(valBuf), unitBuf, sizeof(unitBuf), col);
        lv_label_set_text(mSlots[i].value, valBuf);
        lv_obj_set_style_text_color(mSlots[i].value, Theme::rgb(col), 0);
        lv_label_set_text(mSlots[i].unit, unitBuf);
    }
}
