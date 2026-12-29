#include "gui/nav/TrackNavAlertScreen.hpp"
#include "gui/nav/NavDraw.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"

#include <cstdio>

using namespace SDK::GUI;
using F = Theme::Font;

TrackNavAlertScreen::TrackNavAlertScreen(Model& model)
    : Screen(model)
{
}

TrackNavAlertScreen::~TrackNavAlertScreen()
{
    if (mDismissTimer) {
        lv_timer_delete(mDismissTimer);
        mDismissTimer = nullptr;
    }
}

void TrackNavAlertScreen::build()
{
    mAlert = mModel.takePendingNavAlert();

    const uint32_t bgCol = mAlert.isOffCourse ? 0x550000 : 0x000000;
    lv_obj_set_style_bg_color(mRoot, Theme::rgb(bgCol), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(mRoot, LV_OPA_COVER, LV_PART_MAIN);

    mArrowBox = Theme::container(mRoot, 80, 18, 80, 80);
    lv_obj_add_event_cb(mArrowBox, &TrackNavAlertScreen::drawArrowCb, LV_EVENT_DRAW_MAIN, this);

    char distBuf[32];
    if (mAlert.isOffCourse) {
        std::snprintf(distBuf, sizeof(distBuf), "OFF COURSE");
    } else if (mAlert.distanceM <= 0.5f) {
        std::snprintf(distBuf, sizeof(distBuf), "REMINDER");
    } else if (mModel.isUnitsImperial()) {
        std::snprintf(distBuf, sizeof(distBuf), "IN %d FT", static_cast<int>(mAlert.distanceM * 3.28084f));
    } else {
        std::snprintf(distBuf, sizeof(distBuf), "IN %d M", static_cast<int>(mAlert.distanceM));
    }
    mDistLabel = Theme::label(mRoot, F::SemiBold35, distBuf, 12, 102, 216);

    mPromptLabel = Theme::label(mRoot, F::SemiBold25, mAlert.text, 16, 146, 208);
    lv_label_set_long_mode(mPromptLabel, LV_LABEL_LONG_WRAP);

    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::NONE, Widgets::Buttons::AMBER);
}

void TrackNavAlertScreen::onShow()
{
    mDismissTimer = lv_timer_create(&TrackNavAlertScreen::dismissTimerCb, 5000, this);
    if (mDismissTimer) {
        lv_timer_set_repeat_count(mDismissTimer, 1);
    }
}

void TrackNavAlertScreen::onHide()
{
    if (mDismissTimer) {
        lv_timer_delete(mDismissTimer);
        mDismissTimer = nullptr;
    }
}

void TrackNavAlertScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (ScreenManager::instance().popupKey(code)) {
        return;
    }
    if (code == Btn::L1 || code == Btn::L2) {
        ScreenManager::instance().goTo(ScreenId::Track);
    }
}

void TrackNavAlertScreen::dismissTimerCb(lv_timer_t* t)
{
    auto* self = static_cast<TrackNavAlertScreen*>(lv_timer_get_user_data(t));
    if (self) {
        self->mDismissTimer = nullptr;
        ScreenManager::instance().goTo(ScreenId::Track);
    }
}

void TrackNavAlertScreen::drawArrowCb(lv_event_t* e)
{
    auto* self = static_cast<TrackNavAlertScreen*>(lv_event_get_user_data(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    if (!self || !layer) {
        return;
    }
    if (self->mAlert.isOffCourse) {
        const float rel = self->mAlert.returnBearingDeg - self->mModel.getNavSnapshot().headingDeg;
        NavDraw::drawRotatedArrow(layer, 40, 40, 28, rel, Theme::rgb(0xFFAA00), 6);
    } else {
        NavDraw::drawTurnArrow(
            layer, 40, 40, 28,
            static_cast<Nav::TurnType>(self->mAlert.turnType),
            Theme::rgb(0x00FFAA), 6);
    }
}
