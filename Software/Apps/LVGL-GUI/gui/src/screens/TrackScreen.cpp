/**
 ******************************************************************************
 * @file    TrackScreen.cpp
 * @brief   The live activity screen (see TrackScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Assets.hpp"
#include "gui/Format.hpp"
#include "gui/Strings.hpp"

#include <cstring>

#include "SDK/Utils/ClockTime.hpp"
#include "SDK/Workout/WorkoutProgram.hpp"

using namespace SDK::GUI;
using F = Theme::Font;

namespace
{
// Status face clock geometry (TrackFaceStatus.hpp).
constexpr int32_t kTimeY       = 63;
constexpr int32_t kMeridiemY   = 105;
constexpr int32_t kMeridiemGap = 5;

// Interval phase accents (TrackFaceIntervals).
constexpr uint32_t kIvNeutral = Color::WHITE;
constexpr uint32_t kIvRun     = Color::CYAN;
constexpr uint32_t kIvRest    = Color::WHITE;  // amber means too slow on a workout

/// @p runWalk: Run/Walk, whose REST phase is a walk.
const char* phaseTitle(Track::IntervalsPhase phase, bool runWalk)
{
    switch (phase) {
        case Track::IntervalsPhase::RUN:       return "RUN";
        case Track::IntervalsPhase::REST:      return runWalk ? "WALK" : "REST";
        case Track::IntervalsPhase::COOL_DOWN: return "COOL DOWN";
        default:                               return "WARM UP";
    }
}

void setHidden(lv_obj_t* obj, bool hidden)
{
    if (!obj) {
        return;
    }
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}
} // namespace

TrackScreen::TrackScreen(Model& model)
    : Screen(model)
{
}

void TrackScreen::build()
{
    mIndicator = std::make_unique<Widgets::ScrollIndicator>(mRoot, Widgets::ScrollIndicator::kSmall);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::NONE, Widgets::Buttons::AMBER);

    // [BLAZE-RUN] Build only the faces needed for this run to stay well within
    // the watch's 48 KB LVGL widget pool during MainScreen -> TrackScreen switches.
    const Track::Data& data = mModel.getTrackData();
    const RunProfile::Profile* prof = mModel.getActiveProfile();
    const Nav::RouteData* route = mModel.getActiveRoute();
    const bool isWorkout   = data.workoutMode;
    const bool isIntervals = !isWorkout && data.intervalsMode;
    const bool hasCustom   = (prof != nullptr && prof->screenCount > 0);
    const bool hasRoute    = (route != nullptr && route->valid());
    const bool needMap     = hasRoute && (!hasCustom || prof->showMap);
    const bool needClimb   = hasRoute && !route->climbs.empty();

    buildFaceStatus();
    if (hasCustom) {
        mCustomFace = std::make_unique<CustomDataFace>(mRoot);
    } else {
        buildFaceLap();
        buildFacePace();
        buildFaceTotal();
    }
    if (isIntervals) {
        buildFaceIntervals();
    }
    if (isWorkout) {
        mWorkoutGauge = std::make_unique<WorkoutFaceGauge>(mRoot);
        mWorkoutStep  = std::make_unique<WorkoutFaceStep>(mRoot);
        mWorkoutNext  = std::make_unique<WorkoutStepCard>(mRoot);
    }
    if (needMap) {
        mNavMapFace = std::make_unique<NavMapFace>(mRoot);
    }
    if (needClimb) {
        mNavClimbFace = std::make_unique<NavClimbFace>(mRoot);
    }

    // [BLAZE-RUN] Subtle PAUSED banner shown while auto-paused or manually paused.
    mPauseBanner = lv_obj_create(mRoot);
    lv_obj_set_size(mPauseBanner, 84, 20);
    lv_obj_align(mPauseBanner, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_set_style_bg_color(mPauseBanner, lv_color_hex(Color::YELLOW_DARK), 0);
    lv_obj_set_style_bg_opa(mPauseBanner, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(mPauseBanner, 0, 0);
    lv_obj_set_style_radius(mPauseBanner, 10, 0);
    lv_obj_set_style_pad_all(mPauseBanner, 0, 0);
    lv_obj_remove_flag(mPauseBanner, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* pLbl = lv_label_create(mPauseBanner);
    lv_label_set_text(pLbl, "PAUSED");
    lv_obj_set_style_text_font(pLbl, Theme::font(F::Regular14), 0);
    lv_obj_set_style_text_color(pLbl, lv_color_hex(Color::BLACK), 0);
    lv_obj_center(pLbl);
    lv_obj_add_flag(mPauseBanner, LV_OBJ_FLAG_HIDDEN);
}

void TrackScreen::buildFaceIntervals()
{
    lv_obj_t* f = mFaceIntervals = Theme::container(mRoot, 0, 0, 240, 240);
    mIvRepeats     = Theme::label(f, F::Italic18, "", 80, 202, 80);
    mIvRunIcon     = Theme::image(f, &img_runningman_46x46, 97, 167);
    mIvHr          = Theme::label(f, F::SemiBold35, Strings::kNoValue, 40, 162, 160);
    mIvPace        = Theme::label(f, F::SemiBold35, Strings::kNoValue, 40, 162, 160);
    mIvHeartIcon   = Theme::image(f, &img_heart_30x30, 105, 137);
    mIvPaceIcon    = Theme::image(f, &img_pace_30x30, 105, 137);
    mIntervalsTimer = std::make_unique<Widgets::IntervalsTimer>(f, 25, 41);
    mIntervalsTitle = std::make_unique<Widgets::Title>(f, "WARM UP");
}

void TrackScreen::buildFaceTotal()
{
    lv_obj_t* f = mFaceTotal = Theme::container(mRoot, 0, 0, 240, 240);
    Theme::label(f, F::Italic18, "Pace", 0, 10, 240);
    // Value boxes are wider than the design's so a slow pace ("22:00") is not clipped.
    mPaceValue = Theme::label(f, F::SemiBold40, Strings::kNoValue, 0, 30, 240);
    Theme::hline(f, 35, 79, 170);
    Theme::label(f, F::Italic18, "Distance", 0, 88, 240);
    mDistanceValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 53, 111, 134);
    mDistanceUnits = Theme::label(f, F::Regular18, Strings::kKm, 178, 129, 45, LV_TEXT_ALIGN_LEFT);
    mTrackLapsLabel = Theme::label(f, F::Regular14, "", 0, 143, 240, LV_TEXT_ALIGN_CENTER, Color::CYAN);
    lv_obj_add_flag(mTrackLapsLabel, LV_OBJ_FLAG_HIDDEN);
    Theme::hline(f, 35, 159, 170);
    mTimerValue = Theme::label(f, F::SemiBold35, "0:00:00", 35, 162, 170);
    Theme::label(f, F::Italic18, "Timer", 0, 204, 240);
}

void TrackScreen::buildFaceLap()
{
    lv_obj_t* f = mFaceLap = Theme::container(mRoot, 0, 0, 240, 240);
    mHrZone  = std::make_unique<Widgets::HeartRateZone>(f, 15, 4);
    mHrValue = Theme::label(f, F::SemiBold40, Strings::kNoValue, 75, 29, 90);
    Theme::label(f, F::Regular18, "HR", 160, 50, 45, LV_TEXT_ALIGN_LEFT);
    Theme::hline(f, 35, 79, 170);
    Theme::label(f, F::Italic18, "Lap Pace", 20, 88, 88);
    // Same centres as the design (68 and 173) but wide enough for "22:00".
    mLapPaceValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 9, 111, 118);
    Theme::vline(f, 119, 79, 80);
    Theme::label(f, F::Italic18, "Lap Dist.", 132, 88, 88);
    mLapDistValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 114, 111, 118);
    Theme::hline(f, 35, 159, 170);
    mLapTimerValue = Theme::label(f, F::SemiBold35, "0:00:00", 35, 162, 170);
    Theme::label(f, F::Italic18, "Lap Time", 75, 204, 91);
}

void TrackScreen::buildFacePace()
{
    lv_obj_t* f = mFacePace = Theme::container(mRoot, 0, 0, 240, 240);
    // Top: the totals face's distance row (same x, widths and fonts), raised
    // into the top slot under the caption, at the totals face's top caption
    // and value y. "99.99 km" stays at least 11 px inside the round display.
    Theme::label(f, F::Italic18, "Distance", 0, 10, 240);
    mPfDistanceValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 53, 30, 134);
    mPfDistanceUnits = Theme::label(f, F::Regular18, Strings::kKm, 178, 48, 45, LV_TEXT_ALIGN_LEFT);
    Theme::hline(f, 35, 79, 170);
    // Middle: the lap face's two-column row.
    Theme::label(f, F::Italic18, "Avg Lap", 20, 88, 88);
    mPfAvgLapValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 9, 111, 118);
    Theme::vline(f, 119, 79, 80);
    Theme::label(f, F::Italic18, "Avg Pace", 132, 88, 88);
    mPfAvgPaceValue = Theme::label(f, F::SemiBold35, Strings::kNoValue, 114, 111, 118);
    Theme::hline(f, 35, 159, 170);
    // Bottom: the totals face's timer.
    mPfTimerValue = Theme::label(f, F::SemiBold35, "0:00:00", 35, 162, 170);
    Theme::label(f, F::Italic18, "Timer", 0, 204, 240);
}

void TrackScreen::buildFaceStatus()
{
    lv_obj_t* f = mFaceStatus = Theme::container(mRoot, 0, 0, 240, 240);
    mSensorRow = std::make_unique<Widgets::SensorStatusRow>(f, 0, 20, 240, 24);
    Theme::hline(f, 35, 62, 170);
    // Digits and AM/PM are sized to their text and centred as a group in setTime().
    mDayTime = Theme::label(f, F::SemiBold60, "--:--", 0, kTimeY, LV_SIZE_CONTENT, LV_TEXT_ALIGN_LEFT);
    mMeridiem = Theme::label(f, F::Medium18, "AM", 0, kMeridiemY, LV_SIZE_CONTENT, LV_TEXT_ALIGN_LEFT);
    lv_obj_add_flag(mMeridiem, LV_OBJ_FLAG_HIDDEN);
    Theme::hline(f, 35, 136, 170);
    mBattery = std::make_unique<Widgets::Battery>(f, 76, 153);
    mPercent = Theme::label(f, F::Medium25, "0%", 42, 187, 157);
}

const uint16_t* TrackScreen::faces(uint16_t& count) const
{
    // [BLAZE-RUN] Include ID_MAP face and custom profile data screens when loaded.
    const bool hasRoute = (mModel.getActiveRoute() != nullptr && mModel.getActiveRoute()->valid());
    const bool hasClimbs = hasRoute && !mModel.getActiveRoute()->climbs.empty();
    const RunProfile::Profile* prof = mModel.getActiveProfile();
    if (prof != nullptr && prof->screenCount > 0) {
        static uint16_t sDynamic[14];
        uint16_t n = 0;
        if (mMode == Mode::Workout) {
            sDynamic[n++] = FaceId::ID_WORKOUT_GAUGE;
            sDynamic[n++] = FaceId::ID_WORKOUT_STEP;
            sDynamic[n++] = FaceId::ID_WORKOUT_NEXT;
        } else if (mMode == Mode::Intervals) {
            sDynamic[n++] = FaceId::ID_INTERVALS;
        }
        for (uint8_t i = 0; i < prof->screenCount && i < RunProfile::kMaxScreens; ++i) {
            sDynamic[n++] = static_cast<uint16_t>(FaceId::ID_CUSTOM_0 + i);
        }
        if (hasRoute && prof->showMap) {
            sDynamic[n++] = FaceId::ID_MAP;
        }
        if (hasClimbs) {
            sDynamic[n++] = FaceId::ID_CLIMB;
        }
        sDynamic[n++] = FaceId::ID_TRACK3;
        count = n;
        return sDynamic;
    }

    if (hasRoute) {
        static uint16_t sRouteFallback[10];
        uint16_t n = 0;
        if (mMode == Mode::Workout) {
            sRouteFallback[n++] = FaceId::ID_WORKOUT_GAUGE;
            sRouteFallback[n++] = FaceId::ID_MAP;
            if (hasClimbs) sRouteFallback[n++] = FaceId::ID_CLIMB;
            sRouteFallback[n++] = FaceId::ID_WORKOUT_STEP;
            sRouteFallback[n++] = FaceId::ID_WORKOUT_NEXT;
            sRouteFallback[n++] = FaceId::ID_TRACK1;
            sRouteFallback[n++] = FaceId::ID_TRACK2;
            sRouteFallback[n++] = FaceId::ID_TRACK_PACE;
            sRouteFallback[n++] = FaceId::ID_TRACK3;
        } else if (mMode == Mode::Intervals) {
            sRouteFallback[n++] = FaceId::ID_INTERVALS;
            sRouteFallback[n++] = FaceId::ID_MAP;
            if (hasClimbs) sRouteFallback[n++] = FaceId::ID_CLIMB;
            sRouteFallback[n++] = FaceId::ID_TRACK1;
            sRouteFallback[n++] = FaceId::ID_TRACK2;
            sRouteFallback[n++] = FaceId::ID_TRACK_PACE;
            sRouteFallback[n++] = FaceId::ID_TRACK3;
        } else {
            sRouteFallback[n++] = FaceId::ID_TRACK1;
            sRouteFallback[n++] = FaceId::ID_MAP;
            if (hasClimbs) sRouteFallback[n++] = FaceId::ID_CLIMB;
            sRouteFallback[n++] = FaceId::ID_TRACK2;
            sRouteFallback[n++] = FaceId::ID_TRACK_PACE;
            sRouteFallback[n++] = FaceId::ID_TRACK3;
        }
        count = n;
        return sRouteFallback;
    }

    static const uint16_t kWorkout[] = {
        FaceId::ID_WORKOUT_GAUGE, FaceId::ID_WORKOUT_STEP, FaceId::ID_WORKOUT_NEXT,
        FaceId::ID_TRACK1, FaceId::ID_TRACK2, FaceId::ID_TRACK_PACE, FaceId::ID_TRACK3,
    };
    static const uint16_t kIntervals[] = {
        FaceId::ID_INTERVALS, FaceId::ID_TRACK1, FaceId::ID_TRACK2, FaceId::ID_TRACK_PACE,
        FaceId::ID_TRACK3,
    };
    static const uint16_t kFree[] = {
        FaceId::ID_TRACK1, FaceId::ID_TRACK2, FaceId::ID_TRACK_PACE, FaceId::ID_TRACK3,
    };

    switch (mMode) {
        case Mode::Workout:
            count = sizeof(kWorkout) / sizeof(kWorkout[0]);
            return kWorkout;
        case Mode::Intervals:
            count = sizeof(kIntervals) / sizeof(kIntervals[0]);
            return kIntervals;
        default:
            count = sizeof(kFree) / sizeof(kFree[0]);
            return kFree;
    }
}

uint16_t TrackScreen::faceIndex(uint16_t id) const
{
    uint16_t count = 0;
    const uint16_t* list = faces(count);
    for (uint16_t i = 0; i < count; ++i) {
        if (list[i] == id) {
            return i;
        }
    }
    return count;
}

void TrackScreen::updateMode(const Track::Data& data)
{
    const Mode mode = data.workoutMode   ? Mode::Workout
                    : data.intervalsMode ? Mode::Intervals
                                         : Mode::Free;
    if (mModeSet && mode == mMode) {
        return;
    }
    mModeSet = true;
    mMode    = mode;
    uint16_t count = 0;
    faces(count);
    mIndicator->setCount(count);
    // A face the run no longer has (a workout completed or ended) falls back
    // to the first one it has.
    showFace(mFaceId);
}

void TrackScreen::onShow()
{
    mLeaving = false;
    mModel.menu().track.action.reset();

    // Set the mode before the face so that showFace() can fall back to the
    // first face the run has, and the scroll indicator count fits.
    // [BLAZE-RUN] showFace() configures the single shared CustomDataFace on demand.
    mActiveCustomIdx = -1;
    const Track::Data& data = mModel.getTrackData();
    mFaceId = mModel.menu().track.get();
    updateMode(data);

    // Coming back from a cool-down alert, show the intervals face regardless of
    // where the user had scrolled, so the cool-down phase is visible.
    const bool forceIntervals = mMode == Mode::Intervals &&
        mModel.getPendingAlertIntervals().phase == Track::IntervalsPhase::COOL_DOWN;
    showFace(forceIntervals ? static_cast<uint16_t>(FaceId::ID_INTERVALS) : mModel.menu().track.get());

    mIsImperial       = mModel.isUnitsImperial();
    mIs12Hour         = mModel.is12HourFormat();
    mHrThresholdCount = mModel.getHrThresholdsCount() < App::Config::kHrThresholdsCount
                            ? mModel.getHrThresholdsCount()
                            : static_cast<uint8_t>(App::Config::kHrThresholdsCount);
    memcpy(mHrThresholds, mModel.getHrThresholds(), mHrThresholdCount);

    onTrackData(data);
    updatePauseBanner();
    // [BLAZE-RUN] Bind active route & initial nav snapshot.
    if (mNavMapFace) {
        mNavMapFace->setRoute(mModel.getActiveRoute());
    }
    if (mNavClimbFace) {
        mNavClimbFace->setRoute(mModel.getActiveRoute());
    }
    if (mNavMapFace || mNavClimbFace) {
        onNavData();
    }
    if (mWorkoutStep) {
        setWorkoutStep(mModel.getWorkoutStep(false));
    }
    if (mWorkoutNext) {
        mWorkoutNext->showNext(mModel.getWorkoutStep(true));
    }
    if (mWorkoutGauge) {
        setWorkoutFace(mModel.getWorkoutFace());
    }
    uint8_t h = 0, m = 0, s = 0;
    mModel.getTime(h, m, s);
    setTime(h, m);
    onBatteryLevel(mModel.getBatteryLevel());
    onGpsFix(mModel.hasGpsFix());
    onAccessoryStatus(mModel.getAccessoryState(), "");

    // A step card or pop-up that came while another screen showed opens
    // before this screen (ScreenManager::goTo()). This catches one that came
    // after that choice was made.
    if (mModel.hasStepCard() || mModel.waitingPopup() != Model::Popup::None) {
        showPopup();
    }
}

void TrackScreen::onHide()
{
    mModel.menu().track.set(mFaceId);
}

void TrackScreen::showFace(uint16_t id)
{
    uint16_t count = 0;
    const uint16_t* list = faces(count);
    uint16_t index = faceIndex(id);
    if (index >= count) {
        index = 0;
    }
    id      = list[index];
    mFaceId = id;
    setHidden(mFaceIntervals,         id != FaceId::ID_INTERVALS);
    setHidden(mFaceTotal,             id != FaceId::ID_TRACK1);
    setHidden(mFaceLap,               id != FaceId::ID_TRACK2);
    setHidden(mFacePace,              id != FaceId::ID_TRACK_PACE);
    setHidden(mFaceStatus,            id != FaceId::ID_TRACK3);
    if (mWorkoutGauge) {
        setHidden(mWorkoutGauge->root(), id != FaceId::ID_WORKOUT_GAUGE);
    }
    if (mWorkoutStep) {
        setHidden(mWorkoutStep->root(),  id != FaceId::ID_WORKOUT_STEP);
    }
    if (mWorkoutNext) {
        setHidden(mWorkoutNext->root(),  id != FaceId::ID_WORKOUT_NEXT);
    }
    // [BLAZE-RUN]
    if (mNavMapFace) {
        setHidden(mNavMapFace->root(), id != FaceId::ID_MAP);
    }
    if (mNavClimbFace) {
        setHidden(mNavClimbFace->root(), id != FaceId::ID_CLIMB);
    }
    if (mCustomFace) {
        const bool isCustom = id >= FaceId::ID_CUSTOM_0 &&
                              id < static_cast<uint16_t>(FaceId::ID_CUSTOM_0 + RunProfile::kMaxScreens);
        if (isCustom) {
            const int8_t idx = static_cast<int8_t>(id - FaceId::ID_CUSTOM_0);
            const RunProfile::Profile* prof = mModel.getActiveProfile();
            if (prof && idx < static_cast<int8_t>(prof->screenCount)) {
                if (idx != mActiveCustomIdx) {
                    mActiveCustomIdx = idx;
                    mCustomFace->configure(prof->screens[idx]);
                }
                updateCustomFace(mModel.getTrackData());
            }
            setHidden(mCustomFace->root(), false);
        } else {
            setHidden(mCustomFace->root(), true);
        }
    }
    mIndicator->setActive(index);
}

void TrackScreen::showPopup()
{
    // The step card or pop-up replaces this screen on the next frame. Until
    // then the faces are left as they are, so a new step does not show on
    // them before its card. If the switch could not be scheduled they carry
    // on, and the pop-up still waits for the next try.
    mLeaving = ScreenManager::instance().goToWaitingPopup();
}

void TrackScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    uint16_t count = 0;
    const uint16_t* list = faces(count);
    const uint16_t index = faceIndex(mFaceId);
    switch (code) {
        case Btn::L1:
            showFace(list[index == 0 || index >= count ? count - 1 : index - 1]);
            break;
        case Btn::L2:
            showFace(list[index + 1 >= count ? 0 : index + 1]);
            break;
        case Btn::R1:
            ScreenManager::instance().goTo(ScreenId::TrackAction);
            break;
        case Btn::R2:
            // In Intervals or a structured workout the lap button moves to the
            // next phase or step, on any face; laps are step-driven. When the
            // workout completes the service drops the mode, so R2 then records
            // a manual lap. A free run always records a manual lap.
            // ScreenManager::popupKey() does the same from a pop-up.
            if (mMode != Mode::Free) {
                mModel.intervalsNextPhase();
            } else {
                mModel.saveLap();
                ScreenManager::instance().goTo(ScreenId::TrackLap);
            }
            break;
        default:
            break;
    }
}

void TrackScreen::onTrackState(const Track::State& /*state*/)
{
    updatePauseBanner();
}

void TrackScreen::updatePauseBanner()
{
    if (!mPauseBanner) {
        return;
    }
    const bool paused = mModel.isTrackPaused();
    setHidden(mPauseBanner, !paused);
    if (paused) {
        lv_obj_move_foreground(mPauseBanner);
    }
}

void TrackScreen::updateCustomFace(const Track::Data& data)
{
    if (!mCustomFace || mActiveCustomIdx < 0) {
        return;
    }
    const RunProfile::Profile* prof = mModel.getActiveProfile();
    if (!prof || mActiveCustomIdx >= static_cast<int8_t>(prof->screenCount)) {
        return;
    }
    uint8_t ch = 0, cm = 0, cs = 0;
    mModel.getTime(ch, cm, cs);
    const uint8_t bat = mModel.getBatteryLevel();
    mCustomFace->update(data, mIsImperial, mIs12Hour, ch, cm, bat,
                        mHrThresholds, mHrThresholdCount);
}

void TrackScreen::onTrackData(const Track::Data& data)
{
    if (mLeaving) {
        return;
    }
    // A step card or pop-up whose switch could not be scheduled is tried
    // again with each update, not left until the next event.
    if (mModel.hasStepCard() || mModel.waitingPopup() != Model::Popup::None) {
        showPopup();
        if (mLeaving) {
            return;
        }
    }
    // A workout that completes or is ended drops to a free run.
    updateMode(data);

    char buf[16];

    // Totals face
    if (mFaceTotal) {
        Fmt::pace(buf, sizeof(buf), Fmt::paceUnits(data.pace, mIsImperial));
        lv_label_set_text(mPaceValue, buf);
        Fmt::distanceTotal(buf, sizeof(buf), Fmt::distUnits(data.distance, mIsImperial));
        lv_label_set_text(mDistanceValue, buf);
        lv_label_set_text(mDistanceUnits, Fmt::units(mIsImperial));
        if (data.trackLapM > 0) {
            char lapBuf[24];
            if (data.manualLapMode) {
                snprintf(lapBuf, sizeof(lapBuf), "Laps: %u", static_cast<unsigned>(data.manualLapCount));
            } else {
                const float estLaps = data.distance / static_cast<float>(data.trackLapM);
                const unsigned whole = static_cast<unsigned>(estLaps);
                const unsigned tenths = static_cast<unsigned>((estLaps - static_cast<float>(whole)) * 10.0f + 0.5f);
                if (tenths >= 10u) {
                    snprintf(lapBuf, sizeof(lapBuf), "~%u.0 laps", whole + 1u);
                } else {
                    snprintf(lapBuf, sizeof(lapBuf), "~%u.%u laps", whole, tenths);
                }
            }
            lv_label_set_text(mTrackLapsLabel, lapBuf);
            setHidden(mTrackLapsLabel, false);
        } else {
            setHidden(mTrackLapsLabel, true);
        }
        Fmt::hms(buf, sizeof(buf), data.totalTime);
        lv_label_set_text(mTimerValue, buf);
    }

    // Lap face
    if (mFaceLap) {
        Fmt::pace(buf, sizeof(buf), Fmt::paceUnits(data.lapPace, mIsImperial));
        lv_label_set_text(mLapPaceValue, buf);
        Fmt::distanceLap(buf, sizeof(buf), Fmt::distUnits(data.lapDistance, mIsImperial));
        lv_label_set_text(mLapDistValue, buf);
        Fmt::hms(buf, sizeof(buf), data.lapTime);
        lv_label_set_text(mLapTimerValue, buf);
        Fmt::heartRate(buf, sizeof(buf), data.hr);
        lv_label_set_text(mHrValue, buf);
        mHrZone->setHR(data.hr < App::Display::kMinHR ? 0.0f : data.hr, mHrThresholds, mHrThresholdCount);
    }

    // Pace face: this lap's average pace beside the whole run's
    if (mFacePace) {
        Fmt::distanceTotal(buf, sizeof(buf), Fmt::distUnits(data.distance, mIsImperial));
        lv_label_set_text(mPfDistanceValue, buf);
        lv_label_set_text(mPfDistanceUnits, Fmt::units(mIsImperial));
        Fmt::pace(buf, sizeof(buf), Fmt::paceUnits(data.lapPace, mIsImperial));
        lv_label_set_text(mPfAvgLapValue, buf);
        Fmt::pace(buf, sizeof(buf), Fmt::paceUnits(data.avgPace, mIsImperial));
        lv_label_set_text(mPfAvgPaceValue, buf);
        Fmt::hms(buf, sizeof(buf), data.totalTime);
        lv_label_set_text(mPfTimerValue, buf);
    }

    // Workout faces: the live pace under a step with no target, the lap
    // averages on the step face.
    mLivePace = Fmt::paceUnits(data.pace, mIsImperial);
    mLapPace  = Fmt::paceUnits(data.lapPace, mIsImperial);
    mLapHr    = data.avgLapHR;
    if (mWorkoutStep) {
        mWorkoutStep->setAverages(mLapPace, mLapHr, mHeartRateStep);
    }

    // [BLAZE-RUN] Update shared custom profile face if active.
    updateCustomFace(data);

    // Intervals face
    if (mFaceIntervals && mMode == Mode::Intervals) {
        const Track::IntervalsData& iv = data.intervals;
        setIntervalsPhase(iv);
        if (iv.metric == Track::IntervalsMetric::DISTANCE) {
            mIntervalsTimer->setPhaseDistance(Fmt::distUnits(iv.distRemaining, mIsImperial), mIsImperial);
        } else {
            mIntervalsTimer->setPhaseTime(iv.phaseTimerSec, iv.metric);
        }
        Fmt::pace(buf, sizeof(buf), Fmt::paceUnits(data.pace, mIsImperial));
        lv_label_set_text(mIvPace, buf);
        Fmt::heartRate(buf, sizeof(buf), data.hr);
        lv_label_set_text(mIvHr, buf);
    }

    mHrSource = data.hrSource;
    updateHrIcon();
}

void TrackScreen::setIntervalsPhase(const Track::IntervalsData& iv)
{
    const bool run  = iv.phase == Track::IntervalsPhase::RUN;
    const bool rest = iv.phase == Track::IntervalsPhase::REST;

    mIntervalsTitle->setText(phaseTitle(iv.phase, iv.runWalk));
    mIntervalsTimer->setColor(run ? kIvRun : rest ? kIvRest : kIvNeutral);
    mIntervalsTimer->setLineVisible(run || rest);

    // Bottom row: pace while running, heart rate while resting, the runner otherwise.
    setHidden(mIvRunIcon,   run || rest);
    setHidden(mIvPaceIcon,  !run);
    setHidden(mIvPace,      !run);
    setHidden(mIvHeartIcon, !rest);
    setHidden(mIvHr,        !rest);

    // Repeat counter only during RUN / REST; "n" alone for open-ended repeats.
    setHidden(mIvRepeats, !(run || rest));
    if (iv.totalRepeats == 0) {
        lv_label_set_text_fmt(mIvRepeats, "%u", static_cast<unsigned>(iv.repeat));
    } else {
        lv_label_set_text_fmt(mIvRepeats, "%u/%u", static_cast<unsigned>(iv.repeat),
                              static_cast<unsigned>(iv.totalRepeats));
    }
}

void TrackScreen::onWorkoutData(const Model::WorkoutFace& face)
{
    if (mLeaving) {
        return;
    }
    setWorkoutFace(face);
}

void TrackScreen::onWorkoutStep(bool next)
{
    if (mLeaving) {
        return;
    }
    if (next) {
        if (mWorkoutNext) {
            mWorkoutNext->showNext(mModel.getWorkoutStep(true));
        }
        return;
    }
    // onShow() shows the new step when the card hands back.
    if (mModel.hasStepCard()) {
        showPopup();
        return;
    }
    setWorkoutStep(mModel.getWorkoutStep(false));
}

void TrackScreen::setWorkoutFace(const Model::WorkoutFace& face)
{
    mHeartRateStep = static_cast<SDK::Workout::Target>(face.target) == SDK::Workout::Target::HeartRate;
    if (mWorkoutGauge) {
        mWorkoutGauge->set(face, mIsImperial, mLivePace);
    }
    if (mWorkoutStep) {
        mWorkoutStep->setRepeat(face.rep, face.reps);
        mWorkoutStep->setAverages(mLapPace, mLapHr, mHeartRateStep);
    }
}

void TrackScreen::setWorkoutStep(const Model::WorkoutStepInfo& step)
{
    if (mWorkoutStep) {
        mWorkoutStep->setStep(step);
        mWorkoutStep->setRepeat(step.rep, step.reps);
    }
}

void TrackScreen::onBatteryLevel(uint8_t level)
{
    mBattery->setLevel(level);
    lv_label_set_text_fmt(mPercent, "%u%%", level);
}

void TrackScreen::onTime(uint8_t hour, uint8_t minute, uint8_t /*sec*/)
{
    setTime(hour, minute);
}

void TrackScreen::setTime(uint8_t h, uint8_t m)
{
    const SDK::Clock::Hour12 civil = SDK::Clock::to12Hour(h);
    lv_label_set_text_fmt(mDayTime, "%u:%02u", mIs12Hour ? civil.hour : h, m);

    // Centre digits (+ suffix) as one group on the 240 px face, as the Run app does.
    lv_obj_update_layout(mDayTime);
    const int32_t timeW = lv_obj_get_width(mDayTime);
    int32_t groupW = timeW;
    int32_t merW   = 0;
    if (mIs12Hour) {
        lv_label_set_text(mMeridiem, civil.pm ? "PM" : "AM");
        lv_obj_remove_flag(mMeridiem, LV_OBJ_FLAG_HIDDEN);
        lv_obj_update_layout(mMeridiem);
        merW   = lv_obj_get_width(mMeridiem);
        groupW = timeW + kMeridiemGap + merW;
    } else {
        lv_obj_add_flag(mMeridiem, LV_OBJ_FLAG_HIDDEN);
    }
    const int32_t left = (240 - groupW) / 2;
    lv_obj_set_pos(mDayTime, left, kTimeY);
    if (mIs12Hour) {
        lv_obj_set_pos(mMeridiem, left + timeW + kMeridiemGap, kMeridiemY);
    }
}

// The model has put each pop-up on its waiting list (Model::waitingPopup());
// one that comes while another pop-up shows opens when that one is done.

void TrackScreen::onLapChanged(uint8_t /*lapEnd*/)
{
    showPopup();
}

void TrackScreen::onIntervalsPhaseAlert()
{
    showPopup();
}

void TrackScreen::onRunAlert()
{
    showPopup();
}

void TrackScreen::onIntervalsWorkoutCompleted()
{
    showPopup();
}

void TrackScreen::onGpsFix(bool acquired)
{
    mSensorRow->setGps(Widgets::SensorStatusRow::gpsState(acquired));
}

void TrackScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mAccessoryState = state;
    updateHrIcon();
}

void TrackScreen::updateHrIcon()
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrStateFromSource(mAccessoryState, mHrSource));
}

// [BLAZE-RUN] Navigation updates & auto-popup turn/off-course alerts.
void TrackScreen::onNavData()
{
    if (mNavMapFace) {
        mNavMapFace->setNavData(
            mModel.getNavSnapshot(),
            mModel.getNavBreadcrumbs(),
            mModel.getNavBreadcrumbCount(),
            mIsImperial);
    }
    if (mNavClimbFace) {
        mNavClimbFace->setNavData(mModel.getNavSnapshot(), mIsImperial);
    }
}

void TrackScreen::onNavAlert()
{
    if (!mLeaving) {
        mLeaving = true;
        ScreenManager::instance().goTo(ScreenId::TrackNavAlert);
    }
}
