#!/usr/bin/env python3
"""Generate cohesive UNA-style PNG icons for Blaze Run."""

from __future__ import annotations

import os
import sys
from pathlib import Path

from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
KIT_ROOT = Path(os.environ.get("UNA_APP_KIT", REPO_ROOT.parent / "una-app-kit"))
sys.path.insert(0, str(KIT_ROOT / "python"))

from una_kit_icons import (  # noqa: E402
    AMBER,
    CANVAS,
    TEAL_DEEP,
    TEAL_MAIN,
    draw_capsule,
    paint_layer,
    save_icon_pair,
    xf,
)


def render_runner(
    canvas: Image.Image,
    scale: float = 1.0,
    ox: float = 300.0,
    oy: float = 300.0,
    stroke_boost: float = 1.0,
) -> None:
    """Composite a stylized geometric runner with an amber speed trail onto an RGBA canvas."""
    s = scale * stroke_boost

    # Amber motion streaks behind the runner (echoes Blaze Workout's amber accents).
    streak_top_a = xf((78, 224), scale, ox, oy)
    streak_top_b = xf((182, 224), scale, ox, oy)
    streak_mid_a = xf((58, 306), scale, ox, oy)
    streak_mid_b = xf((154, 306), scale, ox, oy)

    # Head
    hx, hy = xf((366, 134), scale, ox, oy)
    hr = 52 * s

    # Torso (leaning forward)
    torso_top = xf((326, 226), scale, ox, oy)
    torso_bot = xf((270, 344), scale, ox, oy)

    # Arms
    arm_back_1 = xf((314, 232), scale, ox, oy)
    arm_back_2 = xf((218, 260), scale, ox, oy)
    arm_back_3 = xf((184, 326), scale, ox, oy)

    arm_fwd_1 = xf((326, 236), scale, ox, oy)
    arm_fwd_2 = xf((414, 250), scale, ox, oy)
    arm_fwd_3 = xf((454, 198), scale, ox, oy)

    # Legs
    leg_back_1 = xf((270, 344), scale, ox, oy)
    leg_back_2 = xf((206, 408), scale, ox, oy)
    leg_back_3 = xf((144, 466), scale, ox, oy)

    leg_fwd_1 = xf((274, 342), scale, ox, oy)
    leg_fwd_2 = xf((372, 378), scale, ox, oy)
    leg_fwd_3 = xf((346, 480), scale, ox, oy)

    streak_layer = paint_layer(
        canvas.width,
        AMBER,
        lambda d: (
            draw_capsule(d, streak_top_a, streak_top_b, 34 * s),
            draw_capsule(d, streak_mid_a, streak_mid_b, 30 * s),
        ),
    )

    back_limbs = paint_layer(
        canvas.width,
        TEAL_DEEP,
        lambda d: (
            draw_capsule(d, arm_back_1, arm_back_2, 42 * s),
            draw_capsule(d, arm_back_2, arm_back_3, 38 * s),
            draw_capsule(d, leg_back_1, leg_back_2, 50 * s),
            draw_capsule(d, leg_back_2, leg_back_3, 46 * s),
        ),
    )

    front_body = paint_layer(
        canvas.width,
        TEAL_MAIN,
        lambda d: (
            d.ellipse((hx - hr, hy - hr, hx + hr, hy + hr), fill=255),
            draw_capsule(d, torso_top, torso_bot, 76 * s),
            draw_capsule(d, arm_fwd_1, arm_fwd_2, 44 * s),
            draw_capsule(d, arm_fwd_2, arm_fwd_3, 40 * s),
            draw_capsule(d, leg_fwd_1, leg_fwd_2, 52 * s),
            draw_capsule(d, leg_fwd_2, leg_fwd_3, 48 * s),
        ),
    )

    canvas.alpha_composite(streak_layer)
    canvas.alpha_composite(back_limbs)
    canvas.alpha_composite(front_body)


def main() -> None:
    res_dir = REPO_ROOT / "Resources"
    res_dir.mkdir(parents=True, exist_ok=True)

    canvas60 = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    render_runner(canvas60, scale=0.94, ox=300.0, oy=300.0, stroke_boost=1.0)

    canvas30 = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    render_runner(canvas30, scale=0.96, ox=300.0, oy=300.0, stroke_boost=1.10)

    save_icon_pair(canvas60, canvas30, res_dir)
    for name in ("icon_60x60.png", "icon_30x30.png"):
        im = Image.open(res_dir / name)
        print(f"Generated {res_dir / name}: {im.size[0]}x{im.size[1]} {im.mode}")


if __name__ == "__main__":
    main()
