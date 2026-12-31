/**
 ******************************************************************************
 * @file    TrackDistanceCalibScreen.hpp
 * @brief   [BLAZE-RUN] Post-run distance calibration / override picker.
 ******************************************************************************
 */

#ifndef TRACK_DISTANCE_CALIB_SCREEN_HPP
#define TRACK_DISTANCE_CALIB_SCREEN_HPP

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/PickerLogic.hpp"
#include "gui/widgets/Widgets.hpp"

class TrackDistanceCalibScreen : public Screen
{
public:
    explicit TrackDistanceCalibScreen(Model& model);

    void onShow() override;
    void onKey(uint8_t code) override;
    void onIdleTimeout() override;

protected:
    void build() override;

private:
    void render();

    PickerLogic::Distance<App::MenuNav::TrackView::DistanceCalibPicker> mDistance;
    std::unique_ptr<Widgets::TwoTonePicker> mPicker;
};

#endif // TRACK_DISTANCE_CALIB_SCREEN_HPP
