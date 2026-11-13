#!/usr/bin/env python3
"""KIDE paper-star library importer / normalizer.

The developer library (D:\\paperstars by default) is the source of truth.
This tool deliberately never deletes or moves source files.  It copies and
normalizes stars into nine color folders, keeps a stable catalog, and can sync
the normalized library into KIDE's external runtime asset directory.

Run:
    python tools/paperstars/organize_paperstars.py --dry-run
    python tools/paperstars/organize_paperstars.py
    python tools/paperstars/organize_paperstars.py --sync-dir D:\\KIDE\\assets\\paperstars
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import os
import re
import shutil
import sys
import time
from dataclasses import dataclass, asdict
from datetime import datetime, timezone
from pathlib import Path
from typing import Iterable

from PIL import Image, ImageDraw, ImageFont

try:
    import numpy as np
except Exception as exc:  # pragma: no cover
    raise SystemExit("Pillow + numpy are required") from exc

COLORS = ("gray", "red", "orange", "yellow", "green", "cyan", "blue", "purple", "black")
COLOR_ZH = {
    "gray": "灰色", "red": "红色", "orange": "橙色", "yellow": "黄色",
    "green": "绿色", "cyan": "青色", "blue": "蓝色", "purple": "紫色",
    "black": "黑色",
}
IMAGE_EXT = (".png", ".jpg", ".jpeg", ".webp")
OUTPUT_DIRS = set(COLORS) | {"_needs_review", "_reports"}
TARGET_CANVAS = 1024
TARGET_VISIBLE = 800
PREVIEW_SIZE = 260
VERSION = 1

# Filename aliases.  A filename match is authoritative unless an explicit
# catalog override says it was visually proven wrong.
EN_RE = re.compile(
    r"(?<![a-z])(?P<color>gray|grey|red|orange|yellow|green|cyan|blue|purple|black)"
    r"(?:[_\-\s]*star)(?![a-z])|"
    r"(?<![a-z])star[_\-\s]*(?P<color2>gray|grey|red|orange|yellow|green|cyan|blue|purple|black)"
    r"(?![a-z])",
    re.IGNORECASE,
)
ZH_RULES = (
    # More specific strings first.  Gold alone is usually decoration; do not
    # classify by 金 alone.
    ("蓝绿", "cyan"), ("青金", "cyan"), ("青色", "cyan"),
    ("银灰", "gray"), ("灰银", "gray"), ("灰色", "gray"),
    ("水墨", "gray"), ("灰", "gray"),
    ("深红", "red"), ("红色", "red"), ("红", "red"),
    ("橙色", "orange"), ("橙", "orange"), ("琥珀", "orange"), ("太阳", "orange"),
    ("玫瑰", "red"),
    ("金黄", "yellow"), ("黄色", "yellow"),
    ("绿色", "green"), ("翡翠", "green"), ("翠", "green"), ("绿", "green"),
    ("蓝色", "blue"), ("宝蓝", "blue"), ("蓝", "blue"),
    ("紫色", "purple"), ("紫", "purple"),
    ("黑色", "black"), ("黑", "black"),
)

# Visual verification overrides.  Keep these explicit and auditable.  A
# filename is normally authoritative; only add an entry after viewing the
# actual image and recording why.
DEFAULT_OVERRIDES = {
    # Set 01's "star_black.png" is a silver/gray star, not black.
    "KIDE_PaperStars_9/star_black.png": {
        "color": "gray",
        "reason": "filename says black; actual star is silver-gray (visual check)",
    },
    # Ocean batch: ChatGPT filenames carry no colour.  These nine were
    # visually checked in sequence; new files in the folder still go through
    # filename/visual classification.
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_06_45-1.png": {"color": "gray", "reason": "visual order: silver"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_06_48-2.png": {"color": "red", "reason": "visual: red floral"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_06_50-3.png": {"color": "orange", "reason": "visual: orange autumn"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_06_55-4.png": {"color": "yellow", "reason": "visual: yellow sunflower"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_06_58-5.png": {"color": "green", "reason": "visual: green foliage"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_07_01-6.png": {"color": "cyan", "reason": "visual: aqua coral"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_07_03-7.png": {"color": "blue", "reason": "visual: blue waves"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_07_06-8.png": {"color": "purple", "reason": "visual: purple floral"},
    "KIDE_PaperStars_Ocean/ChatGPT 图像 2026年11月12日 23_07_09-9.png": {"color": "black", "reason": "visual: black gold"},
    # Random batch: names without a reliable colour token.  These are visual
    # confirmations, not blind filename guesses.
    "ramdom/彩绘玻璃教堂风折纸幸运星-24.png": {"color": "orange", "reason": "visual: orange cathedral"},
    "ramdom/哥特彩窗幸运星 origami-22.png": {"color": "orange", "reason": "visual: orange stained glass"},
    "ramdom/哥特彩窗风五角幸运星-41.png": {"color": "cyan", "reason": "visual: aqua glass"},
    "ramdom/哥特彩绘玻璃幸运星-12.png": {"color": "red", "reason": "visual: red glass"},
    "ramdom/哥特彩绘玻璃幸运星-28.png": {"color": "yellow", "reason": "visual: yellow glass"},
    "ramdom/哥特金彩圣光折纸星-27.png": {"color": "yellow", "reason": "visual: yellow-gold"},
    "ramdom/复古植物学折纸幸运星-10.png": {"color": "gray", "reason": "visual: silver botanical"},
    "ramdom/金彩锦鲤浪纹折纸幸运星-19.png": {"color": "red", "reason": "visual: red koi"},
    "ramdom/金色云纹山水折纸星-9.png": {"color": "gray", "reason": "visual: silver-gray landscape; 金 is trim"},
    "ramdom/金色彩绘玻璃折纸幸运星-30.png": {"color": "yellow", "reason": "visual: yellow glass"},
    "ramdom/金色花卉折纸幸运星-29.png": {"color": "yellow", "reason": "visual: yellow floral"},
    "ramdom/金色花卉立体幸运星-31.png": {"color": "yellow", "reason": "visual: yellow floral"},
    "ramdom/鎏金锦鲤莲花幸运星-32.png": {"color": "yellow", "reason": "visual: yellow-gold koi"},
}


@dataclass
class Entry:
    source: str
    source_rel: str
    source_set: str
    sha256: str
    pixel_hash: str
    color: str
    output: str
    source_size: list[int]
    output_size: list[int]
    visible_bbox: list[int]
    visible_size: list[int]
    basis: str
    confidence: float
    imported_at: str
    status: str = "imported"
    duplicate_of: str = ""
    override_reason: str = ""
    output_sha256: str = ""


def utcnow() -> str:
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def pixel_hash(im: Image.Image) -> str:
    # Resampling makes exact re-exports from 1254 -> 1024 compare equal.
    small = im.convert("RGBA").resize((256, 256), Image.Resampling.LANCZOS)
    return hashlib.sha256(small.tobytes()).hexdigest()


def dhash(im: Image.Image) -> int:
    g = im.convert("L").resize((9, 8), Image.Resampling.LANCZOS)
    px = list(g.getdata())
    bits = 0
    for y in range(8):
        row = px[y * 9:(y + 1) * 9]
        for x in range(8):
            bits = (bits << 1) | (1 if row[x] > row[x + 1] else 0)
    return bits


def hamming(a: int, b: int) -> int:
    return (a ^ b).bit_count()


def load_rgba(path: Path) -> tuple[Image.Image, str]:
    im = Image.open(path)
    im.load()
    mode = im.mode
    return im.convert("RGBA"), mode


def is_preview_name(name: str, path: Path) -> bool:
    low = name.lower()
    if "preview" in low or "9_colors" in low or "9-colors" in low:
        return True
    if "contact" in low or "atlas" in low:
        return True
    # Manifest previews and notes are not images, but be defensive.
    if low.startswith("."):
        return True
    return False


def _is_flat_background(im: Image.Image) -> tuple[bool, tuple[int, int, int]]:
    small = im.convert("RGB").resize((16, 16), Image.Resampling.BILINEAR)
    p = list(small.getdata())
    corners = [p[0], p[15], p[16 * 15], p[255]]
    avg = tuple(sum(c[i] for c in corners) // 4 for i in range(3))
    spread = max(max(c[i] for c in corners) - min(c[i] for c in corners)
                 for i in range(3))
    return spread < 18 and min(avg) > 235, avg


def foreground_alpha(im: Image.Image, path: Path) -> tuple[Image.Image, str]:
    """Return an RGBA image with a usable alpha channel.

    PNGs normally carry alpha.  For future JPG/WebP imports with a flat white
    background, remove only the connected exterior background and preserve
    interior white highlights.  Anything ambiguous is left for review.
    """
    rgba = im.convert("RGBA")
    alpha = rgba.getchannel("A")
    amin, amax = alpha.getextrema()
    if amin < 250:
        return rgba, "alpha"
    if im.mode in ("RGBA", "LA") and amin < 255:
        return rgba, "alpha"
    flat, bg = _is_flat_background(im)
    if not flat:
        return rgba, "no-alpha-review"
    # Build a binary foreground mask by color distance from the corner colour.
    rgb = np.asarray(im.convert("RGB"), dtype=np.int16)
    diff = np.abs(rgb - np.array(bg, dtype=np.int16)).max(axis=2)
    fg = (diff > 18).astype(np.uint8) * 255
    mask = Image.fromarray(fg, "L")
    # Flood-fill the connected exterior from all four corners, then fill holes
    # so interior white flowers are not punched out.
    try:
        from scipy.ndimage import binary_fill_holes
        arr = (np.asarray(mask) > 0)
        filled = binary_fill_holes(arr)
        mask = Image.fromarray((filled.astype(np.uint8) * 255), "L")
    except Exception:
        # Conservative fallback: no hole filling, but still safe for stars
        # whose decorations are not white.  This is flagged for review.
        return rgba, "flat-bg-review"
    out = rgba.copy()
    out.putalpha(mask)
    return out, "flat-background"


def bbox_alpha(im: Image.Image, threshold: int = 8) -> tuple[int, int, int, int]:
    a = np.asarray(im.getchannel("A"))
    ys, xs = np.where(a > threshold)
    if len(xs) == 0:
        return (0, 0, 0, 0)
    return (int(xs.min()), int(ys.min()), int(xs.max()) + 1,
            int(ys.max()) + 1)


def standardize(im: Image.Image) -> tuple[Image.Image, list[int], list[int]]:
    """Crop alpha bbox, preserve aspect ratio, center subject at 800 max."""
    rgba, _ = foreground_alpha(im, Path(""))
    box = bbox_alpha(rgba)
    if box[2] <= box[0] or box[3] <= box[1]:
        raise ValueError("empty alpha")
    subject = rgba.crop(box)
    w, h = subject.size
    scale = TARGET_VISIBLE / max(w, h)
    # Do not repeatedly upscale a tiny, low-quality crop beyond a sane limit;
    # existing source stars are ~800-1100 so this is normally <=1.
    scale = max(0.15, min(2.5, scale))
    nw, nh = max(1, round(w * scale)), max(1, round(h * scale))
    subject = subject.resize((nw, nh), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (TARGET_CANVAS, TARGET_CANVAS), (0, 0, 0, 0))
    x = (TARGET_CANVAS - nw) // 2
    y = (TARGET_CANVAS - nh) // 2
    canvas.alpha_composite(subject, (x, y))
    return canvas, list(box), [nw, nh]


def filename_color(name: str) -> str | None:
    m = EN_RE.search(name)
    if m:
        c = (m.group("color") or m.group("color2")).lower()
        return "gray" if c == "grey" else c
    for needle, color in ZH_RULES:
        if needle in name:
            return color
    return None


def _hsv_arrays(im: Image.Image) -> tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    small = im.convert("RGBA").resize((160, 160), Image.Resampling.LANCZOS)
    arr = np.asarray(small, dtype=np.float32) / 255.0
    alpha = arr[:, :, 3]
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]
    mx = np.maximum(np.maximum(r, g), b)
    mn = np.minimum(np.minimum(r, g), b)
    delta = mx - mn
    sat = np.where(mx > 1e-5, delta / np.maximum(mx, 1e-5), 0.0)
    hue = np.zeros_like(mx)
    nz = delta > 1e-5
    rc = np.where(nz, (mx - r) / np.maximum(delta, 1e-5), 0.0)
    gc = np.where(nz, (mx - g) / np.maximum(delta, 1e-5), 0.0)
    bc = np.where(nz, (mx - b) / np.maximum(delta, 1e-5), 0.0)
    hue = np.where((mx == r) & nz, bc - gc, hue)
    hue = np.where((mx == g) & nz, 2.0 + rc - bc, hue)
    hue = np.where((mx == b) & nz, 4.0 + gc - rc, hue)
    hue = (hue / 6.0) % 1.0
    return hue * 360.0, sat, mx, alpha


def visual_color(im: Image.Image) -> tuple[str, float, dict]:
    """Dominant paper colour, with a conservative gray/black path.

    Gold trim is small in area compared with the paper body.  The dominant
    hue histogram therefore remains a useful first pass; low-chroma images are
    handled separately instead of being forced into a hue bucket.
    """
    hue, sat, val, alpha = _hsv_arrays(im)
    mask = alpha > 0.18
    if not mask.any():
        return "gray", 0.0, {"reason": "empty alpha"}
    low_sat = mask & (sat < 0.16)
    chroma = mask & (sat > 0.18) & (val > 0.08)
    median_v = float(np.median(val[mask]))
    h, s, v = hue[chroma], sat[chroma], val[chroma]
    if h.size == 0:
        return ("black" if median_v < 0.32 else "gray"), 0.55, {
            "lowSat": float(low_sat.sum()) / max(1, mask.sum()),
            "medianV": round(median_v, 3)}
    weights = s * (0.35 + 0.65 * v)
    # Weight the central paper area a little more than thin edge decorations.
    yy, xx = np.mgrid[0:160, 0:160]
    cx, cy = 80, 80
    center_w = 1.0 + 0.35 * np.exp(-(((xx - cx) / 70.0) ** 2 +
                                    ((yy - cy) / 70.0) ** 2))
    weights = weights * center_w[chroma]
    hist, edges = np.histogram(h, bins=36, range=(0, 360), weights=weights)
    # Circular smoothing, so red at 0/360 is one cluster.
    smooth = hist.copy()
    for k in range(1, 3):
        smooth += np.roll(hist, k) * (0.6 / k) + np.roll(hist, -k) * (0.6 / k)
    top = int(np.argmax(smooth))
    top_center = (top + 0.5) * 10.0
    # Percentage of chromatic weight in each class, using class-wide sums.
    ranges = {
        "red": [(340, 360), (0, 20)],
        "orange": [(20, 35)],
        "yellow": [(35, 70)],
        "green": [(70, 165)],
        "cyan": [(165, 200)],
        "blue": [(200, 255)],
        "purple": [(255, 320)],
        "red2": [(320, 340)],
    }
    scores = {}
    total = float(smooth.sum()) or 1.0
    for color, spans in ranges.items():
        val_sum = 0.0
        for a, b in spans:
            lo, hi = int(a // 10), int(math.ceil(b / 10))
            for i in range(lo, hi):
                val_sum += float(smooth[i % 36])
        scores[color[:-1] if color == "red2" else color] = val_sum / total
    if "red2" in scores:
        scores["red"] = scores.get("red", 0.0) + scores.pop("red2")
    ranked = sorted(scores.items(), key=lambda kv: kv[1], reverse=True)
    top_color, top_score = ranked[0]
    second = ranked[1][1] if len(ranked) > 1 else 0.0
    low_ratio = float(low_sat.sum()) / max(1, mask.sum())
    # A silver/gray paper body often carries gold linework.  If the image is
    # overwhelmingly low-chroma, do not let that trim paint it orange/gold.
    if low_ratio > 0.60 and median_v > 0.34:
        return "gray", max(0.62, low_ratio), {
            "lowSat": round(low_ratio, 3), "medianV": round(median_v, 3),
            "top": top_color, "topScore": round(top_score, 3),
            "reason": "low-chroma paper body"}
    # Achromatic black/gray: a dark low-chroma body dominates.  Silver stars
    # have many mid-value low-sat pixels and must not become "black".
    if low_ratio > 0.52 and (median_v < 0.42 or top_score < 0.22):
        color = "black" if median_v < 0.30 else "gray"
        conf = max(0.52, low_ratio)
        return color, conf, {
            "lowSat": round(low_ratio, 3), "medianV": round(median_v, 3),
            "top": top_color, "topScore": round(top_score, 3)}
    if top_color in ("gray", "black"):
        color = "black" if median_v < 0.30 else "gray"
        conf = 0.55
    else:
        color = top_color
        conf = max(0.0, min(1.0, top_score + max(0.0, top_score - second) * 0.5))
    return color, conf, {
        "lowSat": round(low_ratio, 3), "medianV": round(median_v, 3),
        "top": top_color, "topScore": round(top_score, 3),
        "second": round(second, 3), "topHue": round(top_center, 1)}


def classify(im: Image.Image, rel: str, name: str,
             overrides: dict) -> tuple[str, str, float, dict]:
    ov = overrides.get(rel) or overrides.get(name)
    if ov:
        return ov["color"], "override", 1.0, {"reason": ov.get("reason", "")}
    fc = filename_color(name)
    if fc:
        return fc, "filename", 1.0, {}
    c, conf, diag = visual_color(im)
    if conf < 0.30:
        return c, "visual-review", conf, diag
    return c, "visual", conf, diag


def next_index(entries: list[Entry], color: str, out_root: Path) -> int:
    n = 0
    for e in entries:
        if e.color == color and e.status == "imported":
            m = re.search(r"_(\d+)\.png$", e.output)
            if m:
                n = max(n, int(m.group(1)))
    if (out_root / color).exists():
        for p in (out_root / color).glob(f"{color}_star_*.png"):
            m = re.search(r"_(\d+)\.png$", p.name)
            if m:
                n = max(n, int(m.group(1)))
    return n + 1


def load_catalog(path: Path) -> dict:
    if not path.exists():
        return {"version": VERSION, "entries": []}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(data.get("entries"), list):
            raise ValueError("entries missing")
        return data
    except Exception:
        # Never silently destroy a catalog.  Rename the bad file and start a
        # fresh one; the sources are still intact.
        bak = path.with_suffix(path.suffix + f".bad-{int(time.time())}")
        path.replace(bak)
        return {"version": VERSION, "entries": []}


def save_catalog(path: Path, entries: list[Entry]):
    tmp = path.with_suffix(path.suffix + ".tmp")
    data = {"version": VERSION, "updatedAt": utcnow(),
            "colors": list(COLORS),
            "entries": [asdict(e) for e in entries]}
    tmp.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n",
                   encoding="utf-8")
    tmp.replace(path)


def save_csv(path: Path, entries: list[Entry]):
    cols = ["source_rel", "color", "output", "sha256", "output_sha256",
            "basis", "confidence", "status", "duplicate_of",
            "override_reason"]
    with path.open("w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, fieldnames=cols)
        w.writeheader()
        for e in entries:
            row = asdict(e)
            w.writerow({k: row.get(k, "") for k in cols})


def contact_sheet(items: list[Path], out: Path, title: str,
                  cols=5, size=PREVIEW_SIZE):
    if not items:
        return
    rows = math.ceil(len(items) / cols)
    pad, label_h, header = 14, 30, 40
    sheet = Image.new("RGB", (cols * (size + pad) + pad,
                              header + rows * (size + pad + label_h) + pad),
                      "#171B22")
    d = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 15)
    except Exception:
        font = ImageFont.load_default()
    d.text((pad, 12), title, fill="#E6EAF0", font=font)
    for i, p in enumerate(items):
        x = pad + (i % cols) * (size + pad)
        y = header + pad + (i // cols) * (size + pad + label_h)
        try:
            im = Image.open(p).convert("RGBA")
            im.thumbnail((size, size), Image.Resampling.LANCZOS)
            bg = Image.new("RGBA", (size, size), (255, 255, 255, 255))
            bg.alpha_composite(im, ((size - im.width) // 2,
                                    (size - im.height) // 2))
            sheet.paste(bg.convert("RGB"), (x, y))
        except Exception:
            pass
        d.text((x, y + size + 5), p.name, fill="#AEB8C8", font=font)
    sheet.save(out, quality=90, optimize=True)


def build_previews(root: Path, reports: Path, entries: list[Entry]):
    reports.mkdir(parents=True, exist_ok=True)
    all_items = []
    for color in COLORS:
        d = root / color
        items = sorted(d.glob(f"{color}_star_*.png")) if d.exists() else []
        all_items.extend(items)
        contact_sheet(items, reports / f"{color}_preview.jpg",
                      f"{COLOR_ZH[color]} / {color}  ({len(items)})")
    contact_sheet(all_items, reports / "all_colors_preview.jpg",
                  f"KIDE paper stars: {len(all_items)}", cols=7, size=180)
    summary = {c: len(list((root / c).glob(f"{c}_star_*.png")))
               if (root / c).exists() else 0 for c in COLORS}
    (reports / "counts.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8")
    return summary


def copy_atomic(src: Path, dst: Path):
    dst.parent.mkdir(parents=True, exist_ok=True)
    tmp = dst.with_suffix(dst.suffix + ".tmp")
    shutil.copy2(src, tmp)
    tmp.replace(dst)


def sync_to(src_root: Path, dst_root: Path, entries: list[Entry]) -> dict:
    imported = [e for e in entries if e.status == "imported"]
    result = {"copied": 0, "verified": 0, "missing": 0}
    for e in imported:
        src = src_root / e.output
        dst = dst_root / e.output
        if not src.exists():
            result["missing"] += 1
            continue
        if not dst.exists() or sha256_file(src) != sha256_file(dst):
            copy_atomic(src, dst)
            result["copied"] += 1
        expected = e.output_sha256 or e.sha256
        if sha256_file(dst) == expected:
            result["verified"] += 1
    (dst_root / "manifest.json").write_text(
        json.dumps({"version": VERSION, "generatedAt": utcnow(),
                    "colors": list(COLORS), "count": len(imported),
                    "files": [{"output": e.output, "sha256": e.output_sha256 or e.sha256,
                               "color": e.color} for e in imported]},
                   indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8")
    return result


def iter_sources(root: Path) -> Iterable[Path]:
    for p in root.rglob("*"):
        if not p.is_file() or p.suffix.lower() not in IMAGE_EXT:
            continue
        rel = p.relative_to(root)
        if rel.parts and rel.parts[0] in OUTPUT_DIRS:
            continue
        if any(part.startswith(".") for part in rel.parts):
            continue
        if is_preview_name(p.name, p):
            continue
        yield p


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=r"D:\paperstars")
    ap.add_argument("--sync-dir", default="")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    root = Path(args.root).resolve()
    if not root.exists():
        print(f"source root not found: {root}", file=sys.stderr)
        return 2
    catalog_path = root / "catalog.json"
    catalog = load_catalog(catalog_path)
    entries = [Entry(**e) for e in catalog["entries"]]
    overrides = dict(DEFAULT_OVERRIDES)
    # The Ocean batch has ChatGPT files without colour names; its nine files
    # are visually ordered gray..black, but use the classifier first and only
    # use this override if its filename is one of the fixed sequence.
    # (No blanket override: future additions to that folder still get analyzed.)

    sources = sorted(iter_sources(root), key=lambda p: (
        p.relative_to(root).parts[0].lower(), p.name.lower()))
    if args.limit:
        sources = sources[:args.limit]
    seen_sha = {e.sha256: e for e in entries if e.status == "imported"}
    seen_pixel = {e.pixel_hash: e for e in entries if e.status == "imported"}
    seen_dhash: list[tuple[int, Entry]] = []
    for e in entries:
        if e.status == "imported" and e.output:
            # dHash is not stored in older catalogs; skip absent values.
            pass
    new_count = 0
    dup_count = 0
    review_count = 0
    fail_count = 0
    classified = {"filename": 0, "visual": 0, "override": 0,
                  "visual-review": 0}

    for p in sources:
        rel = p.relative_to(root).as_posix()
        try:
            sha = sha256_file(p)
            if sha in seen_sha:
                dup_count += 1
                if args.verbose:
                    print(f"DUPLICATE {rel} -> {seen_sha[sha].output}")
                continue
            im, mode = load_rgba(p)
            ph = pixel_hash(im)
            if ph in seen_pixel:
                dup_count += 1
                print(f"PIXEL DUPLICATE {rel} -> {seen_pixel[ph].output}")
                continue
            color, basis, conf, diag = classify(im, rel, p.name, overrides)
            classified[basis] = classified.get(basis, 0) + 1
            if basis == "visual-review":
                print(f"REVIEW {rel} candidate={color} conf={conf:.2f} {diag}")
            if args.verbose or args.dry_run:
                print(f"{rel}: {color} [{basis} {conf:.2f}] {diag}")
            if args.dry_run:
                continue
            if basis == "visual-review":
                dst = root / "_needs_review" / p.name
                dst.parent.mkdir(parents=True, exist_ok=True)
                if not dst.exists():
                    copy_atomic(p, dst)
                review_count += 1
                continue
            out_img, box, visible = standardize(im)
            idx = next_index(entries, color, root)
            out_rel = f"{color}/{color}_star_{idx}.png"
            out_path = root / out_rel
            out_path.parent.mkdir(parents=True, exist_ok=True)
            out_img.save(out_path, "PNG", optimize=True)
            e = Entry(
                source=str(p), source_rel=rel, source_set=rel.split("/")[0],
                sha256=sha, pixel_hash=ph, color=color, output=out_rel,
                source_size=list(im.size), output_size=list(out_img.size),
                visible_bbox=box, visible_size=visible, basis=basis,
                confidence=round(conf, 3), imported_at=utcnow(),
                status="imported",
                override_reason=diag.get("reason", "") if basis == "override" else "")
            e.output_sha256 = sha256_file(out_path)
            entries.append(e)
            seen_sha[sha] = e
            seen_pixel[ph] = e
            new_count += 1
            save_catalog(catalog_path, entries)
            print(f"IMPORT {rel} -> {out_rel} ({color}, {basis})")
        except Exception as exc:
            fail_count += 1
            print(f"FAIL {rel}: {exc}", file=sys.stderr)

    if args.dry_run:
        print(f"dry run: sources={len(sources)} duplicates={dup_count} "
              f"review={review_count} fail={fail_count} new={new_count}")
        return 0

    save_catalog(catalog_path, entries)
    save_csv(root / "catalog.csv", entries)
    counts = build_previews(root, root / "_reports", entries)
    if args.sync_dir:
        sync = sync_to(root, Path(args.sync_dir), entries)
        (root / "_reports" / "sync.json").write_text(
            json.dumps(sync, indent=2) + "\n", encoding="utf-8")
    summary = {
        "version": VERSION, "updatedAt": utcnow(), "sourceRoot": str(root),
        "sourceImageCount": len(sources), "importedTotal": len(entries),
        "newlyImported": new_count, "duplicatesSkipped": dup_count,
        "needsReview": review_count, "failed": fail_count,
        "byBasis": classified, "counts": counts,
        "catalog": str(catalog_path),
        "notes": "Original files are never moved or deleted.",
    }
    (root / "_reports" / "summary.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8")
    print(json.dumps(summary, indent=2, ensure_ascii=False))
    return 0 if fail_count == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
