#include "gui/nav/RouteListScreen.hpp"
#include "gui/screens/ScreenManager.hpp"

#include <cstdio>

using Style = WheelMenu::Item::Style;

RouteListScreen::RouteListScreen(Model& model)
    : Screen(model)
{
}

void RouteListScreen::build()
{
    rebuildItems();
}

void RouteListScreen::onShow()
{
    mModel.resetIdleTimer();
    const int16_t armed = mModel.getArmedRouteIndex();
    if (mMenu) {
        const uint16_t sel = (armed >= 0 && static_cast<uint16_t>(armed + 1) < mMenu->count())
                                 ? static_cast<uint16_t>(armed + 1)
                                 : 0;
        mMenu->select(sel);
    }
}

void RouteListScreen::onRouteList()
{
    rebuildItems();
}

void RouteListScreen::rebuildItems()
{
    mMenu.reset();
    const Nav::RouteLibrary* lib = mModel.getRouteLibrary();
    const size_t count = lib ? lib->size() : 0;
    const bool imperial = mModel.isUnitsImperial();

    mItems.clear();
    mItems.resize(count + 1);
    mTipBufs.assign((count + 1) * 24, '\0');

    mItems[0] = { Style::Simple, "None (Free)" };

    for (size_t i = 0; i < count; ++i) {
        const Nav::RouteEntry& e = lib->entry(i);
        char* tip = &mTipBufs[(i + 1) * 24];
        const float distM = static_cast<float>(e.totalDistDm) * 0.1f;
        if (imperial) {
            std::snprintf(tip, 24, "%.1f mi", distM / 1609.344f);
        } else {
            std::snprintf(tip, 24, "%.1f km", distM / 1000.0f);
        }
        mItems[i + 1].style = Style::Tip;
        mItems[i + 1].text = e.name;
        mItems[i + 1].tip = tip;
        mItems[i + 1].itemTip = tip;
    }

    mMenu = std::make_unique<WheelMenu>(mRoot, mItems.data(), static_cast<uint16_t>(mItems.size()));
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
    mTitle = std::make_unique<Widgets::Title>(mRoot, "ROUTES");
}

void RouteListScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: if (mMenu) mMenu->prev(); break;
        case Btn::L2: if (mMenu) mMenu->next(); break;
        case Btn::R1: {
            const uint16_t sel = mMenu ? mMenu->selected() : 0;
            const int16_t idx = (sel == 0) ? -1 : static_cast<int16_t>(sel - 1);
            mModel.selectRoute(idx);
            ScreenManager::instance().goTo(ScreenId::Main);
            break;
        }
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Main);
            break;
        default:
            break;
    }
}
