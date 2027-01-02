#include "gui/nav/RouteListScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/WorkoutUi.hpp"

#include <cstdio>
#include <cstring>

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
    mRows.assign(count + 1, RowText{});

    mItems[0] = { Style::Simple, "None (Free)", nullptr, Theme::font(Theme::Font::SemiBold25) };

    for (size_t i = 0; i < count; ++i) {
        const Nav::RouteEntry& e = lib->entry(i);
        RowText& row = mRows[i + 1];
        WorkoutUi::toText(e.name, row.text, sizeof(row.text));
        std::memcpy(row.itemText, row.text, sizeof(row.itemText));

        const lv_font_t* centerFont =
            WorkoutUi::textWidth(row.text, Theme::font(Theme::Font::SemiBold25)) <= 196
                ? Theme::font(Theme::Font::SemiBold25)
                : Theme::font(Theme::Font::SemiBold20);
        WorkoutUi::fitWidth(row.text, sizeof(row.text), centerFont, 196);
        WorkoutUi::fitWidth(row.itemText, sizeof(row.itemText), Theme::font(Theme::Font::Medium18), 184);

        const float distM = static_cast<float>(e.totalDistDm) * 0.1f;
        if (imperial) {
            std::snprintf(row.tip, sizeof(row.tip), "%.1f mi", distM / 1609.344f);
        } else {
            std::snprintf(row.tip, sizeof(row.tip), "%.1f km", distM / 1000.0f);
        }
        mItems[i + 1] = {
            Style::Tip,
            row.text,
            row.itemText,
            centerFont,
            row.tip,
            SDK::GUI::Color::TEAL
        };
        mItems[i + 1].itemTip = row.tip;
        mItems[i + 1].centerTipColor = SDK::GUI::Color::WHITE;
    }

    mMenu = std::make_unique<WheelMenu>(mRoot, mItems.data(), static_cast<uint16_t>(mItems.size()));
    mMenu->setCircular(mItems.size() > 1);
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
            // [BLAZE-RUN] Arming a GPS route switches out of indoor (no-GPS) modes to Road.
            if (idx >= 0 && !RunProfile::runTypeUsesGps(
                    static_cast<RunProfile::RunType>(mModel.getSettings().runType))) {
                Settings sett = mModel.getSettings();
                sett.runType = static_cast<uint8_t>(RunProfile::RunType::Road);
                mModel.saveSettings(sett);
            }
            mModel.selectRoute(idx);
            mModel.menu().set(App::MenuNav::Root::ID_START);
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
