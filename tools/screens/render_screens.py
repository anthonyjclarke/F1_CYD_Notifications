#!/usr/bin/env python3
"""Render every TFT screen from the firmware's drawing code for the docs.

Compiles include/display_renderer.h and friends on the host against a pixel-accurate
TFT_eSPI stand-in (tools/screens/stubs) and the real GFX fonts from the PlatformIO
TFT_eSPI package, then writes PNGs (2x, nearest neighbour), animated GIFs of the car
passes and a contact sheet to images/tft/.

  python3 tools/screens/render_screens.py            # build `pio run -e cyd` first
  python3 tools/screens/render_screens.py --compare DIR  # diff against device BMPs
"""

import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image, ImageChops, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
TFT_ESPI = ROOT / ".pio/libdeps/cyd/TFT_eSPI"
OUT = ROOT / "images/tft"
W, H, SCALE = 320, 240, 2

TITLES = {
    "01_boot_splash": "Boot splash",
    "02_startup": "Startup credits",
    "03_race_week_countdown": "Race week countdown",
    "04_race_details": "Race details",
    "05_race_schedule": "Race schedule",
    "06_session_starting_soon": "Session starting soon",
    "07_session_on_now": "Session on now",
    "08_race_result": "Race result",
    "09_driver_standings": "Driver standings",
    "10_constructor_standings": "Constructor standings",
    "11_season_champions": "Season champions",
    "12_final_driver_standings": "Final driver standings",
    "13_final_constructor_standings": "Final constructor standings",
    "14_next_season": "Next season countdown",
    "15_next_season_unpublished": "Next season – not published",
    "16_reset_web_login": "Reset web login (BOOT)",
}


def to_image(path):
    raw = path.read_bytes()
    img = Image.new("RGB", (W, H))
    px = img.load()
    for i in range(W * H):
        v = raw[2 * i] | (raw[2 * i + 1] << 8)
        # Same 565 -> 888 expansion as the device's BMP capture
        px[i % W, i // W] = (((v >> 11) & 0x1F) * 255 // 31,
                             ((v >> 5) & 0x3F) * 255 // 63, (v & 0x1F) * 255 // 31)
    return img


def build(work):
    if not (TFT_ESPI / "Fonts/GFXFF").is_dir():
        raise SystemExit("TFT_eSPI fonts missing: run `pio run -e cyd` first")
    for name in ("config.h", "types.h", "time_utils.h", "timezone_ntp_options.h",
                 "display_renderer.h", "display_states.h", "race_animation.h",
                 "f1_logo.h", "f1_race_car.h"):
        shutil.copy2(ROOT / "include" / name, work / name)
    for stub in (ROOT / "tests/host/stubs").glob("*.h"):
        if stub.name != "TFT_eSPI.h":
            shutil.copy2(stub, work / stub.name)
    shutil.copy2(ROOT / "tools/screens/stubs/TFT_eSPI.h", work / "TFT_eSPI.h")
    exe = work / "render_screens"
    subprocess.run(["c++", "-std=c++11", "-O1", "-w", "-I", str(work), "-I", str(TFT_ESPI),
                    str(ROOT / "tools/screens/render_screens.cpp"), "-o", str(exe)], check=True)
    frames = work / "frames"
    frames.mkdir()
    subprocess.run([str(exe), str(frames)], check=True)
    return frames


def differing(a, b):
    """Number of pixels that differ between two RGB images."""
    mask = ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v else 0)
    return mask.histogram()[255]


def compare(frames, captures):
    """Pixel-diff rendered stills against device BMP captures (closest match each)."""
    rendered = {p.stem: to_image(p) for p in frames.glob("[0-9][0-9]_*.rgb565")
                if not p.stem[-4:-3] == "_"}
    for bmp in sorted(captures.glob("*.bmp")):
        shot = Image.open(bmp).convert("RGB")
        name, diff = min(((n, differing(img, shot)) for n, img in rendered.items()),
                         key=lambda item: item[1])
        print(f"{bmp.name}: closest {name}, {diff} differing pixels")


def contact_sheet(stills):
    cols, pad, label = 4, 16, 28
    rows = (len(stills) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (W + pad) + pad, rows * (H + label + pad) + pad), (24, 24, 24))
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("/System/Library/Fonts/Helvetica.ttc", 15)
    except OSError:
        font = ImageFont.load_default()
    for i, (name, img) in enumerate(stills):
        x = pad + (i % cols) * (W + pad)
        y = pad + (i // cols) * (H + label + pad)
        draw.text((x, y + 4), TITLES[name], fill=(230, 230, 230), font=font)
        sheet.paste(img, (x, y + label))
    return sheet


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--compare", type=Path, help="directory of device screenshot BMPs")
    args = parser.parse_args()

    with tempfile.TemporaryDirectory(prefix="f1-screens-") as temp:
        frames = build(Path(temp))
        if args.compare:
            compare(frames, args.compare)
            return
        if OUT.exists():
            shutil.rmtree(OUT)
        OUT.mkdir(parents=True)
        stills = []
        for name in TITLES:
            img = to_image(frames / f"{name}.rgb565")
            stills.append((name, img))
            img.resize((W * SCALE, H * SCALE), Image.NEAREST).save(OUT / f"{name}.png", optimize=True)
            seq = sorted(frames.glob(f"{name}_[0-9][0-9][0-9].rgb565"))
            if seq:
                gif = [to_image(p).resize((W * SCALE, H * SCALE), Image.NEAREST)
                       .quantize(colors=64, method=Image.MEDIANCUT) for p in seq]
                gif[0].save(OUT / f"{name}.gif", save_all=True, append_images=gif[1:],
                            duration=40, loop=0, optimize=True)
        contact_sheet(stills).save(OUT / "all_screens.png", optimize=True)
        print(f"Wrote {len(stills)} screens to {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
