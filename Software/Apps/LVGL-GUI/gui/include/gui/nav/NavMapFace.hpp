#pragma once

#include "lvgl.h"
#include "NavEngine.hpp"
#include "NavRouteLoader.hpp"

class NavMapFace {
public:
    explicit NavMapFace(lv_obj_t* parent);

    lv_obj_t* root() const { return mRoot; }

    void setRoute(const Nav::RouteData* route);
    void setNavData(const Nav::Snapshot& snap,
                    const Nav::BreadcrumbPt* breadcrumbs,
                    uint16_t breadcrumbCount,
                    bool imperial);

private:
    static void drawEventCb(lv_event_t* e);
    void onDraw(lv_layer_t* layer);

    lv_obj_t* mRoot = nullptr;
    lv_obj_t* mTopLabel = nullptr;
    lv_obj_t* mBottomDist = nullptr;
    lv_obj_t* mBottomText = nullptr;
    lv_obj_t* mArrowBox = nullptr;
    lv_obj_t* mTopBar = nullptr;
    lv_obj_t* mBottomBar = nullptr;

    const Nav::RouteData*    mRoute = nullptr;
    Nav::Snapshot            mSnap {};
    const Nav::BreadcrumbPt* mBreadcrumbs = nullptr;
    uint16_t                 mBreadcrumbCount = 0;
    bool                     mImperial = false;
};
