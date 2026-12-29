#pragma once

#include "lvgl.h"
#include "NavEngine.hpp"
#include "NavRouteLoader.hpp"

/// ClimbPro-style elevation profile screen for routes with detected climbs (.uroute v2).
class NavClimbFace {
public:
    explicit NavClimbFace(lv_obj_t* parent);

    lv_obj_t* root() const { return mRoot; }

    void setRoute(const Nav::RouteData* route);
    void setNavData(const Nav::Snapshot& snap, bool imperial);

private:
    static void drawEventCb(lv_event_t* e);
    void onDraw(lv_layer_t* layer);

    lv_obj_t* mRoot        = nullptr;
    lv_obj_t* mTopLabel    = nullptr;
    lv_obj_t* mGradeLabel  = nullptr;
    lv_obj_t* mDistLabel   = nullptr;
    lv_obj_t* mGainLabel   = nullptr;

    const Nav::RouteData* mRoute    = nullptr;
    Nav::Snapshot         mSnap {};
    bool                  mImperial = false;
};
