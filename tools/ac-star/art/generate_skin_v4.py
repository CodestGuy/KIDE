"""KIDE unique kaleidoscope lucky-star skin generator v4.

This is the art-lab implementation, not the runtime.  It deliberately uses a
small, explicit scene vocabulary (cells, petals, lancets, ribbons, borders)
instead of thousands of independent random strokes:

    star-normalised polar coordinates
      + hierarchical centre medallion
      + banded cloisonne cells
      + five genuinely different family grammars
      + Blender neutral-light compositing

The code is deterministic: a seed always produces the same scene.  It is meant
to be the reference implementation for the later C++ renderer.
"""
from __future__ import annotations

import argparse
import colorsys
import hashlib
import json
import math
import os
import random
import time
from dataclasses import dataclass, asdict
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
ART = HERE
NEUTRAL = HERE / "neutral" / "neutral_star.png"
BASE = {
    "gray": "#8C8C8C", "red": "#E74C3C", "orange": "#F39C12",
    "yellow": "#F1C40F", "green": "#2ECC71", "teal": "#1ABC9C",
    "blue": "#3498DB", "purple": "#9B59B6", "black": "#2C3E50",
}
FAMILIES = ("kaleidoscope", "brocade", "mosaic", "arabesque", "damask")
STYLE_VERSION = 4
PALETTE_VERSION = 4
RENDER_VERSION = 4
S = 1536                 # supersampled working canvas
FINAL = 1024             # shipped texture
C = S / 2.0
TAU = math.pi * 2.0


def rgb(value: str) -> tuple[int, int, int]:
    value = value.lstrip("#")
    return tuple(int(value[i:i + 2], 16) for i in (0, 2, 4))


def hls(h: float, l: float, s: float) -> tuple[int, int, int]:
    r, g, b = colorsys.hls_to_rgb(h % 1.0, max(0.02, min(0.98, l)),
                                  max(0.02, min(1.0, s)))
    return tuple(int(max(0, min(255, round(v * 255)))) for v in (r, g, b))


@dataclass(frozen=True)
class Palette:
    main: tuple[int, int, int]
    dark: tuple[int, int, int]
    deep: tuple[int, int, int]
    light: tuple[int, int, int]
    pale: tuple[int, int, int]
    gold: tuple[int, int, int]
    ink: tuple[int, int, int]
    paper: tuple[int, int, int]


def palette(hex_color: str, family: str) -> Palette:
    r, g, b = (v / 255.0 for v in rgb(hex_color))
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    # Keep the difficulty hue dominant.  Damask has less contrast; brocade is
    # warmer; black needs a brighter ink for its fine internal detail.
    if family == "damask":
        dark = hls(h, l - 0.18, s * 0.78)
        deep = hls(h, l - 0.27, s * 0.65)
        light = hls(h, l + 0.13, s * 0.64)
    elif family == "brocade":
        dark = hls(h, l - 0.21, s * 0.92)
        deep = hls(h, l - 0.32, s * 0.82)
        light = hls(h, l + 0.14, s * 0.88)
    else:
        dark = hls(h, l - 0.20, s * 0.98)
        deep = hls(h, l - 0.32, s * 0.88)
        light = hls(h, l + 0.13, s * 0.92)
    pale = hls(h, l + 0.27, max(0.08, s * 0.35))
    gold = (244, 205, 125)
    if family == "damask":
        gold = hls(h, l + 0.12, s * 0.28)
    if hex_color == BASE["black"]:
        # Blue-black is too close to the dark value; lift internal outlines.
        light = hls(h, l + 0.24, s * 0.72)
        pale = hls(h, l + 0.38, s * 0.35)
        gold = (214, 176, 104)
    ink = (34, 24, 27) if family != "damask" else hls(h, l - 0.32, s * 0.8)
    paper = (255, 247, 232)
    return Palette(rgb(hex_color), dark, deep, light, pale, gold, ink, paper)


def load_neutral() -> tuple[Image.Image, np.ndarray, np.ndarray]:
    image = Image.open(NEUTRAL).convert("RGBA").rotate(180).resize(
        (S, S), Image.Resampling.LANCZOS)
    alpha = np.asarray(image.getchannel("A")).astype(np.float32) / 255.0
    arr = np.asarray(image).astype(np.float32)
    luminance = (0.2126 * arr[:, :, 0] + 0.7152 * arr[:, :, 1]
                 + 0.0722 * arr[:, :, 2]) / 255.0
    return image, alpha, luminance


def boundary_table(mask: Image.Image, samples: int = 1440) -> np.ndarray:
    """Actual star silhouette radius at each angle, measured from centroid."""
    arr = np.asarray(mask)
    out = np.zeros(samples, dtype=np.float32)
    for i in range(samples):
        angle = -math.pi + (i + 0.5) * TAU / samples
        dx, dy = math.cos(angle), math.sin(angle)
        last = 1.0
        for r in range(1, int(C) + 2):
            x = int(C + dx * r)
            y = int(C + dy * r)
            if not (0 <= x < S and 0 <= y < S) or arr[y, x] <= 8:
                break
            last = float(r)
        out[i] = last
    return out


class StarPainter:
    def __init__(self, palette_: Palette, seed: int, family: str,
                 rho: np.ndarray, alpha: np.ndarray):
        self.pal = palette_
        self.rnd = random.Random(seed)
        self.seed = seed
        self.family = family
        self.variant = self.rnd.randrange(5)
        self.phase = self.rnd.uniform(-0.5, 0.5) * TAU / 20.0
        self.rho = rho
        self.alpha = alpha
        self.img = Image.new("RGB", (S, S), palette_.main)
        self.draw = ImageDraw.Draw(self.img, "RGBA")
        self.center = (C, C)

    def pick(self, k: int, ri: int, options):
        """Stable per-cell choice, shared by all five rotations."""
        raw = hashlib.blake2s(
            f"{self.seed}:{k}:{ri}".encode("ascii"), digest_size=4).digest()
        return options[int.from_bytes(raw, "little") % len(options)]

    # ----- geometry -----------------------------------------------------
    def radius(self, angle: float) -> float:
        n = len(self.rho)
        pos = ((angle + math.pi) % TAU) / TAU * n
        i = int(pos) % n
        j = (i + 1) % n
        t = pos - math.floor(pos)
        return float(self.rho[i] * (1.0 - t) + self.rho[j] * t)

    def p(self, angle: float, u: float) -> tuple[float, float]:
        r = self.radius(angle) * u
        return C + math.cos(angle) * r, C + math.sin(angle) * r

    def cells(self, rings, fill_seq, outline, width=3, nested=True,
              split=False, seed_shift=0):
        """Banded cloisonne cells.  Rings are (u0,u1,count) tuples."""
        for ri, (u0, u1, count) in enumerate(rings):
            offset = self.phase + (ri % 2) * math.pi / count
            for k in range(count):
                a0 = -math.pi / 2 + k * TAU / count + offset
                a1 = a0 + TAU / count
                fill = fill_seq[(k + ri + seed_shift + self.variant) % len(fill_seq)]
                self.cell(a0, a1, u0, u1, fill, outline, width)
                if nested and (k + ri + self.variant) % 3 != 0:
                    da = (a1 - a0) * 0.18
                    du = (u1 - u0) * 0.16
                    inner = self.pal.deep if (k + ri) % 4 else self.pal.dark
                    self.cell(a0 + da, a1 - da, u0 + du, u1 - du,
                              inner, self.pal.gold, max(1, width - 1),
                              steps=8)
                    mid_a = (a0 + a1) / 2
                    mid_u = (u0 + u1) / 2
                    if (k + ri + self.variant) % 2 == 0:
                        self.diamond(mid_a, mid_u,
                                     (u1 - u0) * self.radius(mid_a) * 0.19,
                                     TAU / count * self.radius(mid_a) * 0.13,
                                     self.pal.main if (k + ri) % 3
                                     else self.pal.light,
                                     self.pal.gold, 2)
                if split and (k + ri + self.variant) % 2 == 0:
                    self.split_cell(a0, a1, u0, u1, k + ri)

    def cell(self, a0, a1, u0, u1, fill, outline=None, width=0, steps=14):
        pts = []
        for i in range(steps + 1):
            a = a0 + (a1 - a0) * i / steps
            pts.append(self.p(a, u1))
        for i in range(steps + 1):
            a = a1 + (a0 - a1) * i / steps
            pts.append(self.p(a, u0))
        self.draw.polygon(pts, fill=(*fill, 255),
                          outline=(*outline, 255) if outline else None,
                          width=max(1, width))

    def shard_rings(self, rings, regular=False):
        for ri, (u0, u1, count) in enumerate(rings):
            offset = self.phase + (ri % 2) * math.pi / count
            for k in range(count):
                a0 = -math.pi / 2 + k * TAU / count + offset
                a1 = a0 + TAU / count
                self.shard_cell(a0, a1, u0, u1, k, ri, regular=regular)

    def split_cell(self, a0, a1, u0, u1, k):
        """A clean diagonal division; used by the mosaic family."""
        if (k % 3) == 0:
            p0, p1 = self.p(a0, u1), self.p(a1, u0)
        else:
            p0, p1 = self.p(a1, u1), self.p(a0, u0)
        self.draw.line([p0, p1], fill=(*self.pal.deep, 255),
                       width=max(2, int(S * 0.0025)))
        mid = self.p((a0 + a1) / 2, (u0 + u1) / 2)
        r = max(3, int(S * 0.004))
        self.draw.ellipse((mid[0] - r, mid[1] - r, mid[0] + r, mid[1] + r),
                          fill=(*self.pal.gold, 255))

    def shard_cell(self, a0, a1, u0, u1, k, ri, regular=False):
        """Four stained-glass facets sharing one cell boundary.

        The shared vertices are deliberate: the gold grout is the structure of
        a kaleidoscope, not a random collection of strokes.  A deterministic
        offset moves the inner vertex so adjacent seeds do not look stamped.
        """
        j1 = ((k * 37 + ri * 17 + self.variant * 13) % 101) / 100.0
        j2 = ((k * 53 + ri * 29 + self.variant * 7) % 97) / 96.0
        am = (a0 + a1) / 2
        um = (u0 + u1) / 2
        if not regular:
            am += (j1 - 0.5) * (a1 - a0) * 0.22
            um += (j2 - 0.5) * (u1 - u0) * 0.20
        c00 = self.p(a0, u0)
        c10 = self.p(a1, u0)
        c11 = self.p(a1, u1)
        c01 = self.p(a0, u1)
        m = self.p(am, um)
        # Alternate saturated red, deep shadow and a limited light facet.  At
        # 350 px the value contrast, not the number of lines, carries the
        # kaleidoscope read.
        tones = [self.pal.main, self.pal.dark,
                 self.pal.light, self.pal.main]
        shift = self.pick(k, ri, (0, 1, 2, 3))
        tones = tones[shift:] + tones[:shift]
        if self.pick(k + 7, ri + 3, (0, 1)) == 0:
            tones[1] = self.pal.deep
        for i, tri in enumerate(((c00, c10, m), (c10, c11, m),
                                 (c11, c01, m), (c01, c00, m))):
            self.draw.polygon(tri, fill=(*tones[i], 255))
        # A single lead line around the cell, and muted internal leads.  The
        # earlier all-gold triangle mesh read as wire netting at 350 px.
        self.draw.line([c00, c10, c11, c01, c00], fill=(*self.pal.gold, 255),
                       width=2, joint="curve")
        for corner in (c00, c10, c11, c01):
            self.draw.line([m, corner], fill=(*self.pal.ink, 120), width=1)
        if self.pick(k + 11, ri, (0, 1, 2, 3, 4, 5)) == 0:
            r = max(3, int(S * 0.004))
            self.draw.ellipse((m[0] - r, m[1] - r, m[0] + r, m[1] + r),
                              fill=(*self.pal.pale, 255))

    def petal(self, axis, u0, u1, half_angle, fill, outline, width=3,
              steps=22):
        pts = []
        for i in range(steps + 1):
            t = i / steps
            a = axis + half_angle * math.sin(math.pi * t)
            pts.append(self.p(a, u0 + (u1 - u0) * t))
        for i in range(steps, -1, -1):
            t = i / steps
            a = axis - half_angle * math.sin(math.pi * t)
            pts.append(self.p(a, u0 + (u1 - u0) * t))
        self.draw.polygon(pts, fill=(*fill, 255),
                          outline=(*outline, 255),
                          width=max(1, width))

    def diamond(self, axis, u, radial_size, tangent_size, fill, outline=None,
                width=2):
        cx, cy = self.p(axis, u)
        ca, sa = math.cos(axis), math.sin(axis)
        pts = [(cx + ca * radial_size, cy + sa * radial_size),
               (cx - sa * tangent_size, cy + ca * tangent_size),
               (cx - ca * radial_size, cy - sa * radial_size),
               (cx + sa * tangent_size, cy - ca * tangent_size)]
        self.draw.polygon(pts, fill=(*fill, 255),
                          outline=(*outline, 255) if outline else None,
                          width=max(1, width))

    def dot(self, axis, u, radius, color):
        x, y = self.p(axis, u)
        self.draw.ellipse((x - radius, y - radius, x + radius, y + radius),
                          fill=(*color, 255))

    def ring(self, u, color, width=3, steps=720, dash=False):
        pts = []
        for i in range(steps + 1):
            a = -math.pi + i * TAU / steps
            pts.append(self.p(a, u))
        if not dash:
            self.draw.line(pts, fill=(*color, 255), width=max(1, width),
                           joint="curve")
        else:
            for i in range(0, steps, 8):
                self.draw.line(pts[i:i + 5], fill=(*color, 255),
                               width=max(1, width), joint="curve")

    def radial_line(self, axis, u0, u1, color, width=3):
        self.draw.line([self.p(axis, u0), self.p(axis, u1)],
                       fill=(*color, 255), width=max(1, width))

    def ribbon(self, axis, u0, u1, swing, color, width=3, phase=0.0,
               steps=48):
        pts = []
        for i in range(steps + 1):
            t = i / steps
            u = u0 + (u1 - u0) * t
            a = axis + swing * math.sin(t * math.pi * 2.0 + phase)
            pts.append(self.p(a, u))
        self.draw.line(pts, fill=(*color, 255), width=max(1, width),
                       joint="curve")

    def tip_lancet(self, axis, pal: Palette, light_fill=False):
        # Five long, pointed arm ornaments.  Width is in radians and stays
        # inside the star because all points use the real boundary table.
        # The seed changes the number of nested lancets and the side feathers.
        u0 = 0.53 + self.variant * 0.008
        width = 0.145 + self.variant * 0.006
        self.petal(axis, u0, 0.955, width,
                   pal.dark if not light_fill else pal.main,
                   pal.gold, 4)
        self.petal(axis, u0 + 0.045, 0.915, width * 0.60, pal.main, pal.gold, 2)
        self.petal(axis, 0.66 + self.variant * 0.01, 0.885,
                   width * 0.30, pal.deep, pal.pale, 2)
        # A small jewel, not a broad pale petal.
        self.diamond(axis, 0.73 + self.variant * 0.012, C * 0.026,
                     C * 0.012, pal.gold, pal.ink, 2)
        for side in (-1, 1):
            self.petal(axis + side * (0.105 + self.variant * 0.010),
                       0.66, 0.86, 0.030, pal.deep, pal.gold, 2)
            self.dot(axis + side * 0.135, 0.80, C * 0.0045, pal.pale)
        self.dot(axis, 0.935, C * 0.007, pal.pale)

    def border(self, pal: Palette, dots=True):
        self.ring(0.905, pal.deep, 7)
        self.ring(0.927, pal.gold, 2)
        self.ring(0.953, pal.pale, 3)
        self.ring(0.972, pal.gold, 1)
        if dots:
            for k in range(72):
                a = -math.pi + k * TAU / 72
                self.dot(a, 0.946, C * (0.0045 if k % 2 else 0.006),
                         pal.gold if k % 2 else pal.pale)

    # ----- five composition grammars ------------------------------------
    def kaleidoscope(self):
        p = self.pal
        if self.variant in (0, 3):
            rings = [(0.315, 0.415, 10), (0.415, 0.525, 10),
                     (0.525, 0.640, 20), (0.640, 0.750, 20),
                     (0.750, 0.845, 10), (0.845, 0.900, 20)]
        elif self.variant in (1, 4):
            rings = [(0.315, 0.440, 10), (0.440, 0.575, 10),
                     (0.575, 0.710, 20), (0.710, 0.820, 10),
                     (0.820, 0.900, 20)]
        else:
            rings = [(0.315, 0.395, 10), (0.395, 0.485, 20),
                     (0.485, 0.575, 20), (0.575, 0.665, 20),
                     (0.665, 0.755, 20), (0.755, 0.835, 10),
                     (0.835, 0.900, 20)]
        self.shard_rings(rings)
        # Five primary ribs only; the secondary spokes are quiet so the star
        # reads as jewellery rather than a wire frame.
        for k in range(5):
            a = -math.pi / 2 + k * TAU / 5
            self.radial_line(a, 0.30, 0.90, p.gold, 4)
            self.radial_line(a + math.pi / 10, 0.53, 0.86, p.deep, 2)
        # Seed-selected macro jewels at the intersection of the five arms.
        for k in range(5):
            a = -math.pi / 2 + k * TAU / 5
            self.diamond(a, 0.47 + self.variant * 0.012, C * 0.034,
                         C * 0.013, p.gold if k % 2 else p.main,
                         p.ink, 2)
        for k in range(5):
            self.tip_lancet(-math.pi / 2 + k * TAU / 5, p)
        self.center_medallion(p, petals=10)
        self.border(p)

    def brocade(self):
        p = self.pal
        # Broad woven ground bands; fewer radial divisions than kaleidoscope.
        for i, (u0, u1) in enumerate(((0.30, 0.40), (0.40, 0.52),
                                       (0.52, 0.66), (0.66, 0.80),
                                       (0.80, 0.90))):
            self.ring(u0, p.deep, 5)
            self.ring(u1, p.dark, 5)
            self.cell(-math.pi, math.pi, u0, u1,
                      p.main if i % 2 else p.dark, None, 0, steps=40)
        # Jacquard ground: thin offset arcs create a woven surface without
        # becoming the main ornament.
        for i, u in enumerate((0.345, 0.38, 0.43, 0.47, 0.55, 0.60,
                               0.69, 0.74, 0.83, 0.87)):
            self.ring(u, p.deep if i % 3 else p.light, 1, steps=480)
        # Continuous 10-lobed vine, with paired leaves.
        for k in range(10):
            axis = -math.pi / 2 + k * TAU / 10
            self.ribbon(axis, 0.34, 0.88, 0.085 + self.variant * 0.008,
                        p.gold, 5, phase=k * 0.35 + self.phase)
            self.ribbon(axis + 0.10, 0.38, 0.84, 0.055, p.light, 3,
                        phase=k * 0.35 + 1.0)
            self.ribbon(axis - 0.055, 0.42, 0.80, 0.070, p.deep, 2,
                        phase=k * 0.35 - 0.7)
            for j, u in enumerate((0.44, 0.56, 0.68, 0.80)):
                side = -1 if j % 2 else 1
                self.petal(axis + side * 0.075, u - 0.018, u + 0.060,
                           0.060, p.main if j % 2 else p.deep,
                           p.gold, 3)
                self.petal(axis + side * 0.075, u + 0.005, u + 0.042,
                           0.025, p.light, p.main, 2)
        # A fine woven diaper between the large motifs.  It is deliberately
        # quieter than the vines, but gives the surface the density of cloth.
        for k in range(20):
            axis = -math.pi / 2 + k * TAU / 20 + self.phase
            for u in (0.36, 0.48, 0.60, 0.72, 0.84):
                self.diamond(axis, u, C * 0.014, C * 0.008,
                             p.deep if (k + int(u * 100)) % 3 else p.light,
                             p.gold, 1)
        # Large lotus at two radii; smaller buds fill the fabric between.  The
        # number and offset are seed-selected so five red samples are not
        # five copies of one stamp.
        lotus = 5 if self.variant in (1, 3) else 10
        for u, size, fill in ((0.48, 0.10, p.dark),
                              (0.70, 0.10, p.main),
                              (0.86, 0.07, p.dark)):
            for k in range(lotus):
                axis = -math.pi / 2 + k * TAU / lotus + math.pi / lotus
                self.petal(axis, u - size, u + size, 0.095, fill, p.gold, 3)
                self.petal(axis, u - size * 0.50, u + size * 0.62,
                           0.038, p.light if u > 0.6 else p.deep, p.main, 2)
        for k in range(5):
            self.tip_lancet(-math.pi / 2 + k * TAU / 5, p, light_fill=True)
        self.center_medallion(p, petals=10, lotus=True)
        # Woven border: alternating blocks and stitched dots.
        for k in range(20):
            a0 = -math.pi + k * TAU / 20
            a1 = a0 + TAU / 20
            self.cell(a0, a1, 0.915, 0.965,
                      p.gold if k % 2 else p.deep, p.ink, 2, steps=8)
        self.border(p, dots=True)

    def mosaic(self):
        p = self.pal
        # A regular tessellation: the internal vertex is exactly at the cell
        # centre, unlike the jittered kaleidoscope facets.
        if self.variant in (0, 2):
            rings = [(0.305, 0.395, 10), (0.395, 0.495, 20),
                     (0.495, 0.600, 20), (0.600, 0.715, 20),
                     (0.715, 0.825, 30), (0.825, 0.905, 30)]
        elif self.variant in (1, 4):
            rings = [(0.305, 0.420, 10), (0.420, 0.550, 20),
                     (0.550, 0.690, 20), (0.690, 0.810, 20),
                     (0.810, 0.900, 30)]
        else:
            rings = [(0.305, 0.385, 20), (0.385, 0.475, 20),
                     (0.475, 0.565, 30), (0.565, 0.665, 20),
                     (0.665, 0.765, 30), (0.765, 0.850, 30),
                     (0.850, 0.905, 30)]
        self.shard_rings(rings, regular=True)
        # Clean faceted decagon centre with a gold crown.
        for k in range(10):
            a0 = -math.pi / 2 + k * TAU / 10
            a1 = a0 + TAU / 10
            self.cell(a0, a1, 0.08, 0.285,
                      p.dark if k % 2 else p.main, p.gold, 4)
            self.cell(a0 + 0.04, a1 - 0.04, 0.12, 0.24,
                      p.main if k % 3 else p.deep, p.gold, 2)
        for k in range(5):
            a = -math.pi / 2 + k * TAU / 5
            self.diamond(a, 0.58, C * 0.040, C * 0.018,
                         p.light if k % 2 else p.main, p.gold, 3)
            self.diamond(a, 0.78, C * 0.028, C * 0.013,
                         p.main, p.pale, 2)
        self.border(p, dots=False)
        for k in range(40):
            a = -math.pi + k * TAU / 40
            self.dot(a, 0.948, C * 0.006, p.gold)

    def arabesque(self):
        p = self.pal
        # Dark ground, continuous ribbons and a quiet counter-lattice.
        self.cell(-math.pi, math.pi, 0.02, 0.99, p.deep, None, 0, steps=48)
        for k in range(20):
            axis = -math.pi / 2 + k * TAU / 20
            self.ribbon(axis, 0.22, 0.90, 0.035, p.main, 2,
                        phase=self.phase + k * 0.2)
            self.ribbon(axis + 0.04, 0.34, 0.86, 0.020, p.light, 1,
                        phase=self.phase - k * 0.2)
        for k in range(10):
            axis = -math.pi / 2 + k * TAU / 10
            self.ribbon(axis, 0.18, 0.94, 0.115, p.main, 9, phase=0.2)
            self.ribbon(axis, 0.18, 0.93, 0.080, p.gold, 3, phase=0.2)
            self.ribbon(axis + 0.075, 0.25, 0.88, 0.155, p.light, 3,
                        phase=1.1)
            self.ribbon(axis - 0.060, 0.30, 0.82, 0.140, p.dark, 5,
                        phase=-0.4)
            for t, side in ((0.30, -1), (0.46, 1), (0.62, -1),
                            (0.76, 1), (0.88, -1)):
                u = 0.18 + 0.74 * t
                aa = axis + 0.11 * math.sin(t * math.pi * 2 + 0.2)
                self.petal(aa + side * 0.085, u - 0.025, u + 0.080,
                           0.048, p.main if side > 0 else p.deep,
                           p.gold, 3)
                self.petal(aa + side * 0.085, u + 0.002, u + 0.050,
                           0.020, p.light, p.main, 1)
                self.dot(aa + side * 0.12, u + 0.035, C * 0.005, p.pale)
        for k in range(5):
            self.tip_lancet(-math.pi / 2 + k * TAU / 5, p)
        # A small, restrained flower knot at the centre.
        self.center_medallion(p, petals=10, lace=True)
        self.ring(0.93, p.gold, 3, dash=True)
        self.ring(0.965, p.pale, 2)
        for k in range(48):
            a = -math.pi + k * TAU / 48
            self.dot(a, 0.945, C * 0.004, p.light)

    def damask(self):
        p = self.pal
        # Tone-on-tone silk ground; a darker base is essential, otherwise the
        # low-contrast leaves disappear at 350 px.
        self.cell(-math.pi, math.pi, 0.02, 0.99, p.dark, None, 0, steps=48)
        # Five large acanthus palmettes give the eye a clear outer structure.
        for k in range(5):
            axis = -math.pi / 2 + k * TAU / 5
            for side in (-0.085, -0.030, 0.030, 0.085):
                self.petal(axis + side, 0.40, 0.90, 0.055,
                           p.main if abs(side) < 0.05 else p.deep,
                           p.light, 2)
                self.petal(axis + side, 0.45, 0.82, 0.020,
                           p.light, p.main, 1)
        # Tone-on-tone floral medallion and five acanthus leaves.
        for k in range(10):
            axis = -math.pi / 2 + k * TAU / 10
            self.petal(axis, 0.24, 0.88, 0.145, p.dark if k % 2 else p.main,
                       p.light, 2)
            self.petal(axis, 0.30, 0.80, 0.070, p.main, p.light, 1)
            for j, u in enumerate((0.40, 0.55, 0.70)):
                self.petal(axis + (0.06 if j % 2 else -0.06), u - 0.03,
                           u + 0.11, 0.040, p.light if j % 2 else p.dark,
                           p.main, 1)
        for k in range(20):
            axis = -math.pi / 2 + k * TAU / 20 + self.phase
            self.petal(axis, 0.52, 0.86, 0.032,
                       p.dark if k % 2 else p.light, p.main, 1)
            self.petal(axis + 0.035, 0.58, 0.90, 0.018,
                       p.light if k % 3 else p.dark, p.dark, 1)
        for k in range(10):
            axis = -math.pi / 2 + k * TAU / 10
            self.petal(axis, 0.10, 0.30, 0.125, p.dark if k % 2 else p.main,
                       p.light, 2)
            self.petal(axis, 0.14, 0.25, 0.052, p.light, p.main, 1)
        self.center_medallion(p, petals=10, quiet=True)
        # Woven / jacquard texture: low-contrast offset star rings and dots.
        for i, u in enumerate((0.34, 0.42, 0.50, 0.58, 0.66, 0.74, 0.82,
                               0.88)):
            self.ring(u, p.dark if i % 2 else p.light, 1, steps=720)
        for k in range(80):
            a = -math.pi + k * TAU / 80
            self.dot(a, 0.46 + 0.42 * ((k * 37) % 100) / 100.0,
                     C * 0.0035, p.light)
        self.ring(0.925, p.light, 2)
        self.ring(0.962, p.dark, 3)
        for k in range(60):
            a = -math.pi + k * TAU / 60
            self.dot(a, 0.947, C * 0.0045, p.light)

    def center_medallion(self, p: Palette, petals=10, lotus=False,
                         lace=False, quiet=False):
        """One dominant, hierarchical centre.  No other motif may enter this
        radius; all external bands start at 0.30."""
        # Outer halo defines the protected zone.
        self.cell(-math.pi, math.pi, 0.238, 0.298, p.dark, p.gold, 4,
                  steps=64)
        for k in range(petals):
            axis = -math.pi / 2 + k * TAU / petals
            fill = self.pick(k, 91, (p.main, p.main, p.dark,
                                     p.light if not quiet else p.main))
            self.petal(axis, 0.070, 0.252, 0.088, fill,
                       p.light if quiet else p.gold,
                       2 if quiet else 3)
            self.petal(axis, 0.105, 0.215, 0.040,
                       p.light if not quiet else p.dark, p.main, 2)
        # Inner geometry: a 10-point jewel plus a small flower heart.
        for k in range(10):
            axis = -math.pi / 2 + k * TAU / 10
            self.diamond(axis, 0.105, C * 0.026, C * 0.011,
                         p.gold if not quiet else p.light, p.ink, 2)
        for k in range(5):
            axis = -math.pi / 2 + k * TAU / 5
            self.petal(axis, 0.020, 0.095, 0.060,
                       p.light if not quiet else p.main, p.gold, 2)
        r = C * (0.020 + 0.003 * self.variant)
        self.draw.ellipse((C - r, C - r, C + r, C + r),
                          fill=(*p.gold, 255), outline=(*p.ink, 255),
                          width=3)
        if lotus:
            for k in range(10):
                axis = -math.pi / 2 + k * TAU / 10
                self.dot(axis, 0.20, C * 0.007, p.gold)
        if lace:
            for k in range(20):
                axis = -math.pi / 2 + k * TAU / 20
                self.dot(axis, 0.275, C * 0.0045, p.pale)

    def render(self, neutral_lum: np.ndarray, mask: np.ndarray) -> Image.Image:
        # Clip to the real Blender silhouette, then apply neutral luminance as
        # surface shading.  The design is albedo; the neutral map is light.
        arr = np.asarray(self.img).astype(np.float32)
        a = mask[:, :, None]
        lum = neutral_lum[:, :, None]
        # The neutral map is a light/dark pass, not a white paint layer.  Keep
        # the upper range near 1.0 so the difficulty red does not turn coral.
        shade = 0.58 + 0.42 * lum
        out = arr * shade
        spec = np.clip((lum - 0.88) / 0.12, 0.0, 1.0) * 0.09
        warm = np.array([1.0, 0.97, 0.90], dtype=np.float32)[None, None, :]
        out = out * (1.0 - spec) + (255.0 * warm) * spec
        out = np.clip(out, 0, 255).astype(np.uint8)
        rgba = np.dstack([out, (mask * 255).astype(np.uint8)])
        img = Image.fromarray(rgba, "RGBA").resize((FINAL, FINAL),
                                                   Image.Resampling.LANCZOS)
        return with_shadow(img)


def with_shadow(star: Image.Image) -> Image.Image:
    alpha = star.getchannel("A")
    broad = Image.new("L", star.size, 0)
    broad.paste(alpha, (18, 24))
    broad = broad.filter(ImageFilter.GaussianBlur(18)).point(
        lambda v: int(v * 0.17))
    sh = Image.new("RGBA", star.size, (0, 0, 0, 0))
    sh.putalpha(broad)
    contact = Image.new("L", star.size, 0)
    contact.paste(alpha, (5, 8))
    contact = contact.filter(ImageFilter.GaussianBlur(5)).point(
        lambda v: int(v * 0.12))
    c = Image.new("RGBA", star.size, (0, 0, 0, 0))
    c.putalpha(contact)
    out = Image.alpha_composite(Image.new("RGBA", star.size, (0, 0, 0, 0)), sh)
    out = Image.alpha_composite(out, c)
    return Image.alpha_composite(out, star)


def make_image(seed_text: str, difficulty: str, family: str,
               neutral: Image.Image, mask: np.ndarray,
               lum: np.ndarray, rho: np.ndarray) -> tuple[Image.Image, dict]:
    digest = hashlib.sha256(seed_text.encode("utf-8")).hexdigest()
    seed = int(digest[:16], 16)
    pal = palette(BASE[difficulty], family)
    painter = StarPainter(pal, seed, family, rho, mask)
    getattr(painter, family)()
    img = painter.render(lum, mask)
    return img, {"seed": digest, "family": family,
                 "difficulty": difficulty, "palette": asdict(pal)}


def seed_text(account: str, oj: str, problem: str, family: str,
              difficulty: str) -> str:
    # Canonical, versioned, delimiter-safe identity.  The runtime C++ module
    # must use exactly the same field order and version marker.
    fields = ["KIDE-AC-SKIN", "v4", "skin", "4", "palette", "4",
              "render", "4", account, oj, problem, family, difficulty]
    return "|".join(f"{len(v.encode('utf-8'))}:{v}" for v in fields)


def contact_sheet(images: list[tuple[str, Image.Image]], out: Path,
                  size=350, cols=5):
    rows = math.ceil(len(images) / cols)
    pad = 24
    label_h = 38
    width = cols * (size + pad) + pad
    height = rows * (size + pad + label_h) + pad
    sheet = Image.new("RGB", (width, height), "#171B22")
    d = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("C:/Windows/Fonts/segoeui.ttf", 18)
    except Exception:
        font = ImageFont.load_default()
    for i, (name, image) in enumerate(images):
        x = pad + (i % cols) * (size + pad)
        y = pad + (i // cols) * (size + pad + label_h)
        thumb = image.convert("RGBA").resize((size, size),
                                            Image.Resampling.LANCZOS)
        bg = Image.new("RGBA", (size, size), (255, 255, 255, 255))
        bg.alpha_composite(thumb)
        sheet.paste(bg.convert("RGB"), (x, y))
        d.text((x, y + size + 8), name, fill="#E6EAF0", font=font)
    sheet.save(out, optimize=True)
    return sheet


def metrics(image: Image.Image) -> dict:
    arr = np.asarray(image.convert("RGBA"))
    alpha = arr[:, :, 3] > 16
    rgbv = arr[:, :, :3].astype(np.float32)
    count = max(1, int(alpha.sum()))
    lum = (0.2126 * rgbv[:, :, 0] + 0.7152 * rgbv[:, :, 1]
           + 0.0722 * rgbv[:, :, 2])
    sat = rgbv.max(axis=2) - rgbv.min(axis=2)
    pale = alpha & (lum > 190) & (sat < 55)
    gold = alpha & (rgbv[:, :, 0] > 180) & (rgbv[:, :, 1] > 130) \
        & (rgbv[:, :, 2] < 190) & (rgbv[:, :, 0] > rgbv[:, :, 2] + 25)
    ys, xs = np.where(alpha)
    bbox = [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())]
    center = alpha[330:694, 330:694]
    center_busy = float(np.mean(np.abs(np.diff(lum[330:694, 330:694],
                                               axis=0)) > 8))
    return {
        "alphaPixels": count,
        "alphaRatio": round(count / (FINAL * FINAL), 4),
        "bbox": bbox,
        "paleRatio": round(float(pale.sum()) / count, 4),
        "goldRatio": round(float(gold.sum()) / count, 4),
        "centerEdgeRatio": round(center_busy, 4),
        "meanLum": round(float(lum[alpha].mean()), 1),
    }


def load_seed_set(path: Path) -> list[dict]:
    data = json.loads(path.read_text(encoding="utf-8"))
    return data["seeds"]


def generate_one(item: dict, neutral, mask, lum, rho, out_dir: Path):
    text = seed_text(item["account"], item["oj"], item["problem"],
                     item["family"], item["difficulty"])
    img, meta = make_image(text, item["difficulty"], item["family"],
                           neutral, mask, lum, rho)
    name = f"{item['difficulty']}_{item['family']}_{item['index']:02d}"
    path = out_dir / f"{name}.png"
    img.save(path, optimize=True)
    thumb = img.resize((350, 350), Image.Resampling.LANCZOS)
    thumb.save(out_dir / f"{name}_350.png", optimize=True)
    meta.update({"name": name, "file": str(path), "seedText": text,
                 "metrics": metrics(img)})
    return name, img, meta


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed-set", default="")
    ap.add_argument("--difficulty", default="red")
    ap.add_argument("--out", default="")
    ap.add_argument("--count", type=int, default=0)
    args = ap.parse_args()

    out_dir = Path(args.out) if args.out else ART / "validation_v4" / "fixed25"
    out_dir.mkdir(parents=True, exist_ok=True)
    neutral, mask, lum = load_neutral()
    rho = boundary_table(neutral.getchannel("A"))
    (ART / "validation_v4").mkdir(exist_ok=True)
    # Gate A: pure-colour volume reference, generated only once.
    gate_a = ART / "validation_v4" / "gate_a"
    gate_a.mkdir(exist_ok=True)
    pure_painter = StarPainter(palette(BASE["red"], "kaleidoscope"), 1,
                               "kaleidoscope", rho, mask)
    pure = pure_painter.render(lum, mask)
    pure.save(gate_a / "pure_red_lit.png", optimize=True)

    if args.seed_set:
        items = load_seed_set(Path(args.seed_set))
    else:
        items = []
        # Synthetic, stable accounts.  Never use a real account token here.
        for i, fam in enumerate(FAMILIES):
            for j in range(5):
                items.append({
                    "index": i * 5 + j + 1,
                    "account": f"00000000-0000-4000-8000-{i * 5 + j + 1:012d}",
                    "oj": "luogu",
                    "problem": f"P{9001 + i * 5 + j}",
                    "family": fam,
                    "difficulty": args.difficulty,
                })
        if args.count:
            items = items[:args.count]
        (ART / "test_seeds_v1.json").write_text(json.dumps(
            {"version": 1, "note": "synthetic fixed seeds; no real account data",
             "seeds": items}, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8")

    images = []
    records = []
    started = time.perf_counter()
    for item in items:
        name, img, meta = generate_one(item, neutral, mask, lum, rho, out_dir)
        images.append((name, img))
        records.append(meta)
        print(f"{name}: pale={meta['metrics']['paleRatio']:.3f} "
              f"gold={meta['metrics']['goldRatio']:.3f} "
              f"center={meta['metrics']['centerEdgeRatio']:.3f}")

    elapsed = time.perf_counter() - started
    with_labels = [(r["name"], i) for r, (_, i) in zip(records, images)]
    contact_sheet(with_labels, out_dir / "atlas.png")
    # Also write family atlases.
    for fam in FAMILIES:
        fam_rows = [(r["name"], i) for r, (_, i) in zip(records, images)
                    if r["family"] == fam]
        if fam_rows:
            contact_sheet(fam_rows, out_dir / f"atlas_{fam}.png", cols=5)
    report = {
        "version": STYLE_VERSION,
        "generatedAt": time.strftime("%Y-%m-%dT%H:%M:%S"),
        "elapsedSeconds": round(elapsed, 2),
        "count": len(records),
        "outDir": str(out_dir),
        "metrics": records,
    }
    (out_dir / "validation.json").write_text(
        json.dumps(report, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8")
    print(f"generated {len(records)} images in {elapsed:.1f}s -> {out_dir}")


if __name__ == "__main__":
    main()
