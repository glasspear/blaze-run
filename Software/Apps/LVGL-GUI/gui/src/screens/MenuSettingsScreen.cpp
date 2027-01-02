/**
 ******************************************************************************
 * @file    MenuSettingsScreen.cpp
 * @brief   Settings menu (see MenuSettingsScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/MenuSettingsScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/Assets.hpp"

using Style = WheelMenu::Item::Style;

MenuSettingsScreen::MenuSettingsScreen(Model& model)
    : Screen(model)
{
}

namespace {
const char* zoomTip(uint8_t mode)
{
    switch (mode) {
        case 1:  return "100m";
        case 2:  return "250m";
        case 3:  return "500m";
        default: return "Auto";
    }
}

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

void MenuSettingsScreen::build()
{
    mItems[Menu::ID_ALERTS]      = { Style::Simple, "Lap Alerts" };
    mItems[Menu::ID_RUN_ALERTS]  = { Style::Simple, "Run Alerts" };
    mItems[Menu::ID_AUTO_PAUSE]  = { Style::Toggle, "Auto-Pause", "Auto-Pause", &poppins_semibold_25 };
    mItems[Menu::ID_PHONE_NOTIF] = { Style::Toggle, "Phone\nNotif.", "Phone Notif.", &poppins_semibold_25 };
    // [BLAZE-RUN] Sound, Vibration, and Map Zoom settings
    mItems[Menu::ID_SOUNDS]      = { Style::Toggle, "Sounds", "Sounds", &poppins_semibold_25 };
    mItems[Menu::ID_VIBRO]       = { Style::Toggle, "Vibration", "Vibration", &poppins_semibold_25 };
    mItems[Menu::ID_MAP_ZOOM]    = { Style::Tip, "Map Zoom", nullptr, &poppins_semibold_25, "Auto", SDK::GUI::Color::WHITE, false, nullptr, {}, nullptr, {}, "Auto" };
    mItems[Menu::ID_RUN_TYPE]    = { Style::Tip, "Run Type", nullptr, &poppins_semibold_25, "Road", SDK::GUI::Color::WHITE, false, nullptr, {}, nullptr, {}, "Road" };

    mMenu      = std::make_unique<WheelMenu>(mRoot, mItems, Menu::ID_COUNT);
    mButtons   = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    mTitle     = std::make_unique<Widgets::Title>(mRoot, "SETTINGS");
    mSensorRow = std::make_unique<Widgets::SensorStatusRow>(mRoot, 0, 52, 240, 24);
}

void MenuSettingsScreen::onShow()
{
    mMenu->select(mModel.menu().settings.get());
    mModel.menu().settings.resetChildren();
    mModel.resetIdleTimer();
    onSettings(mModel.getSettings());
    onGpsFix(mModel.hasGpsFix());
    onAccessoryStatus(mModel.getAccessoryState(), "");
}

void MenuSettingsScreen::onHide()
{
    mModel.menu().settings.set(mMenu->selected());
}

void MenuSettingsScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;
        case Btn::R1:
            if (mMenu->selected() == Menu::ID_ALERTS) {
                ScreenManager::instance().goTo(ScreenId::MenuAlerts);
            } else if (mMenu->selected() == Menu::ID_RUN_ALERTS) {
                ScreenManager::instance().goTo(ScreenId::MenuRunAlerts);
            } else if (mMenu->selected() == Menu::ID_AUTO_PAUSE) {
                Settings sett = mModel.getSettings();
                sett.autoPauseEn = !sett.autoPauseEn;
                mModel.saveSettings(sett);
                onSettings(sett);
            } else if (mMenu->selected() == Menu::ID_SOUNDS) {
                Settings sett = mModel.getSettings();
                sett.soundsEn = !sett.soundsEn;
                mModel.saveSettings(sett);
                onSettings(sett);
            } else if (mMenu->selected() == Menu::ID_VIBRO) {
                Settings sett = mModel.getSettings();
                sett.vibroEn = !sett.vibroEn;
                mModel.saveSettings(sett);
                onSettings(sett);
            } else if (mMenu->selected() == Menu::ID_MAP_ZOOM) {
                Settings sett = mModel.getSettings();
                sett.mapZoomMode = static_cast<uint8_t>((sett.mapZoomMode + 1) % 4);
                mModel.saveSettings(sett);
                onSettings(sett);
            } else if (mMenu->selected() == Menu::ID_RUN_TYPE) {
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
                onSettings(sett);
            } else {
                Settings sett = mModel.getSettings();
                sett.phoneNotifEn = !sett.phoneNotifEn;
                mModel.saveSettings(sett);
                onSettings(sett);
            }
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Main);
            break;
        default:
            break;
    }
}

void MenuSettingsScreen::onSettings(const Settings& settings)
{
    mItems[Menu::ID_AUTO_PAUSE].toggleState  = settings.autoPauseEn;
    mItems[Menu::ID_PHONE_NOTIF].toggleState = settings.phoneNotifEn;
    // [BLAZE-RUN]
    mItems[Menu::ID_SOUNDS].toggleState      = settings.soundsEn;
    mItems[Menu::ID_VIBRO].toggleState       = settings.vibroEn;
    mItems[Menu::ID_MAP_ZOOM].tip            = zoomTip(settings.mapZoomMode);
    mItems[Menu::ID_MAP_ZOOM].itemTip        = zoomTip(settings.mapZoomMode);
    const char* rtLabel                      = RunProfile::runTypeLabel(static_cast<RunProfile::RunType>(settings.runType));
    mItems[Menu::ID_RUN_TYPE].tip            = rtLabel;
    mItems[Menu::ID_RUN_TYPE].itemTip        = rtLabel;
    if (mSensorRow) {
        const bool gpsOn = RunProfile::runTypeUsesGps(static_cast<RunProfile::RunType>(settings.runType));
        mSensorRow->setGps(gpsOn
            ? Widgets::SensorStatusRow::gpsState(mModel.hasGpsFix())
            : Widgets::SensorStatusRow::State::Absent);
    }
    mMenu->refresh();
}

void MenuSettingsScreen::onProfilesUpdate()
{
    onSettings(mModel.getSettings());
}

void MenuSettingsScreen::onGpsFix(bool acquired)
{
    const bool gpsOn = RunProfile::runTypeUsesGps(
        static_cast<RunProfile::RunType>(mModel.getSettings().runType));
    mSensorRow->setGps(gpsOn
        ? Widgets::SensorStatusRow::gpsState(acquired)
        : Widgets::SensorStatusRow::State::Absent);
}

void MenuSettingsScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrState(state));
}
