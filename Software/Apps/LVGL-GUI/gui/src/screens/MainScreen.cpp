/**
 ******************************************************************************
 * @file    MainScreen.cpp
 * @brief   Pre-activity menu (see MainScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/MainScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Assets.hpp"
#include "gui/Strings.hpp"
#include "gui/WorkoutUi.hpp"

#define LOG_MODULE_PRX      "MainScreen"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

using namespace SDK::GUI;

namespace
{
// Same items and geometry as MainView::setupItems() in the TouchGFX app.
using Style = WheelMenu::Item::Style;
const WheelMenu::Item kItems[App::MenuNav::Root::ID_COUNT] = {
    // ID_START: a Tip naming the workout, route, or active run type when armed
    { Style::Simple, "Start", nullptr, &poppins_semibold_35 },
    // [BLAZE-RUN] ID_RUN_TYPE: 1:1 selector for Road / Trail / Track / Indoor Track / Treadmill / Race
    { Style::Tip, "Run Type", nullptr, &poppins_semibold_25, "Road", Color::WHITE, false, nullptr, {}, nullptr, {}, "Road" },
    // [BLAZE-RUN] ID_LAP_MODE (Indoor Track only)
    { Style::Tip, "Lap Count", nullptr, &poppins_semibold_25, "Manual", Color::WHITE, false, nullptr, {}, nullptr, {}, "Manual" },
    // [BLAZE-RUN] ID_TRACK_SIZE (Indoor Track only)
    { Style::Tip, "Track Size", nullptr, &poppins_semibold_25, "200m", Color::WHITE, false, nullptr, {}, nullptr, {}, "200m" },
    // [BLAZE-RUN] ID_ROUTES
    { Style::Simple, "Routes" },
    // ID_WORKOUTS
    { Style::Simple, "Workouts" },
    // ID_INTERVALS: icon beside left-aligned text, in both slots
    { Style::Icon, "Intervals", nullptr, &poppins_semibold_30, nullptr, Color::WHITE, false,
      &img_intervals_40x43, { 30, 10, 87, 140 },
      &img_intervals_24x26, { 62, 17, 97, 130 } },
    // ID_SETTINGS
    { Style::Simple, "Settings" },
};

constexpr uint16_t kTrackSizes[] = { 160, 200, 250, 300, 400 };
constexpr size_t kTrackSizeCount = sizeof(kTrackSizes) / sizeof(kTrackSizes[0]);

constexpr RunProfile::RunType kRunTypeOrder[] = {
    RunProfile::RunType::Road,
    RunProfile::RunType::Trail,
    RunProfile::RunType::Track,
    RunProfile::RunType::IndoorTrack,
    RunProfile::RunType::Treadmill,
    RunProfile::RunType::Race,
};
constexpr size_t kRunTypeOrderCount = sizeof(kRunTypeOrder) / sizeof(kRunTypeOrder[0]);
} // namespace

MainScreen::MainScreen(Model& model)
    : Screen(model)
{
}

bool MainScreen::isIndoorTrack() const
{
    return static_cast<RunProfile::RunType>(mModel.getSettings().runType) == RunProfile::RunType::IndoorTrack;
}

uint16_t MainScreen::itemAt(uint16_t row) const
{
    return (row < mMenuCount) ? mRowIds[row] : Menu::ID_START;
}

uint16_t MainScreen::rowForItem(uint16_t id) const
{
    for (uint16_t r = 0; r < mMenuCount; ++r) {
        if (mRowIds[r] == id) {
            return r;
        }
    }
    return 0;
}

void MainScreen::build()
{
    mShowIndoor  = isIndoorTrack();
    mMenuCount = 0;
    for (uint16_t id = 0; id < Menu::ID_COUNT; ++id) {
        if (!mShowIndoor && (id == Menu::ID_LAP_MODE || id == Menu::ID_TRACK_SIZE)) {
            continue;
        }
        mRowIds[mMenuCount] = id;
        mItems[mMenuCount]  = kItems[id];
        ++mMenuCount;
    }

    mMenu      = std::make_unique<WheelMenu>(mRoot, mItems, mMenuCount);
    // As in MainView::onAnimationMiddle: the lens and R1 hint change half way
    // through the slide, when the incoming item is about to take the centre.
    mMenu->setSlideMidCallback(
        [](void* ctx, uint16_t) { static_cast<MainScreen*>(ctx)->updateBackground(); }, this);
    mButtons   = std::make_unique<Widgets::Buttons>(mRoot);
    mTitle     = std::make_unique<Widgets::Title>(mRoot, Strings::kAppNameUc);
    mSensorRow = std::make_unique<Widgets::SensorStatusRow>(mRoot, 0, 52, 240, 24);

    // [BLAZE-RUN] Clear banner whenever Treadmill or Indoor Track turns GPS off.
    mIndoorBadge = lv_obj_create(mRoot);
    lv_obj_set_size(mIndoorBadge, 126, 20);
    lv_obj_align(mIndoorBadge, LV_ALIGN_TOP_MID, 0, 54);
    lv_obj_set_style_bg_color(mIndoorBadge, lv_color_hex(Color::YELLOW_DARK), 0);
    lv_obj_set_style_bg_opa(mIndoorBadge, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(mIndoorBadge, 0, 0);
    lv_obj_set_style_radius(mIndoorBadge, 10, 0);
    lv_obj_set_style_pad_all(mIndoorBadge, 0, 0);
    lv_obj_remove_flag(mIndoorBadge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* indoorLbl = lv_label_create(mIndoorBadge);
    lv_label_set_text(indoorLbl, "INDOOR / NO GPS");
    lv_obj_set_style_text_font(indoorLbl, Theme::font(Theme::Font::Regular14), 0);
    lv_obj_set_style_text_color(indoorLbl, lv_color_hex(Color::BLACK), 0);
    lv_obj_center(indoorLbl);
    lv_obj_add_flag(mIndoorBadge, LV_OBJ_FLAG_HIDDEN);

    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
}

void MainScreen::onShow()
{
    mMenu->select(rowForItem(mModel.menu().get()));
    mModel.menu().resetChildren();
    mModel.resetIdleTimer();
    onGpsFix(mModel.hasGpsFix());
    onAccessoryStatus(mModel.getAccessoryState(), "");
    updateRunTypeItem();
    updateIndoorItems();
    onWorkoutList();
    updateBackground();
}

void MainScreen::onWorkoutList()
{
    // The armed workout's name under Start, shown when Start is selected;
    // else "Run/Walk" when a plain Start runs it.
    const SDK::Workout::Library* lib = mModel.getWorkoutLibrary();
    const int16_t armed = mModel.getArmedWorkout();
    mArmed = lib != nullptr && armed >= 0 && static_cast<size_t>(armed) < lib->size();
    mRunWalk = !mArmed && mModel.startMode(false) == RunAlerts::StartMode::RunWalk;
    WheelMenu::Item& start = mItems[Menu::ID_START];
    const auto rt = static_cast<RunProfile::RunType>(mModel.getSettings().runType);
    const bool gpsOn = RunProfile::runTypeUsesGps(rt);
    const char* activeLabel = RunProfile::runTypeLabel(rt);
    if (mArmed) {
        char wktName[48];
        WorkoutUi::toText(lib->entry(static_cast<size_t>(armed)).name, wktName, sizeof(wktName));
        if (!gpsOn) {
            snprintf(mArmedName, sizeof(mArmedName), "%s: %s", activeLabel, wktName);
        } else {
            strncpy(mArmedName, wktName, sizeof(mArmedName) - 1);
            mArmedName[sizeof(mArmedName) - 1] = '\0';
        }
        WorkoutUi::fitWidth(mArmedName, sizeof(mArmedName), Theme::font(Theme::Font::Italic18), 180);
        start.style   = Style::Tip;
        start.tip     = mArmedName;
        start.itemTip = "";
    } else if (mModel.getActiveRoute() && mModel.getActiveRoute()->valid()) {
        // [BLAZE-RUN] Show armed route name under Start.
        strncpy(mArmedName, mModel.getActiveRoute()->header.name, sizeof(mArmedName) - 1);
        mArmedName[sizeof(mArmedName) - 1] = '\0';
        WorkoutUi::fitWidth(mArmedName, sizeof(mArmedName), Theme::font(Theme::Font::Italic18), 180);
        start.style   = Style::Tip;
        start.tip     = mArmedName;
        start.itemTip = "";
    } else if (mRunWalk) {
        if (!gpsOn) {
            snprintf(mArmedName, sizeof(mArmedName), "%s: %s", activeLabel, RunAlerts::kRunWalkName);
            WorkoutUi::fitWidth(mArmedName, sizeof(mArmedName), Theme::font(Theme::Font::Italic18), 180);
            start.tip = mArmedName;
        } else {
            start.tip = RunAlerts::kRunWalkName;
        }
        start.style   = Style::Tip;
        start.itemTip = "";
    } else {
        start.style   = Style::Tip;
        start.tip     = activeLabel;
        start.itemTip = "";
    }
    mMenu->refresh();
    checkTodayPrompt();
}

void MainScreen::updateRunTypeItem()
{
    const char* label = RunProfile::runTypeLabel(
        static_cast<RunProfile::RunType>(mModel.getSettings().runType));
    const uint16_t r = rowForItem(Menu::ID_RUN_TYPE);
    mItems[r].tip     = label;
    mItems[r].itemTip = label;
}

void MainScreen::updateIndoorItems()
{
    if (!mShowIndoor) {
        return;
    }
    const Settings& sett = mModel.getSettings();
    const char* lapMode = sett.indoorManualLaps ? "Manual" : "Auto";
    const uint16_t rLap = rowForItem(Menu::ID_LAP_MODE);
    mItems[rLap].tip     = lapMode;
    mItems[rLap].itemTip = lapMode;

    snprintf(mTrackSizeTip, sizeof(mTrackSizeTip), "%um", static_cast<unsigned>(sett.indoorTrackLapM));
    const uint16_t rSize = rowForItem(Menu::ID_TRACK_SIZE);
    mItems[rSize].tip     = mTrackSizeTip;
    mItems[rSize].itemTip = mTrackSizeTip;
}

void MainScreen::onSettings(const Settings& /*settings*/)
{
    if (isIndoorTrack() != mShowIndoor) {
        ScreenManager::instance().goTo(ScreenId::Main);
        return;
    }
    updateRunTypeItem();
    updateIndoorItems();
    onWorkoutList();
    updateBackground();
}

void MainScreen::onProfilesUpdate()
{
    if (isIndoorTrack() != mShowIndoor) {
        ScreenManager::instance().goTo(ScreenId::Main);
        return;
    }
    updateRunTypeItem();
    updateIndoorItems();
    onWorkoutList();
    updateBackground();
}

void MainScreen::checkTodayPrompt()
{
    if (mModel.getArmedWorkout() == Model::kNoWorkout && mModel.takeTodayPrompt()) {
        mModel.setChosenWorkout(mModel.getTodayWorkout());
        ScreenManager::instance().goTo(ScreenId::WorkoutToday);
    }
}

void MainScreen::onHide()
{
    mModel.menu().set(itemAt(mMenu->selected()));
}

void MainScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;   // lens follows at the slide midpoint
        case Btn::L2: mMenu->next(); break;
        case Btn::R1: confirm(); break;
        case Btn::R2: mModel.exitApp(); break;
        default: break;
    }
}

void MainScreen::confirm()
{
    switch (itemAt(mMenu->selected())) {
        case Menu::ID_START: {
            const bool gpsOptional = !RunProfile::runTypeUsesGps(
                static_cast<RunProfile::RunType>(mModel.getSettings().runType));
            const bool canStart = mGpsFix || gpsOptional;
            if (canStart && (mArmed || mRunWalk)) {
                // A workout or Run/Walk starts with the countdown, as Intervals do.
                mModel.setPendingIntervalsMode(false);
                ScreenManager::instance().goTo(ScreenId::TrackIntervalsCountdown);
            } else if (canStart) {
                // If the start can't be sent, stay: Start can be chosen again.
                if (mModel.trackStart(false)) {
                    ScreenManager::instance().goTo(ScreenId::Track);
                }
            } else {
                mModel.setPendingIntervalsMode(false);
                ScreenManager::instance().goTo(ScreenId::TrackStartConfirm);
            }
            break;
        }
        case Menu::ID_RUN_TYPE: {
            const bool wasIndoor = mShowIndoor;
            Settings sett = mModel.getSettings();
            const auto current = static_cast<RunProfile::RunType>(sett.runType);
            size_t idx = 0;
            for (size_t i = 0; i < kRunTypeOrderCount; ++i) {
                if (kRunTypeOrder[i] == current) {
                    idx = i;
                    break;
                }
            }
            sett.runType = static_cast<uint8_t>(kRunTypeOrder[(idx + 1) % kRunTypeOrderCount]);
            mModel.saveSettings(sett);
            if (isIndoorTrack() != wasIndoor) {
                ScreenManager::instance().goTo(ScreenId::Main);
                return;
            }
            updateRunTypeItem();
            updateIndoorItems();
            onWorkoutList();
            updateBackground();
            break;
        }
        case Menu::ID_LAP_MODE: {
            Settings sett = mModel.getSettings();
            sett.indoorManualLaps = !sett.indoorManualLaps;
            mModel.saveSettings(sett);
            updateIndoorItems();
            mMenu->refresh();
            break;
        }
        case Menu::ID_TRACK_SIZE: {
            Settings sett = mModel.getSettings();
            size_t idx = 0;
            for (size_t i = 0; i < kTrackSizeCount; ++i) {
                if (kTrackSizes[i] == sett.indoorTrackLapM) {
                    idx = i;
                    break;
                }
            }
            sett.indoorTrackLapM = kTrackSizes[(idx + 1) % kTrackSizeCount];
            mModel.saveSettings(sett);
            updateIndoorItems();
            mMenu->refresh();
            break;
        }
        case Menu::ID_ROUTES:
            // [BLAZE-RUN] Route picker (reachable indoors without GPS fix).
            ScreenManager::instance().goTo(ScreenId::RouteList);
            break;
        case Menu::ID_WORKOUTS:
            ScreenManager::instance().goTo(ScreenId::WorkoutList);
            break;
        case Menu::ID_INTERVALS:
            // No GPS-fix check here: the intervals menu is always reachable so
            // the workout can be configured indoors. The check happens on Start.
            ScreenManager::instance().goTo(ScreenId::MenuIntervals);
            break;
        case Menu::ID_SETTINGS:
            ScreenManager::instance().goTo(ScreenId::MenuSettings);
            break;
        default:
            break;
    }
}

void MainScreen::updateBackground()
{
    // Start without a fix is greyed out and R1 hidden (unless Treadmill / Indoor Track turns GPS off).
    const bool gpsOn = RunProfile::runTypeUsesGps(
        static_cast<RunProfile::RunType>(mModel.getSettings().runType));
    const bool startBlocked = itemAt(mMenu->selected()) == Menu::ID_START && !mGpsFix && gpsOn;
    mMenu->setBackground(startBlocked ? Color::GRAY_DARK : Color::TEAL_DARK);
    mButtons->setR1(startBlocked ? Widgets::Buttons::NONE : Widgets::Buttons::AMBER);
    if (mSensorRow) {
        mSensorRow->setGps(gpsOn
            ? Widgets::SensorStatusRow::gpsState(mGpsFix)
            : Widgets::SensorStatusRow::State::Absent);
    }
    if (mIndoorBadge) {
        if (gpsOn) {
            lv_obj_add_flag(mIndoorBadge, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(mIndoorBadge, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void MainScreen::onIdleTimeout()
{
    if (itemAt(mMenu->selected()) != Menu::ID_START) {
        mModel.exitApp();
    }
}

void MainScreen::onGpsFix(bool acquired)
{
    mGpsFix = acquired;
    updateBackground();
}

void MainScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrState(state));
}
