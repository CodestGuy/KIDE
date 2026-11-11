# Cinematic origami v2 — six-second staged prototype (not accepted)

This is a visual-effects prototype, not a physically correct paper simulation.
It keeps the v2 star and v1 fold technology, and replaces the single fold with
three cumulative horizontal folds plus a wide folded strip.

## Implemented

- One continuous sheet mesh with 18 cumulative fold shapes for three folds.
- Final folded strip width = H/8 = 0.84375 Blender units.
- Wide ribbon mesh at that strip width and center.
- Ribbon curl and coin shapes.
- White pentagon cover flap.
- v2 closed star appended with its real HalfInflated/FullyInflated shape keys.
- Brighter white paper material with low emission.
- 156-frame timeline.
- Front and 3/4 camera review renders.

## What improved

- The image starts as one complete paper sheet, not a pre-split fake.
- Three fold stages exist before the ribbon phase.
- The folded strip and the ribbon have the same nominal width and center.
- The pentagon cover is hidden when the star takes over, so the final star is
  no longer surrounded by a visible pentagon plate.
- The star is brighter and retains its 3D thickness.

## Why it still fails

- The ribbon still renders as a thin white loop in the front view rather than a
  broad band. Its actual mesh has width, but the visible result does not read as
  paper.
- The sheet→ribbon handoff at frame 84 is a hard visibility switch. The folded
  strip and the ribbon loop do not yet share a visible tapered silhouette.
- The white pentagon cover appears too abruptly around frames 96–108; it hides
  the ribbon but is itself a model insert.
- The star from frame 108 is bright and three-dimensional, but the front view
  still reads more like a faceted star than a plump lucky star.
- No continuous video was generated; only key frames.
- No Qt export/player or KIDE integration.

## Evidence

- `v2_f001_*` — IDE test paper
- `v2_f028` / `f040` / `f052` — folds
- `v2_f076` / `f084` — folded strip/handoff
- `v2_f088` / `f096` — ribbon/cover
- `v2_f108` / `f116` / `f124` — star inflation
- `v2_f146` — exit

All renders are actual Blender output.

## Files

- `blender/generate_cinematic_v2.py`
- `blender/cinematic_origami_v2.blend`
- `previews_cinematic_v2/`

## Next

Fix the ribbon mesh so its front-view silhouette is a genuine band with two
edges, then taper the folded strip into that band over 150–250 ms before hiding
it. After that, animate the pentagon cover as the last folding flap, rather than
a scale-up plate. Only then attempt Qt export.

## Run

```powershell
& 'D:\blender\blender.exe' --background --factory-startup `
  --python 'D:\KIDE\tools\origami-lab\blender\generate_cinematic_v2.py'
```
