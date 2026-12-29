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
    // [BLAZE-RUN] ID_RUN_TYPE: cycle profile (when synced from Blaze) or run type (standalone)
    { Style::Tip, "Run Type", nullptr, &poppins_semibold_25, "Road", Color::WHITE, false, nullptr, {}, nullptr, {}, "Road" },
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
} // namespace

MainScreen::MainScreen(Model& model)
    : Screen(model)
{
    for (uint16_t i = 0; i < Menu::ID_COUNT; ++i) {
        mItems[i] = kItems[i];
    }
}

void MainScreen::build()
{
    mMenu      = std::make_unique<WheelMenu>(mRoot, mItems, Menu::ID_COUNT);
    // As in MainView::onAnimationMiddle: the lens and R1 hint change half way
    // through the slide, when the incoming item is about to take the centre.
    mMenu->setSlideMidCallback(
        [](void* ctx, uint16_t) { static_cast<MainScreen*>(ctx)->updateBackground(); }, this);
    mButtons   = std::make_unique<Widgets::Buttons>(mRoot);
    mTitle     = std::make_unique<Widgets::Title>(mRoot, Strings::kAppNameUc);
    mSensorRow = std::make_unique<Widgets::SensorStatusRow>(mRoot, 0, 52, 240, 24);

    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
}

void MainScreen::onShow()
{
    mMenu->select(mModel.menu().get());
    mModel.menu().resetChildren();
    mModel.resetIdleTimer();
    onGpsFix(mModel.hasGpsFix());
    onAccessoryStatus(mModel.getAccessoryState(), "");
    updateRunTypeItem();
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
    if (mArmed) {
        WorkoutUi::toText(lib->entry(static_cast<size_t>(armed)).name, mArmedName, sizeof(mArmedName));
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
        start.style   = Style::Tip;
        start.tip     = RunAlerts::kRunWalkName;
        start.itemTip = "";
    } else {
        const RunProfile::ProfileSet& ps = mModel.getProfiles();
        const char* activeLabel = (ps.loaded && ps.profileCount > 1 && mModel.getActiveProfile())
            ? mModel.getActiveProfile()->name
            : RunProfile::runTypeLabel(static_cast<RunProfile::RunType>(mModel.getSettings().runType));
        start.style   = Style::Tip;
        start.tip     = activeLabel;
        start.itemTip = "";
    }
    mMenu->refresh();
    checkTodayPrompt();
}

void MainScreen::updateRunTypeItem()
{
    const RunProfile::ProfileSet& ps = mModel.getProfiles();
    const char* label = (ps.loaded && ps.profileCount > 1 && mModel.getActiveProfile())
        ? mModel.getActiveProfile()->name
        : RunProfile::runTypeLabel(static_cast<RunProfile::RunType>(mModel.getSettings().runType));
    mItems[Menu::ID_RUN_TYPE].tip     = label;
    mItems[Menu::ID_RUN_TYPE].itemTip = label;
}

void MainScreen::onSettings(const Settings& /*settings*/)
{
    updateRunTypeItem();
    onWorkoutList();
    updateBackground();
}

void MainScreen::onProfilesUpdate()
{
    updateRunTypeItem();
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
    mModel.menu().set(mMenu->selected());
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
    switch (mMenu->selected()) {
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
            const RunProfile::ProfileSet& ps = mModel.getProfiles();
            if (ps.loaded && ps.profileCount > 1) {
                mModel.selectProfile(static_cast<uint8_t>((ps.activeIndex + 1) % ps.profileCount));
            } else {
                Settings sett = mModel.getSettings();
                sett.runType = static_cast<uint8_t>(
                    (sett.runType + 1) % static_cast<uint8_t>(RunProfile::RunType::Count));
                mModel.saveSettings(sett);
            }
            updateRunTypeItem();
            onWorkoutList();
            updateBackground();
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
    // Start without a fix is greyed out and R1 hidden (unless Treadmill mode turns GPS off).
    const bool gpsOptional = !RunProfile::runTypeUsesGps(
        static_cast<RunProfile::RunType>(mModel.getSettings().runType));
    const bool startBlocked = mMenu->selected() == Menu::ID_START && !mGpsFix && !gpsOptional;
    mMenu->setBackground(startBlocked ? Color::GRAY_DARK : Color::TEAL_DARK);
    mButtons->setR1(startBlocked ? Widgets::Buttons::NONE : Widgets::Buttons::AMBER);
}

void MainScreen::onIdleTimeout()
{
    if (mMenu->selected() != Menu::ID_START) {
        mModel.exitApp();
    }
}

void MainScreen::onGpsFix(bool acquired)
{
    mGpsFix = acquired;
    mSensorRow->setGps(Widgets::SensorStatusRow::gpsState(acquired));
    updateBackground();
}

void MainScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrState(state));
}
