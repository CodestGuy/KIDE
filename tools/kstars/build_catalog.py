"""Build the permanent K-star catalog and 256px display thumbnails.

The catalog is the single stable identity source for the client and server.
Special-paper file numbers are only used once, when assigning an ID; the ID is
never reassigned if files are reorganised later.
"""
from __future__ import annotations

import hashlib
import json
import os
import re
from pathlib import Path

from PIL import Image

PROJECT = Path(__file__).resolve().parents[2]
ASSETS = PROJECT / "assets"
PAPERSTARS = ASSETS / "paperstars"
KSTARS = ASSETS / "kstars"
PLAIN_DIR = PROJECT / "qml" / "components" / "ac" / "assets"
SERVER_CATALOG = PROJECT / "server" / "internal" / "kstars" / "catalog.json"
COLORS = ["gray", "red", "orange", "yellow", "green", "cyan", "blue", "purple", "black"]
CATALOG_VERSION = "2026-11-14.1"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def thumbnail(source: Path, target: Path) -> None:
    target.parent.mkdir(parents=True, exist_ok=True)
    image = Image.open(source).convert("RGBA")
    image.thumbnail((256, 256), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    canvas.alpha_composite(image, ((256 - image.width) // 2, (256 - image.height) // 2))
    canvas.save(target, optimize=True)


def main() -> None:
    manifest = json.loads((PAPERSTARS / "manifest.json").read_text(encoding="utf-8"))
    specials: dict[str, list[dict]] = {color: [] for color in COLORS}
    for entry in manifest["files"]:
        color = entry["color"]
        source = PAPERSTARS / entry["output"]
        match = re.search(r"_star_(\d+)\.png$", entry["output"])
        if color not in specials or not match or not source.exists():
            raise RuntimeError(f"invalid special asset: {entry['output']}")
        index = int(match.group(1))
        specials[color].append({
            "index": index,
            "source": source,
            "relative": entry["output"],
            "sha256": entry["sha256"],
        })
    for color in COLORS:
        specials[color].sort(key=lambda item: item["index"])
        if not specials[color]:
            raise RuntimeError(f"no special assets for {color}")

    skins = []
    for color in COLORS:
        plain_source = PLAIN_DIR / f"plain_{color}.png"
        plain_thumb = KSTARS / "thumbnails" / "plain" / f"{color}.png"
        thumbnail(plain_source, plain_thumb)
        skins.append({
            "id": f"kstar:plain:{color}",
            "color": color,
            "kind": "plain",
            "asset": f"qrc:/qt/qml/KIDE/qml/components/ac/assets/plain_{color}.png",
            "thumbnail": f"assets/kstars/thumbnails/plain/{color}.png",
            "sha256": sha256(plain_source),
        })
        for item in specials[color]:
            index = item["index"]
            skin_id = f"kstar:special:{color}:{index:06d}"
            thumb = KSTARS / "thumbnails" / "special" / f"{color}_{index:06d}.png"
            thumbnail(item["source"], thumb)
            skins.append({
                "id": skin_id,
                "color": color,
                "kind": "special",
                "asset": f"assets/paperstars/{item['relative']}",
                "thumbnail": f"assets/kstars/thumbnails/special/{color}_{index:06d}.png",
                "sha256": item["sha256"],
            })

    catalog = {
        "version": CATALOG_VERSION,
        "colors": COLORS,
        "count": len(skins),
        "skins": skins,
    }
    KSTARS.mkdir(parents=True, exist_ok=True)
    text = json.dumps(catalog, ensure_ascii=False, indent=2) + "\n"
    (KSTARS / "catalog.json").write_text(text, encoding="utf-8")
    SERVER_CATALOG.parent.mkdir(parents=True, exist_ok=True)
    SERVER_CATALOG.write_text(text, encoding="utf-8")
    print(f"catalog version={CATALOG_VERSION} skins={len(skins)}")
    for color in COLORS:
        plain = 1
        special = len(specials[color])
        print(f"  {color:6} plain={plain} special={special} total={plain + special}")


if __name__ == "__main__":
    main()
