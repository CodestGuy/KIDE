#!/usr/bin/env python3
"""Generate deterministic watercolor splash data maps for KIDE.

Each 768x768 RGBA texture stores opaque data channels:
  R = coverage
  G = normalized reveal-arrival time
  B = pigment density / edge deposit / grain
  A = 255 (opaque data)

Runtime never calls this script; it is a development-time reproducible source.
"""
from __future__ import annotations

import argparse
import heapq
import math
import random
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

SIZE = 768
THRESHOLD = 0.42


def smoothstep(a: float, b: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def value_noise(rng: random.Random, cells: int) -> np.ndarray:
    raw = np.array([[rng.random() for _ in range(cells + 1)]
                    for _ in range(cells + 1)], dtype=np.float32)
    raw = np.round(raw * 255.0).astype(np.uint8)
    img = Image.fromarray(raw, "L").resize((SIZE, SIZE), Image.Resampling.BICUBIC)
    return np.asarray(img, dtype=np.float32) / 255.0


def ellipse_field(xx: np.ndarray, yy: np.ndarray, cx: float, cy: float,
                  sx: float, sy: float, angle: float, amp: float = 1.0) -> np.ndarray:
    ca, sa = math.cos(angle), math.sin(angle)
    u = ca * (xx - cx) + sa * (yy - cy)
    v = -sa * (xx - cx) + ca * (yy - cy)
    d2 = (u / max(sx, 1e-4)) ** 2 + (v / max(sy, 1e-4)) ** 2
    return amp * np.exp(-1.55 * d2)


def capsule_field(xx: np.ndarray, yy: np.ndarray,
                  start: tuple[float, float], end: tuple[float, float],
                  w0: float, w1: float, amp: float = 0.95) -> np.ndarray:
    sx, sy = start
    ex, ey = end
    vx, vy = ex - sx, ey - sy
    denom = vx * vx + vy * vy
    if denom < 1e-8:
        return np.zeros_like(xx)
    t = np.clip(((xx - sx) * vx + (yy - sy) * vy) / denom, 0.0, 1.0)
    px = sx + vx * t
    py = sy + vy * t
    w = w0 + (w1 - w0) * t
    d2 = (xx - px) ** 2 + (yy - py) ** 2
    # soft ended capsule, tapered toward the tip
    endFade = np.clip(1.0 - np.maximum(0.0, t - 0.93) / 0.07, 0.0, 1.0)
    return amp * np.exp(-2.0 * d2 / np.maximum(w * w, 1e-5)) * endFade


def component_labels(mask: np.ndarray) -> tuple[np.ndarray, list[list[tuple[int, int]]]]:
    h, w = mask.shape
    labels = np.full((h, w), -1, dtype=np.int32)
    comps: list[list[tuple[int, int]]] = []
    for y0 in range(h):
        for x0 in range(w):
            if not mask[y0, x0] or labels[y0, x0] >= 0:
                continue
            idx = len(comps)
            stack = [(y0, x0)]
            labels[y0, x0] = idx
            pts: list[tuple[int, int]] = []
            while stack:
                y, x = stack.pop()
                pts.append((y, x))
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        if dy == 0 and dx == 0:
                            continue
                        ny, nx = y + dy, x + dx
                        if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and labels[ny, nx] < 0:
                            labels[ny, nx] = idx
                            stack.append((ny, nx))
            comps.append(pts)
    return labels, comps


def component_arrival(pts: list[tuple[int, int]], mask: np.ndarray,
                      seed: tuple[int, int], cost_noise: np.ndarray,
                      rng: random.Random, delay: float) -> dict[tuple[int, int], float]:
    h, w = mask.shape
    dist = np.full((h, w), np.inf, dtype=np.float32)
    sy, sx = seed
    dist[sy, sx] = 0.0
    heap = [(0.0, sy, sx)]
    neigh = [(-1, -1, 1.4142), (-1, 0, 1.0), (-1, 1, 1.4142),
             (0, -1, 1.0), (0, 1, 1.0),
             (1, -1, 1.4142), (1, 0, 1.0), (1, 1, 1.4142)]
    while heap:
        d, y, x = heapq.heappop(heap)
        if d != dist[y, x]:
            continue
        for dy, dx, step in neigh:
            ny, nx = y + dy, x + dx
            if not (0 <= ny < h and 0 <= nx < w) or not mask[ny, nx]:
                continue
            cost = step * (0.52 + 1.9 * float(cost_noise[ny, nx]))
            nd = d + cost
            if nd < dist[ny, nx]:
                dist[ny, nx] = nd
                heapq.heappush(heap, (nd, ny, nx))
    vals = {p: float(dist[p]) for p in pts if np.isfinite(dist[p])}
    return vals


def build_one(seed: int, variant: int) -> Image.Image:
    rng = random.Random(seed)
    yy, xx = np.meshgrid(
        (np.arange(SIZE, dtype=np.float32) + 0.5) / SIZE * 2.0 - 1.0,
        (np.arange(SIZE, dtype=np.float32) + 0.5) / SIZE * 2.0 - 1.0,
        indexing="ij")
    # Parameters differ enough that the six assets don't feel like one stamp.
    if variant == 0:
        cx, cy = 0.0, 0.02
        sx, sy, ang = 0.54, 0.41, -0.18
        branch_count, sat_count, dot_count, drip_count = 4, 16, 30, 2
    elif variant == 1:
        cx, cy = 0.0, 0.02
        sx, sy, ang = 0.58, 0.36, 0.10
        branch_count, sat_count, dot_count, drip_count = 3, 14, 26, 1
    elif variant == 2:
        cx, cy = -0.02, 0.02
        sx, sy, ang = 0.54, 0.36, -0.55
        branch_count, sat_count, dot_count, drip_count = 4, 18, 34, 2
    elif variant == 3:
        cx, cy = 0.03, 0.00
        sx, sy, ang = 0.46, 0.39, 0.25
        branch_count, sat_count, dot_count, drip_count = 5, 24, 44, 2
    elif variant == 4:
        cx, cy = -0.02, -0.02
        sx, sy, ang = 0.50, 0.38, 0.45
        branch_count, sat_count, dot_count, drip_count = 3, 16, 28, 5
    else:
        cx, cy = 0.01, 0.03
        sx, sy, ang = 0.52, 0.40, -0.08
        branch_count, sat_count, dot_count, drip_count = 5, 20, 32, 3

    field = ellipse_field(xx, yy, cx, cy, sx, sy, ang, 1.0)
    # A couple of large overlapping lobes give the watercolor a non-elliptic core.
    for _ in range(2 + (variant % 2)):
        a = rng.uniform(-math.pi, math.pi)
        off = rng.uniform(0.08, 0.22)
        field = np.maximum(field, ellipse_field(
            xx, yy, cx + math.cos(a) * off, cy + math.sin(a) * off,
            sx * rng.uniform(0.55, 0.82), sy * rng.uniform(0.55, 0.85),
            a + rng.uniform(-0.5, 0.5), rng.uniform(0.78, 0.98)))

    # Tapered, non-radial tendrils.  The longest tips are intentionally uneven.
    base_angles = [rng.uniform(-math.pi, math.pi) for _ in range(branch_count)]
    for a in base_angles:
        r0 = rng.uniform(0.08, 0.22)
        r1 = rng.uniform(0.28, 0.52)
        bend = rng.uniform(-0.55, 0.55)
        start = (cx + math.cos(a) * r0, cy + math.sin(a) * r0)
        midR = r0 + (r1 - r0) * 0.55
        mid = (cx + math.cos(a + bend * 0.45) * midR,
               cy + math.sin(a + bend * 0.45) * midR)
        end = (cx + math.cos(a + bend) * r1, cy + math.sin(a + bend) * r1)
        w0 = rng.uniform(0.075, 0.135)
        wmid = w0 * rng.uniform(0.65, 0.90)
        w1 = w0 * rng.uniform(0.22, 0.50)
        field = np.maximum(field, capsule_field(xx, yy, start, mid, w0, wmid,
                                                rng.uniform(0.82, 1.0)))
        field = np.maximum(field, capsule_field(xx, yy, mid, end, wmid, w1,
                                                rng.uniform(0.80, 0.98)))

    # Long gravity drips.
    for _ in range(drip_count):
        a = rng.uniform(math.pi * 0.25, math.pi * 0.75)
        start = (cx + math.cos(a) * rng.uniform(0.12, 0.28),
                 cy + rng.uniform(0.14, 0.30))
        end = (start[0] + rng.uniform(-0.05, 0.05),
               start[1] + rng.uniform(0.20, 0.48))
        field = np.maximum(field, capsule_field(
            xx, yy, start, end, rng.uniform(0.011, 0.023),
            rng.uniform(0.005, 0.014), rng.uniform(0.75, 0.95)))

    # Separate satellite blobs and tiny splatter dots.
    for _ in range(sat_count):
        a = rng.uniform(-math.pi, math.pi)
        r = rng.uniform(0.54, 0.95)
        px = cx + math.cos(a) * r
        py = cy + math.sin(a) * r
        ss = rng.uniform(0.025, 0.095)
        field = np.maximum(field, ellipse_field(
            xx, yy, px, py, ss, ss * rng.uniform(0.65, 1.35),
            rng.uniform(-math.pi, math.pi), rng.uniform(0.72, 0.98)))
    for _ in range(dot_count):
        a = rng.uniform(-math.pi, math.pi)
        r = rng.uniform(0.48, 1.02)
        px = cx + math.cos(a) * r
        py = cy + math.sin(a) * r
        ss = rng.uniform(0.004, 0.020)
        field = np.maximum(field, ellipse_field(
            xx, yy, px, py, ss, ss * rng.uniform(0.55, 1.4),
            rng.uniform(-math.pi, math.pi), rng.uniform(0.75, 1.0)))

    low = value_noise(rng, 10)
    mid = value_noise(rng, 24)
    fine = value_noise(rng, 70)
    wash = value_noise(rng, 5)
    coarse = value_noise(rng, 3)
    perturb = ((low - 0.5) * 0.14 + (mid - 0.5) * 0.06
               + (fine - 0.5) * 0.020)
    field = field + perturb

    coverage = smoothstep(THRESHOLD - 0.085, THRESHOLD + 0.085, field)
    mask = coverage > 0.34
    # Remove isolated single-pixel dust that would look like image noise.
    labels, comps = component_labels(mask)
    keep = np.zeros_like(mask)
    for i, pts in enumerate(comps):
        if len(pts) >= 5:
            keep[labels == i] = True
    mask = keep
    coverage = coverage * mask

    # Density: low-frequency wash + fine grain + a strong edge deposit band.
    gy, gx = np.gradient(coverage)
    rim = np.hypot(gx, gy)
    rim_max = float(np.percentile(rim[mask], 99.0)) if np.any(mask) else 1.0
    rim = np.clip(rim / max(1e-5, rim_max), 0.0, 1.0)
    rim = np.asarray(Image.fromarray((rim * 255).astype(np.uint8), "L")
                     .filter(ImageFilter.GaussianBlur(1.8)), dtype=np.float32) / 255.0
    speck = (fine > 0.80) & mask & (rng.random() < 1.0)
    density = (0.22 + 0.18 * low + 0.12 * mid + 0.22 * wash
               + 0.08 * coarse + 0.38 * rim + 0.06 * fine)
    density = np.clip(density + speck.astype(np.float32) * 0.10, 0.0, 1.0)
    density *= mask

    # Weighted distance propagation for the large connected body.  All
    # disconnected components are emitted as a separate satellite texture so
    # the runtime can play the body first and pop the small splatter points
    # afterwards at independent, very short intervals.
    labels, comps = component_labels(mask)
    arrival = np.zeros((SIZE, SIZE), dtype=np.float32)
    cost_noise = np.clip(0.20 + 0.75 * mid + 0.15 * fine, 0.0, 1.0).astype(np.float32)
    center_px = (int(np.clip((cy + 1) * 0.5 * SIZE, 0, SIZE - 1)),
                 int(np.clip((cx + 1) * 0.5 * SIZE, 0, SIZE - 1)))
    main_idx = -1
    satellite_indices: list[int] = []
    for ci, pts in enumerate(comps):
        if len(pts) < 5:
            continue
        if center_px not in set(pts):
            satellite_indices.append(ci)
            continue
        main_idx = ci
        vals = component_arrival(pts, mask, center_px, cost_noise, rng, 0.015)
        if not vals:
            continue
        maxd = max(vals.values())
        for (y, x), d in vals.items():
            arrival[y, x] = min(0.86, 0.015
                                + 0.72 * (d / max(1e-6, maxd)) ** 0.88)
    if main_idx < 0 and comps:
        # Extremely defensive fallback: pick the component nearest the center.
        main_idx = min(range(len(comps)), key=lambda i: min(
            (p[1] - center_px[1]) ** 2 + (p[0] - center_px[0]) ** 2
            for p in comps[i]))
        satellite_indices = [i for i in range(len(comps)) if i != main_idx]
    main_mask = labels == main_idx if main_idx >= 0 else np.zeros_like(mask)
    satellite_mask = mask & ~main_mask

    # Every disconnected island gets one random arrival slot over the short
    # detail window.  This makes individual splatter points pop one by one
    # instead of all appearing together.
    detail_arrival = np.zeros((SIZE, SIZE), dtype=np.float32)
    if satellite_indices:
        slots = np.linspace(0.035, 0.965, len(satellite_indices))
        jitter = np.array([rng.uniform(-0.032, 0.032) for _ in slots],
                          dtype=np.float32)
        slots = np.clip(slots + jitter, 0.01, 0.98).tolist()
        rng.shuffle(slots)
        for ci, slot in zip(satellite_indices, slots):
            detail_arrival[labels == ci] = slot
    detail_arrival *= satellite_mask

    body_coverage = coverage * main_mask
    body_arrival = arrival * main_mask
    body_density = density * main_mask
    detail_coverage = coverage * satellite_mask
    detail_density = density * satellite_mask

    def encode(cov: np.ndarray, arr: np.ndarray, dens: np.ndarray) -> Image.Image:
        out = np.empty((SIZE, SIZE, 4), dtype=np.uint8)
        out[..., 0] = np.round(np.clip(cov, 0, 1) * 255).astype(np.uint8)
        out[..., 1] = np.round(np.clip(arr, 0, 1) * 255).astype(np.uint8)
        out[..., 2] = np.round(np.clip(dens, 0, 1) * 255).astype(np.uint8)
        out[..., 3] = 255
        return Image.fromarray(out, "RGBA")

    return (encode(body_coverage, body_arrival, body_density),
            encode(detail_coverage, detail_arrival, detail_density))


def build_impact_assets(out: Path) -> None:
    """Small white/warm impact accents, kept soft so they read as a flash."""
    size = 256
    yy, xx = np.meshgrid(
        (np.arange(size, dtype=np.float32) + 0.5) / size * 2.0 - 1.0,
        (np.arange(size, dtype=np.float32) + 0.5) / size * 2.0 - 1.0,
        indexing="ij")
    r = np.sqrt(xx * xx + yy * yy)
    edge = np.clip((1.0 - r) / 0.10, 0.0, 1.0)
    core = np.exp(-((r / 0.17) ** 2) * 2.0)
    halo = np.exp(-((r / 0.62) ** 2) * 2.5) * 0.42
    alpha = np.clip((core * 0.95 + halo) * edge, 0.0, 1.0)
    rgba = np.empty((size, size, 4), dtype=np.uint8)
    rgba[..., 0] = 255
    rgba[..., 1] = 247
    rgba[..., 2] = 230
    rgba[..., 3] = np.round(alpha * 255).astype(np.uint8)
    Image.fromarray(rgba, "RGBA").save(out / "impact_glow.png", optimize=True)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default="qml/components/login/assets/watercolor")
    parser.add_argument("--preview", default="build/tmp/watercolor_preview")
    parser.add_argument("--seed", type=int, default=20261109)
    args = parser.parse_args()
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    preview_dir = Path(args.preview)
    preview_dir.mkdir(parents=True, exist_ok=True)
    palette = [(255, 63, 120), (255, 101, 66), (255, 172, 40),
               (255, 217, 64), (114, 217, 80), (32, 213, 181),
               (63, 157, 255), (147, 104, 255)]
    tiles = []
    build_impact_assets(out)
    for i in range(6):
        seed = args.seed + i * 7919
        body, satellites = build_one(seed, i)
        path = out / f"splash_{i + 1:02d}.png"
        sat_path = out / f"splash_{i + 1:02d}_satellites.png"
        body.save(path, optimize=True)
        satellites.save(sat_path, optimize=True)
        print("wrote", path, path.stat().st_size, sat_path.stat().st_size)
        data = np.asarray(body)
        sat_data = np.asarray(satellites)
        a = np.maximum(data[..., 0], sat_data[..., 0]).astype(np.float32) / 255.0
        density = np.maximum(data[..., 2], sat_data[..., 2])
        col = np.array(palette[i % len(palette)], dtype=np.float32)
        rgb = np.clip(col[None, None, :] * (0.70 + 0.42 * density[..., None] / 255.0),
                      0, 255).astype(np.uint8)
        tile = np.zeros((SIZE, SIZE, 3), dtype=np.uint8)
        tile[:] = 28
        alpha = np.clip(a[..., None], 0, 1)
        tile = (tile * (1 - alpha) + rgb * alpha).astype(np.uint8)
        tiles.append(tile)
    # simple three-column contact sheet
    sheet = Image.new("RGB", (SIZE * 3, SIZE * 2), (12, 12, 12))
    for i, tile in enumerate(tiles):
        sheet.paste(Image.fromarray(tile, "RGB"), ((i % 3) * SIZE, (i // 3) * SIZE))
    sheet.resize((SIZE * 3 // 2, SIZE), Image.Resampling.LANCZOS).save(
        preview_dir / "preview_sheet.png")


if __name__ == "__main__":
    main()
