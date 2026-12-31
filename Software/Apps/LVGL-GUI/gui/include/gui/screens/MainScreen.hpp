/**
 ******************************************************************************
 * @file    MainScreen.hpp
 * @brief   Pre-activity menu: Start / Workouts / Intervals / Settings on the
 *          wheel, with the sensor-status row and the app title.
 *
 * Port of the Run app's MainView + MainPresenter. Start needs a GPS fix; without
 * one it asks for confirmation first. With a workout armed, Start names it
 * and runs it after the countdown. When the workout list arrives with one
 * scheduled for today, the today prompt is offered once.
 ******************************************************************************
 */

#ifndef MAIN_SCREEN_HPP
#define MAIN_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "gui/widgets/WheelMenu.hpp"

class MainScreen : public Screen
{
public:
    explicit MainScreen(Model& model);

    // Screen
    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;

    // ModelListener
    void onIdleTimeout() override;
    void onGpsFix(bool acquired) override;
    void onAccessoryStatus(uint8_t state, const char* name) override;
    void onWorkoutList() override;
    void onSettings(const Settings& settings) override;
    void onProfilesUpdate() override;

protected:
    void build() override;

private:
    using Menu = App::MenuNav::Root;

    void confirm();
    void updateBackground();
    void updateProfileItem();
    void updateRunTypeItem();
    void updateIndoorItems();
    uint16_t itemAt(uint16_t row) const;
    uint16_t rowForItem(uint16_t id) const;
    bool hasProfiles() const;
    bool isIndoorTrack() const;
    /// Offer today's scheduled workout, once, when the list arrives.
    void checkTodayPrompt();

    bool mGpsFix = false;
    bool mArmed  = false;
    bool mRunWalk = false;  ///< Start runs Run/Walk (on, and no workout armed)
    bool mShowProfile = false;
    bool mShowIndoor = false;
    char mArmedName[64] = "";
    char mTrackSizeTip[12] = "200m";
    uint16_t mMenuCount = 0;
    uint16_t mRowIds[Menu::ID_COUNT] {};
    WheelMenu::Item mItems[Menu::ID_COUNT] {};

    std::unique_ptr<Widgets::Title>           mTitle;
    std::unique_ptr<Widgets::SensorStatusRow> mSensorRow;
    std::unique_ptr<Widgets::Buttons>         mButtons;
    std::unique_ptr<WheelMenu>                mMenu;
};

#endif // MAIN_SCREEN_HPP
