"""Validate five continuous accordion folds (not yet the perimeter wrap)."""
import json
import math
import os

import bpy
import bmesh

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "pentagon_wrap_v4.blend")
REPORT = os.path.join(ROOT, "blender", "pentagon_wrap_v4_validation.json")

bpy.ops.wm.open_mainfile(filepath=BLEND)
scene = bpy.context.scene
strip = bpy.data.objects["ContinuousStripV4"]
report = {"blend": BLEND, "fold_count_requested": 5, "frames": {}}
base_area = None

for frame in (1, 10, 22, 34, 46, 58, 70):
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
    if base_area is None:
        base_area = area
    report["frames"][str(frame)] = {
        "area": round(area, 6),
        "area_relative_error": round(abs(area - base_area) / base_area, 8),
        "finite": finite,
        "uv_layers": len(mesh.uv_layers),
        "bbox": [round(min(c.x for c in coords), 3), round(max(c.x for c in coords), 3),
                 round(min(c.y for c in coords), 3), round(max(c.y for c in coords), 3),
                 round(min(c.z for c in coords), 3), round(max(c.z for c in coords), 3)],
    }
    bm.free()
    evaluated.to_mesh_clear()

report["note"] = ("Five sequential rigid folds of one strip were evaluated, but "
                  "the fold axes alternate top/bottom pentagon edges. This is an "
                  "accordion stack experiment, not the true perimeter wrap.")
with open(REPORT, "w", encoding="utf-8") as fh:
    json.dump(report, fh, indent=2)
print(json.dumps(report, indent=2))
