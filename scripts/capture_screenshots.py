#!/usr/bin/env python3
"""Capture store preview screenshots from BlazeRunSimulator."""

from __future__ import annotations

import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
KIT_ROOT = Path(os.environ.get("UNA_APP_KIT", REPO_ROOT.parent / "una-app-kit"))
sys.path.insert(0, str(KIT_ROOT / "python"))

from capture_screenshots import upscale_and_save  # noqa: E402


def sample_run_profiles() -> dict:
    return {
        "version": 1,
        "active_index": 0,
        "weight_kg": 72.0,
        "profiles": [
            {
                "name": "Trail",
                "show_map": True,
                "screens": [
                    {
                        "layout": 4,
                        "fields": ["pace", "hr", "distance", "elev_gain"],
                    },
                    {
                        "layout": 3,
                        "fields": ["timer", "avg_pace", "cadence", "hr"],
                    },
                ],
            }
        ],
    }


def main() -> None:
    app_sim = (
        REPO_ROOT
        / "Software"
        / "Apps"
        / "LVGL-GUI"
        / "simulator"
        / "build"
        / "bin"
        / "BlazeRunSimulator"
    )
    if not app_sim.is_file():
        raise SystemExit("Simulator not built yet. Build BlazeRunSimulator first.")

    app_out_dir = REPO_ROOT / "Resources" / "previews" / "app"
    env = os.environ.copy()
    env["SDL_VIDEODRIVER"] = "dummy"

    with tempfile.TemporaryDirectory(prefix="blaze_run_sim_") as tmp:
        tmp_path = Path(tmp)
        sim_cwd = tmp_path / "a" / "b" / "c" / "d" / "e"
        sim_cwd.mkdir(parents=True, exist_ok=True)
        for shared_dir in (tmp_path / "Output" / "SharedData", tmp_path / "SharedData"):
            shared_dir.mkdir(parents=True, exist_ok=True)
            (shared_dir / "run_profiles.json").write_text(
                json.dumps(sample_run_profiles(), indent=2) + "\n",
                encoding="utf-8",
            )

        cap_dir = tmp_path / "captures"
        cap_dir.mkdir(parents=True, exist_ok=True)

        subprocess.run(
            [str(app_sim), "--scale", "1", "--capture-dir", str(cap_dir)],
            cwd=sim_cwd,
            env=env,
            check=True,
        )

        for stem in (
            "01_main_menu",
            "02_track_live",
            "03_data_screen_2",
            "04_data_screen_3",
            "05_action_menu",
            "06_settings",
        ):
            src = cap_dir / f"{stem}.bmp"
            dst = app_out_dir / f"{stem}.png"
            w, h = upscale_and_save(src, dst, scale=2)
            print(f"Saved {dst} ({w}x{h})")


if __name__ == "__main__":
    main()
