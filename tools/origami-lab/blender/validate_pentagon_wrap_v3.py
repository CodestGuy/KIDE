"""Validate the one-fold continuous strip checkpoint."""
import json
import math
import os

import bpy
import bmesh

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "pentagon_wrap_v3.blend")
REPORT = os.path.join(ROOT, "blender", "pentagon_wrap_v3_validation.json")
HINGE = 2.5 * math.cos(math.radians(36.0))

bpy.ops.wm.open_mainfile(filepath=BLEND)
scene = bpy.context.scene
strip = bpy.data.objects["ContinuousStrip"]
report = {"blend": BLEND, "fold_count": 1, "frames": {}}
base_area = None
base_uv = None

for frame in (1, 12, 20, 28, 36, 44, 52, 60):
    scene.frame_set(frame)
    deps = bpy.context.evaluated_depsgraph_get()
    evaluated = strip.evaluated_get(deps)
    mesh = evaluated.to_mesh()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.faces.ensure_lookup_table()
    area = sum(f.calc_area() for f in bm.faces)
    coords = [v.co for v in bm.verts]
    finite = all(math.isfinite(c.x) and math.isfinite(c.y) and math.isfinite(c.z)
                 for c in coords)
    # Logical hinge row: every source vertex at y == HINGE.
    seam = [c for c in coords if abs(c.y - HINGE) < 1e-5]
    seam_error = 0.0
    if seam:
        seam_error = max(abs(c.y - HINGE) for c in seam)
    if base_area is None:
        base_area = area
    if base_uv is None:
        base_uv = len(mesh.uv_layers)
    report["frames"][str(frame)] = {
        "area": round(area, 6),
        "area_relative_error": round(abs(area - base_area) / base_area, 8),
        "finite": finite,
        "seam_y_error": round(seam_error, 8),
        "uv_layers": len(mesh.uv_layers),
        "bbox_z": [round(min(c.z for c in coords), 4),
                   round(max(c.z for c in coords), 4)],
    }
    bm.free()
    evaluated.to_mesh_clear()

with open(REPORT, "w", encoding="utf-8") as fh:
    json.dump(report, fh, indent=2)
print(json.dumps(report, indent=2))
