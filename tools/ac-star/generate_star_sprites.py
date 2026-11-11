"""Generate the KIDE AC reward star sprites and white radial light."""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "qml", "components", "ac", "assets")
COLORS = [
    ("gray", "#8C8C8C"),
    ("red", "#E74C3C"),
    ("orange", "#F39C12"),
    ("yellow", "#F1C40F"),
    ("green", "#2ECC71"),
    ("teal", "#1ABC9C"),
    ("blue", "#3498DB"),
    ("purple", "#9B59B6"),
    ("black", "#2C3E50"),
]
SS = 2
SIZE = 1024
HI = SIZE * SS


def hex_rgb(value):
    value = value.lstrip("#")
    return tuple(int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def chaikin(points, rounds=3):
    pts = list(points)
    for _ in range(rounds):
        out = []
        for i in range(len(pts)):
            a = pts[i]
            b = pts[(i + 1) % len(pts)]
            out.append((0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1]))
            out.append((0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1]))
        pts = out
    return pts


def star_points():
    cx = cy = HI / 2.0
    outer = HI * 0.37
    inner = outer * 0.50
    pts = []
    for i in range(10):
        angle = -math.pi / 2 + i * math.pi / 5
        radius = outer if i % 2 == 0 else inner
        pts.append((cx + math.cos(angle) * radius,
                    cy + math.sin(angle) * radius))
    return chaikin(pts, 3)


def make_star(name, color):
    rgb = np.array(hex_rgb(color))
    mask = Image.new("L", (HI, HI), 0)
    draw = ImageDraw.Draw(mask)
    draw.polygon(star_points(), fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(1.4 * SS))

    # Soft drop shadow on the white background.
    shadow_mask = Image.new("L", (HI, HI), 0)
    sd = ImageDraw.Draw(shadow_mask)
    sd.polygon([(x + 18 * SS, y + 24 * SS) for x, y in star_points()], fill=255)
    shadow_mask = shadow_mask.filter(ImageFilter.GaussianBlur(26 * SS))
    shadow = Image.new("RGBA", (HI, HI), (0, 0, 0, 0))
    shadow.putalpha(shadow_mask.point(lambda v: int(v * 0.20)))

    yy, xx = np.mgrid[0:HI, 0:HI]
    cx = cy = (HI - 1) / 2.0
    x = (xx - cx) / (HI * 0.37)
    y = (yy - cy) / (HI * 0.37)
    r = np.sqrt(x * x + y * y)
    h = np.sqrt(np.maximum(0.0, 1.0 - np.minimum(1.0, r) ** 2))
    n = np.sqrt(x * x + y * y + h * h) + 1e-9
    nx, ny, nz = x / n, y / n, h / n
    light = np.array([-0.42, -0.58, 0.70])
    light /= np.linalg.norm(light)
    diffuse = np.clip(nx * light[0] + ny * light[1] + nz * light[2], 0, 1)
    angle = np.arctan2(y, x)
    facet = 0.038 * np.cos(5.0 * angle) * (1.0 - np.minimum(1.0, r)) ** 1.4
    edge = -0.11 * np.clip((r - 0.78) / 0.22, 0, 1) ** 1.7
    center = 0.025 * np.exp(-(r / 0.38) ** 2)
    period = 2.0 * math.pi / 5.0
    dtheta = ((angle + math.pi / 2 + period / 2) % period) - period / 2
    crease = -0.050 * np.exp(-(dtheta / 0.095) ** 2) * (1.0 - np.minimum(1.0, r)) ** 0.7
    rim = 0.11 * np.clip(-nx * 0.4 - ny * 0.6 + 0.2, 0, 1) * (r > 0.45)
    shade = 0.70 + 0.34 * diffuse + facet + edge + center + crease + rim
    shade = np.clip(shade, 0.35, 1.25)
    pixels = np.zeros((HI, HI, 4), dtype=np.uint8)
    for c in range(3):
        pixels[:, :, c] = np.clip(rgb[c] * shade * 255.0, 0, 255).astype(np.uint8)
    pixels[:, :, 3] = np.asarray(mask)
    star = Image.fromarray(pixels, "RGBA")
    star = Image.alpha_composite(shadow, star)
    star = star.resize((SIZE, SIZE), Image.LANCZOS)
    star.save(os.path.join(OUT, f"star_{name}.png"), optimize=True)


def make_flash():
    size = 1024
    yy, xx = np.mgrid[0:size, 0:size]
    x = (xx - size / 2) / (size / 2)
    y = (yy - size / 2) / (size / 2)
    r = np.sqrt(x * x + y * y)
    alpha = np.clip(1.0 - r, 0, 1) ** 0.65
    pixels = np.zeros((size, size, 4), dtype=np.uint8)
    pixels[:, :, 0:3] = 255
    pixels[:, :, 3] = (alpha * 255).astype(np.uint8)
    Image.fromarray(pixels, "RGBA").save(
        os.path.join(OUT, "white_flash.png"), optimize=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, color in COLORS:
        make_star(name, color)
        print("star", name)
    make_flash()
    print("OUT", OUT)


if __name__ == "__main__":
    main()

