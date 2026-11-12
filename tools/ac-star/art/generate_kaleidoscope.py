"""Deterministic high-density kaleidoscope lucky-star skin generator (art lab).

This script is the offline art/QA generator.  It composites a generated pattern
with the neutral Blender star light map, then adds the same soft screen-space
shadow used by the runtime assets.
"""
import colorsys
import hashlib
import math
import os
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
NEUTRAL = os.path.join(HERE, "neutral", "neutral_star.png")
OUT = os.path.join(HERE, "skins")
os.makedirs(OUT, exist_ok=True)

BASE = [
    ("gray", "#8C8C8C"), ("red", "#E74C3C"), ("orange", "#F39C12"),
    ("yellow", "#F1C40F"), ("green", "#2ECC71"), ("teal", "#1ABC9C"),
    ("blue", "#3498DB"), ("purple", "#9B59B6"), ("black", "#2C3E50"),
]
FAMILIES = ["kaleidoscope", "brocade", "mosaic", "arabesque", "damask"]
SIZE = 1024


def hex_rgb(value):
    value = value.lstrip("#")
    return tuple(int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def palette_for(hex_color, family):
    r, g, b = hex_rgb(hex_color)
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    # Keep the base color dominant; contrast is deliberately modest.
    light = colorsys.hls_to_rgb(h, min(0.92, l + 0.22), min(1, s + 0.04))
    pale = colorsys.hls_to_rgb(h, min(0.96, l + 0.36), max(0.12, s * 0.55))
    dark = colorsys.hls_to_rgb(h, max(0.08, l - 0.25), min(1, s + 0.02))
    accent = colorsys.hls_to_rgb((h + 0.72) % 1.0, min(0.72, l + 0.04),
                                 max(0.20, s * 0.55))
    if family == "damask":
        light = colorsys.hls_to_rgb(h, min(0.9, l + 0.12), max(0.1, s * 0.7))
        pale = colorsys.hls_to_rgb(h, min(0.94, l + 0.2), max(0.1, s * 0.5))
        accent = colorsys.hls_to_rgb(h, min(0.8, l + 0.08), max(0.08, s * 0.4))
    return [r, g, b], light, dark, pale, accent


def boundary_table(alpha):
    # Alpha is the neutral Blender star with a transparent background.
    h, w = alpha.shape
    cy, cx = (h - 1) / 2.0, (w - 1) / 2.0
    bins = 1440
    rho = np.zeros(bins, dtype=np.float32)
    yy, xx = np.where(alpha > 10)
    dx = xx - cx
    dy = yy - cy
    rr = np.sqrt(dx * dx + dy * dy)
    aa = np.arctan2(dy, dx)
    bi = np.floor((aa + math.pi) / (2 * math.pi) * bins).astype(np.int32)
    bi = np.clip(bi, 0, bins - 1)
    np.maximum.at(rho, bi, rr.astype(np.float32))
    # Fill empty bins from neighbors.
    for i in range(bins):
        if rho[i] < 1:
            rho[i] = rho[(i - 1) % bins] if rho[(i - 1) % bins] > 1 else rho[(i + 1) % bins]
    return rho


def color_lut(palette):
    return (np.array(palette) * 255).astype(np.uint8)


def add_band_pattern(rgb, q, theta, pal, rng, style):
    base, light, dark, pale, accent = pal
    bands = 7 + rng.randrange(4)
    phase = rng.random() * math.pi * 2
    for i in range(bands):
        lo = (i + 0.04) / bands
        hi = (i + 0.96) / bands
        mask = (q >= lo) & (q < hi)
        c = base if i % 3 else dark
        if i in (1, bands - 2) and style != "damask":
            c = light
        rgb[mask] = c
        # Double border within each band; one broad, one hairline.
        edge = (np.abs(q - lo) < 0.004) | (np.abs(q - hi) < 0.004)
        rgb[edge & mask] = pale
        inner = (np.abs(q - (lo + 0.018)) < 0.0025)
        rgb[inner & mask] = accent if style != "damask" else dark

    # Fine concentric hairline field.
    lines = np.abs(np.sin(q * math.pi * (28 + bands * 2) + phase)) < 0.06
    rgb[lines] = np.clip(rgb[lines] * 1.16, 0, 1)
    return bands


def add_motif(rgb, q, theta, qc, ac, wq, wa, color, border=None, shape="diamond"):
    dq = (q - qc) / max(wq, 1e-4)
    da = np.abs((theta - ac + math.pi) % (2 * math.pi) - math.pi) / max(wa, 1e-4)
    if shape == "diamond":
        d = np.abs(dq) + np.abs(da)
        inside = d < 1.0
        rim = (d >= 0.78) & (d < 1.0)
    elif shape == "petal":
        d = dq * dq + da * da
        inside = d < 1.0
        rim = (d >= 0.68) & (d < 1.0)
    elif shape == "triangle":
        d = np.abs(dq) + np.abs(da) * 0.82
        inside = d < 1.0
        rim = (d >= 0.82) & (d < 1.0)
    else:
        d = np.maximum(np.abs(dq), np.abs(da))
        inside = d < 1.0
        rim = (d >= 0.8) & (d < 1.0)
    rgb[inside] = color
    if border is not None:
        rgb[rim] = border


def generate(seed_text, difficulty, family, size=SIZE):
    seed = int(hashlib.sha256(seed_text.encode("utf-8")).hexdigest()[:16], 16)
    rng = random.Random(seed)
    neutral = Image.open(NEUTRAL).convert("RGBA").rotate(180, expand=False)
    if neutral.size != (size, size):
        neutral = neutral.resize((size, size), Image.LANCZOS)
    arr = np.asarray(neutral).astype(np.float32)
    alpha = arr[:, :, 3] / 255.0
    h, w = alpha.shape
    cy, cx = (h - 1) / 2.0, (w - 1) / 2.0
    yy, xx = np.mgrid[0:h, 0:w]
    dx = (xx - cx) / (w * 0.5)
    dy = (yy - cy) / (h * 0.5)
    r = np.sqrt(dx * dx + dy * dy)
    theta = np.arctan2(dy, dx)
    rho = boundary_table((alpha * 255).astype(np.uint8))
    bi = np.clip(((theta + math.pi) / (2 * math.pi) * len(rho)).astype(int), 0, len(rho) - 1)
    q = r / (rho[bi] / (w * 0.5) + 0.02)
    inside = (q < 1.0) & (alpha > 0.05)

    pal = palette_for(dict(BASE)[difficulty], family)
    rgb = np.zeros((h, w, 3), dtype=np.float32)
    rgb[:] = pal[0]
    bands = add_band_pattern(rgb, q, theta, pal, rng, family)

    # Five-fold mirrored sector coordinate.
    sector = 2 * math.pi / 5
    local = np.abs(((theta + math.pi / 2) % sector) - sector / 2)

    # Center macro motif: three genuinely different families of rosette.
    center_kind = rng.randrange(3)
    if center_kind == 0:
        petals = (np.abs(np.cos(local * 10 + rng.random() * 0.4))
                  * np.exp(-(q / 0.35) ** 2))
        rgb[petals > 0.62] = pal[1]
        rgb[(petals > 0.40) & (petals <= 0.62)] = pal[3]
    elif center_kind == 1:
        add_motif(rgb, q, theta, 0.0, 0.0, 0.24, 0.38, pal[1], pal[3], "diamond")
        add_motif(rgb, q, theta, 0.0, 0.0, 0.13, 0.20, pal[2], pal[4], "diamond")
    else:
        for k in range(10):
            a = -math.pi / 2 + k * sector / 2 + rng.random() * 0.08
            add_motif(rgb, q, theta, 0.26, a, 0.10, 0.09,
                      pal[1] if k % 2 else pal[3], pal[4], "petal")
    # Central jewel.
    add_motif(rgb, q, theta, 0.0, 0.0, 0.09, 0.13, pal[3], pal[4], "diamond")

    # Rings of nested motifs.  Each family uses a different primitive mix.
    for ring in range(2, bands + 1):
        qc = 0.10 + 0.72 * ring / bands
        n = 10 if family != "mosaic" else 12
        n += 2 * (ring % 2)
        for k in range(n):
            a = -math.pi / 2 + k * sector / (n / 5 if family == "brocade" else n)
            # Use mirrored positions; the sector is periodically repeated.
            a = -math.pi / 2 + (k + 0.5) * 2 * math.pi / n
            amp = 0.05 + 0.018 * (ring % 3)
            if family == "kaleidoscope":
                shape = "diamond" if (k + ring) % 3 else "triangle"
            elif family == "brocade":
                shape = "petal"
            elif family == "mosaic":
                shape = "diamond" if (k + ring) % 2 else "triangle"
            elif family == "arabesque":
                shape = "petal"
            else:
                shape = "diamond"
            col = pal[1] if (k + ring) % 4 == 0 else pal[0]
            if family == "damask":
                col = pal[2] if (k + ring) % 3 == 0 else pal[0]
            add_motif(rgb, q, theta, qc, a, amp, amp * 0.72,
                      col, pal[3] if family != "damask" else None, shape)
            # Micro inlay inside every third motif.
            if (k + ring) % 3 == 0:
                add_motif(rgb, q, theta, qc, a, amp * 0.36, amp * 0.26,
                          pal[3] if family != "damask" else pal[1], None, "diamond")

    # Star-point ornaments: more than simply clipped rings.
    for k in range(5):
        a = -math.pi / 2 + k * sector
        add_motif(rgb, q, theta, 0.82, a, 0.12, 0.14,
                  pal[1] if family != "damask" else pal[2], pal[3], "petal")
        for n in range(3):
            add_motif(rgb, q, theta, 0.70 + n * 0.06, a, 0.034, 0.06,
                      pal[3] if n % 2 else pal[4], None, "diamond")

    # Dense beaded ring and hairline micro ornament.
    for qc in (0.42, 0.58, 0.75, 0.9):
        for k in range(30):
            a = -math.pi / 2 + k * 2 * math.pi / 30
            add_motif(rgb, q, theta, qc, a, 0.012, 0.020,
                      pal[3] if k % 3 == 0 else pal[1], None, "diamond")
    fine = np.abs(np.sin(local * (48 + rng.randrange(20)) + q * 40)) < 0.08
    rgb[fine] = np.clip(rgb[fine] * 0.82 + np.array(pal[1]) * 0.18, 0, 1)

    # Paper/fabric micro-tooth, deterministic and very low amplitude.
    grain = (np.sin((xx * 0.73 + yy * 0.51) + seed % 997) * 0.5 + 0.5)
    rgb *= (0.985 + 0.03 * grain[:, :, None])

    # Lighting: the neutral Blender render provides the volume.  Do not use
    # the old colored PNG as a light map.
    light = arr[:, :, :3] / 255.0
    lum = 0.2126 * light[:, :, 0] + 0.7152 * light[:, :, 1] + 0.0722 * light[:, :, 2]
    # White material renders around 0.7-1.0; remap softly and keep highlights.
    shade = np.clip(0.48 + lum * 0.62, 0.38, 1.12)
    out_rgb = np.clip(rgb * shade[:, :, None] * 0.94 + light * 0.06, 0, 1)
    out_rgb[~inside] = 0
    out_alpha = np.where(inside, alpha * 255, 0).astype(np.uint8)

    star = Image.fromarray(np.dstack((out_rgb * 255, out_alpha)).astype(np.uint8), "RGBA")
    return with_shadow(star), {"family": family, "seed": seed, "bands": bands,
                               "center": center_kind}


def with_shadow(star):
    alpha = star.getchannel("A")
    shadow = Image.new("RGBA", star.size, (0, 0, 0, 0))
    broad = Image.new("L", star.size, 0)
    broad.paste(alpha, (18, 24))
    broad = broad.filter(ImageFilter.GaussianBlur(28))
    broad = broad.point(lambda v: int(v * 0.18))
    shadow.putalpha(broad)
    contact = Image.new("L", star.size, 0)
    contact.paste(alpha, (6, 9))
    contact = contact.filter(ImageFilter.GaussianBlur(8))
    contact = contact.point(lambda v: int(v * 0.20))
    c = Image.new("RGBA", star.size, (0, 0, 0, 0))
    c.putalpha(contact)
    out = Image.new("RGBA", star.size, (0, 0, 0, 0))
    out = Image.alpha_composite(out, shadow)
    out = Image.alpha_composite(out, c)
    out = Image.alpha_composite(out, star)
    return out


def main():
    # A fast QA set.  The full 100-red and 9x20 atlas runner is separate.
    for i in range(10):
        family = FAMILIES[i % len(FAMILIES)]
        img, meta = generate(f"KIDE_STAR_SKIN_V1|red|P{1000+i}|{family}", "red", family)
        img.save(os.path.join(OUT, f"red_{i:03d}.png"), optimize=True)
        print(i, meta)


if __name__ == "__main__":
    main()

