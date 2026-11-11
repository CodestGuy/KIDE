# Pentagon wrap v3 — checkpoint B: one true rigid fold

This is **not** a five-wrap delivery and does not pass the wrap special stage.

## Implemented

- One continuous strip mesh (`ContinuousStrip`) with material UV.
- A white pentagon core (`PentagonCore`).
- One shared crease row at the pentagon's top edge.
- Six shape keys (30°, 60°, 90°, 120°, 150°, 180°) that rigidly rotate
  only the free tail around that edge.
- Front material is a numbered UV test grid; back is matte white.
- Timeline and three review cameras (front, 3/4, top).
- Review renders:
  - `previews_wrap_v3/wrap_f01_*` — start
  - `wrap_f20_*` — in-flight
  - `wrap_f60_*` — landed on the core at 180 degrees

## Files

- `blender/generate_pentagon_wrap_v3.py`
- `blender/pentagon_wrap_v3.blend`
- `blender/validate_pentagon_wrap_v3.py`
- `blender/pentagon_wrap_v3_validation.json`
- `previews_wrap_v3/`

## What is checked

- The strip is one mesh and one material interval.
- Area relative error is checked over six frames.
- The logical crease row remains on the hinge.
- UV layers remain present.
- Coordinates remain finite.

## What is not implemented

- Only **one** crease event exists. There are not five sequential folds.
- The hinge is the top pentagon edge, and the strip is a narrow band down the
  centre. It does not yet follow the pentagon perimeter around all five edges.
- No rigid flap chain, no second target edge, no layer index beyond one.
- The pentagon core radius (2.5) is not yet aligned to the v2 flat star outer
  boundary (3.0); this is an interface task.
- No knot, no tail tuck, no rectangle hand-off.

## Why

The one-fold checkpoint is valid: the tail is rigid, the crease is shared, the
backside appears after 180°, and the fold is continuous in 3D. Attempting five
wraps by duplicating this strip at other edges would not be a continuous paper
strip, so it was not done. The next step is to build the five-edge rigid flap
chain from the pentagon perimeter, with an explicit target edge/face/layer for
each fold.

## Run

```powershell
& 'D:\blender\blender.exe' --background --factory-startup `
  --python 'D:\KIDE\tools\origami-lab\blender\generate_pentagon_wrap_v3.py'

& 'D:\blender\blender.exe' --background `
  'D:\KIDE\tools\origami-lab\blender\pentagon_wrap_v3.blend' `
  --python 'D:\KIDE\tools\origami-lab\blender\validate_pentagon_wrap_v3.py'
```
