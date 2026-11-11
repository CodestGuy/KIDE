"""Validate the closed v2 star at flat and fully inflated frames."""
import json
import math
import os
import sys

import bpy
import bmesh
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "lucky_star_v2.blend")
REPORT = os.path.join(ROOT, "blender", "star_v2_validation.json")

bpy.ops.wm.open_mainfile(filepath=BLEND)
scene = bpy.context.scene
star = bpy.data.objects["LuckyPaperStar"]
report = {"blend": BLEND, "frames": {}}

for frame in (1, 20, 42, 72):
    scene.frame_set(frame)
    deps = bpy.context.evaluated_depsgraph_get()
    evaluated = star.evaluated_get(deps)
    mesh = evaluated.to_mesh()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.faces.ensure_lookup_table()

    coords = [v.co for v in bm.verts]
    finite = all(math.isfinite(c.x) and math.isfinite(c.y) and math.isfinite(c.z)
                 for c in coords)
    degenerate = sum(1 for f in bm.faces if f.calc_area() < 1e-10)
    non_manifold = sum(1 for e in bm.edges if not e.is_manifold)
    zs = [c.z for c in coords]
    xs = [c.x for c in coords]
    ys = [c.y for c in coords]
    # At frame 72 the five positive spikes and five negative valleys should
    # survive after the star silhouette has formed.
    boundary = [c for c in coords if abs(c.z) < 0.02]
    report["frames"][str(frame)] = {
        "vertices": len(coords),
        "faces": len(bm.faces),
        "finite": finite,
        "degenerate_faces": degenerate,
        "non_manifold_edges": non_manifold,
        "bbox": [round(min(xs), 4), round(max(xs), 4),
                 round(min(ys), 4), round(max(ys), 4),
                 round(min(zs), 4), round(max(zs), 4)],
        "thickness": round(max(zs) - min(zs), 4),
        "uv_layers": len(mesh.uv_layers),
    }
    bm.free()
    evaluated.to_mesh_clear()

with open(REPORT, "w", encoding="utf-8") as fh:
    json.dump(report, fh, indent=2)
print(json.dumps(report, indent=2))
