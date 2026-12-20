#pragma once

#include <cmath>
#include <cstdint>

#include "lvgl.h"
#include "NavFormat.hpp"

namespace NavDraw {

inline void drawLine(lv_layer_t* layer, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                     lv_color_t color, int32_t width)
{
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = color;
    dsc.width = width;
    dsc.round_start = 1;
    dsc.round_end = 1;
    dsc.p1.x = static_cast<lv_value_precise_t>(x1);
    dsc.p1.y = static_cast<lv_value_precise_t>(y1);
    dsc.p2.x = static_cast<lv_value_precise_t>(x2);
    dsc.p2.y = static_cast<lv_value_precise_t>(y2);
    lv_draw_line(layer, &dsc);
}

inline void drawTurnArrow(lv_layer_t* layer, int32_t cx, int32_t cy, int32_t r,
                          Nav::TurnType type, lv_color_t color, int32_t width)
{
    switch (type) {
        case Nav::TurnType::Left:
            drawLine(layer, cx + r / 3, cy + r, cx + r / 3, cy - r / 5, color, width);
            drawLine(layer, cx + r / 3, cy - r / 5, cx - r, cy - r / 5, color, width);
            drawLine(layer, cx - r, cy - r / 5, cx - r / 2, cy - r * 3 / 4, color, width);
            drawLine(layer, cx - r, cy - r / 5, cx - r / 2, cy + r / 3, color, width);
            break;
        case Nav::TurnType::SlightLeft:
            drawLine(layer, cx + r / 4, cy + r, cx + r / 4, cy, color, width);
            drawLine(layer, cx + r / 4, cy, cx - r * 3 / 4, cy - r, color, width);
            drawLine(layer, cx - r * 3 / 4, cy - r, cx - r * 3 / 4, cy - r / 3, color, width);
            drawLine(layer, cx - r * 3 / 4, cy - r, cx - r / 8, cy - r * 4 / 5, color, width);
            break;
        case Nav::TurnType::SharpLeft:
            drawLine(layer, cx + r / 2, cy + r, cx + r / 2, cy - r / 2, color, width);
            drawLine(layer, cx + r / 2, cy - r / 2, cx - r * 3 / 4, cy + r / 2, color, width);
            drawLine(layer, cx - r * 3 / 4, cy + r / 2, cx - r * 3 / 4, cy - r / 6, color, width);
            drawLine(layer, cx - r * 3 / 4, cy + r / 2, cx - r / 6, cy + r / 2, color, width);
            break;
        case Nav::TurnType::Right:
            drawLine(layer, cx - r / 3, cy + r, cx - r / 3, cy - r / 5, color, width);
            drawLine(layer, cx - r / 3, cy - r / 5, cx + r, cy - r / 5, color, width);
            drawLine(layer, cx + r, cy - r / 5, cx + r / 2, cy - r * 3 / 4, color, width);
            drawLine(layer, cx + r, cy - r / 5, cx + r / 2, cy + r / 3, color, width);
            break;
        case Nav::TurnType::SlightRight:
            drawLine(layer, cx - r / 4, cy + r, cx - r / 4, cy, color, width);
            drawLine(layer, cx - r / 4, cy, cx + r * 3 / 4, cy - r, color, width);
            drawLine(layer, cx + r * 3 / 4, cy - r, cx + r * 3 / 4, cy - r / 3, color, width);
            drawLine(layer, cx + r * 3 / 4, cy - r, cx + r / 8, cy - r * 4 / 5, color, width);
            break;
        case Nav::TurnType::SharpRight:
            drawLine(layer, cx - r / 2, cy + r, cx - r / 2, cy - r / 2, color, width);
            drawLine(layer, cx - r / 2, cy - r / 2, cx + r * 3 / 4, cy + r / 2, color, width);
            drawLine(layer, cx + r * 3 / 4, cy + r / 2, cx + r * 3 / 4, cy - r / 6, color, width);
            drawLine(layer, cx + r * 3 / 4, cy + r / 2, cx + r / 6, cy + r / 2, color, width);
            break;
        case Nav::TurnType::UTurn:
            drawLine(layer, cx + r / 2, cy + r, cx + r / 2, cy - r / 3, color, width);
            drawLine(layer, cx + r / 2, cy - r / 3, cx, cy - r * 4 / 5, color, width);
            drawLine(layer, cx, cy - r * 4 / 5, cx - r / 2, cy - r / 3, color, width);
            drawLine(layer, cx - r / 2, cy - r / 3, cx - r / 2, cy + r / 2, color, width);
            drawLine(layer, cx - r / 2, cy + r / 2, cx - r, cy, color, width);
            drawLine(layer, cx - r / 2, cy + r / 2, cx, cy, color, width);
            break;
        default:
            // Straight / Info / Water / Summit / Finish: upward arrow.
            drawLine(layer, cx, cy + r, cx, cy - r, color, width);
            drawLine(layer, cx, cy - r, cx - r / 2, cy - r / 3, color, width);
            drawLine(layer, cx, cy - r, cx + r / 2, cy - r / 3, color, width);
            break;
    }
}

inline void drawRotatedArrow(lv_layer_t* layer, int32_t cx, int32_t cy, int32_t r,
                             float relDeg, lv_color_t color, int32_t width)
{
    const float rad = relDeg * 0.017453292519943295f;
    const float sx = std::sin(rad);
    const float cyv = -std::cos(rad);
    const int32_t tipX = cx + static_cast<int32_t>(sx * r);
    const int32_t tipY = cy + static_cast<int32_t>(cyv * r);
    const int32_t tailX = cx - static_cast<int32_t>(sx * r * 0.7f);
    const int32_t tailY = cy - static_cast<int32_t>(cyv * r * 0.7f);
    drawLine(layer, tailX, tailY, tipX, tipY, color, width);

    const float radL = (relDeg - 145.0f) * 0.017453292519943295f;
    const float radR = (relDeg + 145.0f) * 0.017453292519943295f;
    drawLine(layer, tipX, tipY,
             tipX + static_cast<int32_t>(std::sin(radL) * r * 0.55f),
             tipY - static_cast<int32_t>(std::cos(radL) * r * 0.55f),
             color, width);
    drawLine(layer, tipX, tipY,
             tipX + static_cast<int32_t>(std::sin(radR) * r * 0.55f),
             tipY - static_cast<int32_t>(std::cos(radR) * r * 0.55f),
             color, width);
}

inline void drawChevron(lv_layer_t* layer, int32_t px, int32_t py,
                        float ux, float uy, int32_t size,
                        lv_color_t color, int32_t width)
{
    // Perpendicular vector (-uy, ux)
    const float nx = -uy;
    const float ny = ux;
    const int32_t backX1 = px + static_cast<int32_t>((-ux + nx * 0.75f) * size);
    const int32_t backY1 = py + static_cast<int32_t>((-uy + ny * 0.75f) * size);
    const int32_t backX2 = px + static_cast<int32_t>((-ux - nx * 0.75f) * size);
    const int32_t backY2 = py + static_cast<int32_t>((-uy - ny * 0.75f) * size);
    drawLine(layer, backX1, backY1, px, py, color, width);
    drawLine(layer, backX2, backY2, px, py, color, width);
}

} // namespace NavDraw
