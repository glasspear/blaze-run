#pragma once

#include <memory>
#include <vector>

#include "gui/screens/Screen.hpp"
#include "gui/widgets/WheelMenu.hpp"
#include "gui/widgets/Widgets.hpp"

class RouteListScreen : public Screen {
public:
    explicit RouteListScreen(Model& model);

protected:
    void build() override;
    void onShow() override;
    void onKey(uint8_t code) override;
    void onRouteList() override;

private:
    void rebuildItems();

    std::unique_ptr<WheelMenu>        mMenu;
    std::unique_ptr<Widgets::Buttons> mButtons;
    std::unique_ptr<Widgets::Title>   mTitle;
    std::vector<WheelMenu::Item>      mItems;
    struct RowText {
        char text[64];
        char itemText[64];
        char tip[24];
    };
    std::vector<RowText>              mRows;
};
