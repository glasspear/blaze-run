#pragma once

#include <memory>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/Widgets.hpp"
#include "NavEngine.hpp"

class TrackNavAlertScreen : public Screen {
public:
    explicit TrackNavAlertScreen(Model& model);
    ~TrackNavAlertScreen() override;

protected:
    void build() override;
    void onShow() override;
    void onHide() override;
    void onKey(uint8_t code) override;

private:
    static void dismissTimerCb(lv_timer_t* t);
    static void drawArrowCb(lv_event_t* e);

    Nav::AlertPayload mAlert {};
    lv_obj_t*         mArrowBox = nullptr;
    lv_obj_t*         mDistLabel = nullptr;
    lv_obj_t*         mPromptLabel = nullptr;
    lv_timer_t*       mDismissTimer = nullptr;
    std::unique_ptr<Widgets::Buttons> mButtons;
};
