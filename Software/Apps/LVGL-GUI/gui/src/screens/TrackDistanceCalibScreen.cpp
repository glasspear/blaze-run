/**
 ******************************************************************************
 * @file    TrackDistanceCalibScreen.cpp
 * @brief   [BLAZE-RUN] Post-run distance calibration / override picker.
 ******************************************************************************
 */

#include "gui/screens/TrackDistanceCalibScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "RunProfile.hpp"

TrackDistanceCalibScreen::TrackDistanceCalibScreen(Model& model)
    : Screen(model)
{
}

void TrackDistanceCalibScreen::build()
{
    mPicker = std::make_unique<Widgets::TwoTonePicker>(mRoot);
    const auto rt = static_cast<RunProfile::RunType>(mModel.getSettings().runType);
    mPicker->setTitle(rt == RunProfile::RunType::Treadmill ? "CALIBRATE" : "DISTANCE");
}

void TrackDistanceCalibScreen::onShow()
{
    const float currentM = mModel.getTrackData().distance;
    mDistance.seed(currentM > 0.0f ? currentM : 0.0f, mModel.isUnitsImperial());
    render();
    mModel.resetIdleTimer();
}

void TrackDistanceCalibScreen::render()
{
    mDistance.render(*mPicker);
}

void TrackDistanceCalibScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1:
            mDistance.dec();
            render();
            break;
        case Btn::L2:
            mDistance.inc();
            render();
            break;
        case Btn::R1:
            if (!mDistance.atFrac()) {
                mDistance.toFrac();
                render();
            } else {
                const float meters = mDistance.meters();
                mModel.setPendingOverrideDistanceM(meters > 0.0f ? meters : 0.0f);
                ScreenManager::instance().goTo(ScreenId::TrackSaved);
            }
            break;
        case Btn::R2:
            if (mDistance.atFrac()) {
                mDistance.toWhole();
                render();
            } else {
                mModel.setPendingOverrideDistanceM(0.0f);
                ScreenManager::instance().goTo(ScreenId::TrackAction);
            }
            break;
        default:
            break;
    }
}

void TrackDistanceCalibScreen::onIdleTimeout()
{
    mModel.setPendingOverrideDistanceM(0.0f);
    ScreenManager::instance().goTo(ScreenId::TrackAction);
}
