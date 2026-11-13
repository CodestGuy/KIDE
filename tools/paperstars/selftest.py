"""Self-test for the paper-star importer using a temporary library.

This deliberately exercises the real CLI, not a reimplementation:
- nine named colors import;
- preview/contact-sheet JPGs are excluded;
- a repeated source is skipped;
- output directories are excluded on the next scan;
- adding one new red file appends red_star_2, without renumbering star_1.
"""
from __future__ import annotations

import json
import math
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
TOOL = HERE / "organize_paperstars.py"
COLORS = ["gray", "red", "orange", "yellow", "green", "cyan", "blue",
          "purple", "black"]
RGB = {
    "gray": (140, 140, 140), "red": (220, 70, 60),
    "orange": (235, 140, 45), "yellow": (235, 200, 50),
    "green": (50, 180, 90), "cyan": (40, 180, 175),
    "blue": (55, 120, 210), "purple": (145, 80, 185),
    "black": (35, 40, 55),
}


def star(path: Path, color: str, radius: int = 52):
    path.parent.mkdir(parents=True, exist_ok=True)
    size = 128
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    cx = cy = size / 2
    pts = []
    for i in range(10):
        ang = -math.pi / 2 + i * math.pi / 5
        r = radius if i % 2 == 0 else radius * 0.42
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(pts, fill=(*RGB[color], 255), outline=(30, 25, 20, 255))
    im.save(path)


def run(root: Path):
    out = subprocess.run(
        [sys.executable, str(TOOL), "--root", str(root)],
        capture_output=True, text=True, encoding="utf-8", errors="replace")
    if out.returncode != 0:
        raise RuntimeError(f"tool failed\nSTDOUT:\n{out.stdout}\nSTDERR:\n{out.stderr}")
    return out


def counts(root: Path) -> dict:
    return {c: len(list((root / c).glob(f"{c}_star_*.png")))
            if (root / c).exists() else 0 for c in COLORS}


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="kide-paperstars-test-") as td:
        root = Path(td)
        set_a = root / "SetA"
        for c in COLORS:
            star(set_a / f"{c}_star.png", c)
        # Preview/contact sheet must not be imported.
        Image.new("RGB", (300, 300), "white").save(set_a / "preview_9_colors.jpg")
        star(set_a / "duplicate_red.png", "red")  # visually same as red, new name

        run(root)
        first = counts(root)
        assert first == {c: 1 for c in COLORS}, first
        assert (root / "catalog.json").exists()
        assert (root / "_reports" / "all_colors_preview.jpg").exists()

        # Re-run: no new output, and the generated output dirs are not scanned.
        run(root)
        assert counts(root) == first
        entries = json.loads((root / "catalog.json").read_text(encoding="utf-8"))["entries"]
        assert len(entries) == 9, len(entries)

        # Add a new, visually distinct red image.  Only red_star_2 may be created.
        star(root / "SetB" / "red_star.png", "red", radius=58)
        run(root)
        after = counts(root)
        assert after["red"] == 2, after
        assert (root / "red" / "red_star_1.png").exists()
        assert (root / "red" / "red_star_2.png").exists()

        # The duplicate source remains a duplicate in the catalog.
        entries = json.loads((root / "catalog.json").read_text(encoding="utf-8"))["entries"]
        assert len([e for e in entries if e["color"] == "red"]) == 2
        print("paperstar selftest: PASS")
        print("counts:", json.dumps(counts(root), ensure_ascii=False))
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
