"""Render the selected soft-paper star in all nine Luogu difficulty colors."""
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import render_star_candidates as art  # noqa: E402

OUT = os.path.join(HERE, "final_raw")
os.makedirs(OUT, exist_ok=True)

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


def main():
    for name, color in COLORS:
        art.clear()
        # Selected A direction: soft rounded tips, gentle folds, soft studio.
        obj = art.make_star(0.42, 0.22, 1.20, 0.075, 0.045)
        obj.data.materials.append(art.make_material(color, 0.82, 0.08))
        art.setup("soft")
        bpy.context.scene.render.filepath = os.path.join(OUT, f"star_{name}.png")
        bpy.ops.render.render(write_still=True)
        print("FINAL", name, color)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "ac_star_final.blend"))


if __name__ == "__main__":
    main()
