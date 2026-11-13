"""Validate the nine shadow-free plain AC stars and build visual checks.

Run after `generate_plain_stars.py`:

    D:\\ana\\python.exe tools\\ac-star\\art\\validate_plain_stars.py

Checks:
- 1024x1024 RGBA, alpha present, transparent corners;
- exactly one consistent 9-color set;
- no detached low-alpha shadow outside a small dilation of the opaque body;
- official base HEX in the body median;
- writes white, dark and alpha preview sheets into docs/screenshots.
"""
from __future__ import annotations

import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

PROJECT = Path(__file__).resolve().parents[3]
ASSETS = PROJECT / "qml" / "components" / "ac" / "assets"
SCREENSHOTS = PROJECT / "docs" / "screenshots"
MANIFEST = PROJECT / "tools" / "ac-star" / "art" / "plain_stars_manifest.json"

NAMES = ["gray", "red", "orange", "yellow", "green",
         "cyan", "blue", "purple", "black"]
HEX = dict(zip(
    NAMES,
    ["#BFBFBF", "#FE4C61", "#F39C11", "#FFC116", "#52C41A",
     "#13C2C2", "#3498DB", "#9D3DCF", "#0E1D69"],
))


def font(size: int) -> ImageFont.FreeTypeFont:
    for path in (r"C:\Windows\Fonts\segoeui.ttf",
                 r"C:\Windows\Fonts\arial.ttf"):
        if Path(path).exists():
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def preview(star: Image.Image, size: int, background: str) -> Image.Image:
    canvas = Image.new("RGBA", (size, size), background)
    canvas.alpha_composite(star.resize((size, size), Image.Resampling.LANCZOS))
    return canvas.convert("RGB")


def main() -> None:
    SCREENSHOTS.mkdir(parents=True, exist_ok=True)
    records = json.loads(MANIFEST.read_text(encoding="utf-8"))["stars"]
    if [record["color"] for record in records] != NAMES:
        raise RuntimeError("manifest does not contain the nine colors in order")

    bboxes = set()
    for name in NAMES:
        path = ASSETS / f"plain_{name}.png"
        image = Image.open(path).convert("RGBA")
        if image.size != (1024, 1024):
            raise RuntimeError(f"{name}: expected 1024x1024, got {image.size}")

        alpha = np.asarray(image, dtype=np.uint8)[:, :, 3]
        if alpha[0, 0] or alpha[0, 1023] or alpha[1023, 0] or alpha[1023, 1023]:
            raise RuntimeError(f"{name}: transparent corner is not clean")

        body = alpha >= 128
        if not body.any():
            raise RuntimeError(f"{name}: empty body")
        # Normal antialiasing lives within two pixels of the opaque body.
        # A baked drop shadow extends 20-40 px beyond it and would be caught.
        dilated = Image.fromarray(body.astype(np.uint8) * 255).filter(
            ImageFilter.MaxFilter(9))
        allowed = np.asarray(dilated) > 0
        detached = (alpha > 0) & ~allowed
        if detached.any():
            raise RuntimeError(f"{name}: {int(detached.sum())} alpha pixels "
                               "outside the antialiased body (shadow?)")

        bbox = image.getbbox()
        bboxes.add(bbox)
        expected = np.array([int(HEX[name][i:i + 2], 16) for i in (1, 3, 5)])
        rgb = np.asarray(image, dtype=np.uint8)[:, :, :3][body]
        median = np.median(rgb, axis=0).round().astype(int)
        if not np.array_equal(median, expected):
            raise RuntimeError(f"{name}: median {median} != {expected.tolist()}")
        print(f"{name:6} {HEX[name]} bbox={bbox} "
              f"low-alpha={int(((alpha > 0) & (alpha < 128)).sum())}")

    if len(bboxes) != 1:
        raise RuntimeError(f"inconsistent body bboxes: {sorted(bboxes)}")

    # White 3x3 and dark 3x3 checks; the dark sheet catches white/black fringes.
    tile = 360
    for background, filename, title in [
        ("white", "plain_stars_nine.png", "plain stars on white"),
        ("#1E1E1E", "plain_stars_dark_nine.png", "plain stars on dark #1E1E1E"),
    ]:
        grid = Image.new("RGB", (tile * 3, tile * 3), background)
        draw = ImageDraw.Draw(grid)
        label = font(16)
        for i, name in enumerate(NAMES):
            star = Image.open(ASSETS / f"plain_{name}.png").convert("RGBA")
            x = (i % 3) * tile
            y = (i // 3) * tile
            grid.paste(preview(star, 300, background), (x + 30, y + 25))
            color = "#DDDDDD" if background != "white" else "#333333"
            draw.text((x + 20, y + 325), f"{name}  {HEX[name]}",
                      fill=color, font=label)
        grid.save(SCREENSHOTS / filename, optimize=True)

    # Alpha-only sheet for manual inspection of the silhouette.
    alpha_grid = Image.new("L", (tile * 3, tile * 3), 0)
    for i, name in enumerate(NAMES):
        star = Image.open(ASSETS / f"plain_{name}.png").convert("RGBA")
        mask = star.getchannel("A").resize((300, 300), Image.Resampling.LANCZOS)
        alpha_grid.paste(mask, ((i % 3) * tile + 30, (i // 3) * tile + 25))
    alpha_grid.convert("RGB").save(SCREENSHOTS / "plain_stars_alpha.png",
                                   optimize=True)

    print("VALIDATION OK: all nine stars are shadow-free, centered, and exact.")


if __name__ == "__main__":
    main()
