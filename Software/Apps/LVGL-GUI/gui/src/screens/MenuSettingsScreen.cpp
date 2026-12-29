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
    mItems[Menu::ID_PROFILE]     = { Style::Tip, "Profile", nullptr, &poppins_semibold_25, "Default", SDK::GUI::Color::WHITE, false, nullptr, {}, nullptr, {}, "Default" };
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
            } else if (mMenu->selected() == Menu::ID_PROFILE) {
                const RunProfile::ProfileSet& ps = mModel.getProfiles();
                if (ps.loaded && ps.profileCount > 0) {
                    mModel.selectProfile(static_cast<uint8_t>((ps.activeIndex + 1) % ps.profileCount));
                    onSettings(mModel.getSettings());
                }
            } else if (mMenu->selected() == Menu::ID_RUN_TYPE) {
                Settings sett = mModel.getSettings();
                sett.runType = static_cast<uint8_t>((sett.runType + 1) % static_cast<uint8_t>(RunProfile::RunType::Count));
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
    const RunProfile::Profile* prof          = mModel.getActiveProfile();
    const char* profName                     = prof ? prof->name : "Built-in";
    mItems[Menu::ID_PROFILE].tip             = profName;
    mItems[Menu::ID_PROFILE].itemTip         = profName;
    const char* rtLabel                      = RunProfile::runTypeLabel(static_cast<RunProfile::RunType>(settings.runType));
    mItems[Menu::ID_RUN_TYPE].tip            = rtLabel;
    mItems[Menu::ID_RUN_TYPE].itemTip        = rtLabel;
    mMenu->refresh();
}

void MenuSettingsScreen::onProfilesUpdate()
{
    onSettings(mModel.getSettings());
}

void MenuSettingsScreen::onGpsFix(bool acquired)
{
    mSensorRow->setGps(Widgets::SensorStatusRow::gpsState(acquired));
}

void MenuSettingsScreen::onAccessoryStatus(uint8_t state, const char* /*name*/)
{
    mSensorRow->setHr(Widgets::SensorStatusRow::hrState(state));
}
