"""Generate the nine permanent plain AC stars with official Luogu colours.

The existing Blender studio render is kept as the geometric/shading source.
Its old, intentionally-pastel albedo is converted to a neutral luminance field,
then remapped to the current official Luogu difficulty colour in linear sRGB.
The median opaque body pixel is exactly the official HEX value; brighter facets
and white specular highlights remain, so the folded-paper volume is preserved.

This is an offline asset-generation step.  The runtime still loads one static
RGBA PNG for each difficulty, and never recolours or applies a shader.
"""
from __future__ import annotations

import json
import os
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

PROJECT = Path(__file__).resolve().parents[3]
SOURCE = PROJECT / "tools" / "ac-star" / "art" / "final"
OUTPUT = PROJECT / "qml" / "components" / "ac" / "assets"
SCREENSHOTS = PROJECT / "docs" / "screenshots"

# Luogu difficulty 0..8, measured from the live label spans on 2026-11-13.
# e.g. 入门 -> span.lcolor--pink-3 -> rgb(254,76,97)
#      提高 -> span.lcolor--cyan-3 -> rgb(19,194,194)
#      NOI  -> span.lcolor--lapis-4 -> rgb(14,29,105)
COLORS = [
    ("gray", "#BFBFBF", "gray"),
    ("red", "#FE4C61", "red"),
    ("orange", "#F39C11", "orange"),
    ("yellow", "#FFC116", "yellow"),
    ("green", "#52C41A", "green"),
    ("cyan", "#13C2C2", "teal"),
    ("blue", "#3498DB", "blue"),
    ("purple", "#9D3DCF", "purple"),
    ("black", "#0E1D69", "black"),
]


def hex_rgb(value: str) -> np.ndarray:
    value = value.lstrip("#")
    return np.array([int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4)])


def srgb_to_linear(value: np.ndarray) -> np.ndarray:
    return np.where(value <= 0.04045, value / 12.92,
                    ((value + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(value: np.ndarray) -> np.ndarray:
    value = np.clip(value, 0.0, 1.0)
    return np.where(value <= 0.0031308, value * 12.92,
                    1.055 * np.power(value, 1.0 / 2.4) - 0.055)


def font(size: int) -> ImageFont.FreeTypeFont:
    for path in (r"C:\Windows\Fonts\segoeui.ttf",
                 r"C:\Windows\Fonts\arial.ttf"):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def make_star(name: str, hex_value: str, source_name: str) -> tuple[Image.Image, dict]:
    src = SOURCE / f"star_{source_name}.png"
    image = Image.open(src).convert("RGBA")
    pixels = np.asarray(image, dtype=np.float64) / 255.0
    rgb = pixels[:, :, :3]
    alpha = pixels[:, :, 3]

    linear = srgb_to_linear(rgb)
    luminance = (0.2126 * linear[:, :, 0]
                 + 0.7152 * linear[:, :, 1]
                 + 0.0722 * linear[:, :, 2])
    body = alpha >= 0.5
    reference = float(np.median(luminance[body]))
    base = srgb_to_linear(hex_rgb(hex_value))
    ratio = luminance / max(reference, 1e-9)

    # Keep the broad paper highlight instead of flattening every facet to the
    # exact base colour.  The median body pixel remains the official value.
    high = float(np.percentile(luminance[body], 86))
    peak = float(np.percentile(luminance[body], 99.7))
    specular = np.clip((luminance - high) / max(peak - high, 1e-6), 0.0, 1.0)
    result = base[None, None, :] * ratio[:, :, None]
    result += 0.085 * specular[:, :, None]
    result = linear_to_srgb(np.clip(result, 0.0, 1.0))

    # Shadow/contact pixels are neutral in the source; do not tint them.
    result = np.where((alpha < 0.35)[:, :, None], rgb, result)
    out = Image.fromarray(
        (np.dstack([result, alpha]) * 255.0).round().astype(np.uint8),
        "RGBA")
    out_path = OUTPUT / f"plain_{name}.png"
    out.save(out_path, optimize=True)

    measured = np.median(
        np.asarray(out, dtype=np.uint8)[:, :, :3][body], axis=0).astype(int).tolist()
    expected = (hex_rgb(hex_value) * 255.0).round().astype(int).tolist()
    if measured != expected:
        raise RuntimeError(f"{name}: median {measured} != {expected}")

    return out, {
        "color": name,
        "base_hex": hex_value,
        "output": f"qml/components/ac/assets/plain_{name}.png",
        "source": f"tools/ac-star/art/final/star_{source_name}.png",
        "median_body_rgb": measured,
        "bbox": list(out.getbbox()),
    }


def white_preview(star: Image.Image, size: int) -> Image.Image:
    canvas = Image.new("RGBA", (size, size), "white")
    canvas.alpha_composite(star.resize((size, size), Image.Resampling.LANCZOS))
    return canvas.convert("RGB")


def write_comparison(stars: dict[str, Image.Image]) -> None:
    label = font(22)
    small = font(16)
    row_h = 250
    sheet = Image.new("RGB", (1150, 50 + row_h * 9), "white")
    draw = ImageDraw.Draw(sheet)
    draw.text((20, 12), "Old plain star / new official-colour plain star / "
                        "official Luogu HEX", fill="black", font=label)
    for i, (name, hex_value, source_name) in enumerate(COLORS):
        y = 50 + i * row_h
        draw.text((20, y + 12), name, fill="black", font=label)
        draw.text((20, y + 44), hex_value, fill="#444444", font=small)
        draw.rectangle([120, y + 18, 260, y + 168], fill=hex_value,
                       outline="#888888")
        old = Image.open(SOURCE / f"star_{source_name}.png").convert("RGBA")
        sheet.paste(white_preview(old, 200), (300, y + 8))
        sheet.paste(white_preview(stars[name], 200), (550, y + 8))
        sheet.paste(white_preview(stars[name], 200), (800, y + 8))
        draw.text((300, y + 214), "OLD", fill="#666666", font=small)
        draw.text((550, y + 214), "NEW", fill="#666666", font=small)
        draw.text((800, y + 214), "NEW 200px", fill="#666666", font=small)
    sheet.save(SCREENSHOTS / "plain_stars_comparison.png", optimize=True)

    # 3x3 white-background contact sheet at the actual overlay display size.
    tile = 360
    grid = Image.new("RGB", (tile * 3, tile * 3), "white")
    grid_draw = ImageDraw.Draw(grid)
    for i, (name, hex_value, _) in enumerate(COLORS):
        x = (i % 3) * tile
        y = (i // 3) * tile
        grid.paste(white_preview(stars[name], 300), (x + 30, y + 25))
        grid_draw.text((x + 20, y + 325), f"{name}  {hex_value}",
                       fill="#333333", font=small)
    grid.save(SCREENSHOTS / "plain_stars_nine.png", optimize=True)


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    SCREENSHOTS.mkdir(parents=True, exist_ok=True)
    stars = {}
    manifest = []
    for name, hex_value, source_name in COLORS:
        star, record = make_star(name, hex_value, source_name)
        stars[name] = star
        manifest.append(record)
        print(f"{name:6} {hex_value}  median={record['median_body_rgb']}")
    write_comparison(stars)
    (PROJECT / "tools" / "ac-star" / "art" / "plain_stars_manifest.json").write_text(
        json.dumps({
            "source_date": "2026-11-13",
            "colors_source": "https://www.luogu.com.cn/problem/list",
            "stars": manifest,
        }, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8")
    print("wrote", OUTPUT)
    print("wrote", SCREENSHOTS / "plain_stars_comparison.png")
    print("wrote", SCREENSHOTS / "plain_stars_nine.png")


if __name__ == "__main__":
    main()
