# Origami Star Lab (Gate 1 — not passed)

This is an experimental Blender lab. It is intentionally **not** wired into
KIDE and has **not** updated the Release build.

## Environment

- Blender: 5.3.0 (`D:\blender\blender.exe`)
- Python API: working, Blender background mode verified
- Blender engine: EEVEE
- Project: `blender/origami_star.blend`
- Generator: `blender/generate_origami.py`
- Review renders: `previews/*.png`

Regenerate:

```powershell
& 'D:\blender\blender.exe' --background --factory-startup `
  --python 'D:\KIDE\tools\origami-lab\blender\generate_origami.py'
```

## What is implemented

- A 1920×1080-proportioned paper sheet with front UV-test texture and white
  back material, using Solidify for a thin two-sided sheet.
- 12 cumulative shape keys for three horizontal folds.
- A separate long-strip mesh with flat / loop / knot / wrap / tail shape keys.
- A separate low-poly white star with flat and inflated shape keys.
- Front camera, side camera, area lights, black world and timeline.
- Automated review renders for the prototype stages.

## Why Gate 1 is not passed

The first actual previews exposed these quality failures:

1. The front-view fold renders do not make the fold depth legible; they need
   a side/oblique review camera and more precise fold-key timing.
2. The knot/wrap stages currently read as a circular ring, not a tied
   pentagon and not a layered wrap. The current centerline approximation is
   not acceptable.
3. There is no real over/under knot topology; the strip is still a swept
   ribbon with z offsets.
4. The final star is a low-poly star surface; its front render has weak
   shading and the side camera did not convincingly show the intended
   inflation/thickness.
5. The sheet and strip are separate meshes, so the transition between them
   has not been validated as a continuous paper deformation.
6. No GLB/custom animation export or Qt player exists yet. This is deliberate:
   exporting a failed geometry would only create a false impression of
   progress.

Solidify with `use_even_offset=True` caused exploding bounds on self-overlapping
fold states; it has been changed to a small normal offset so the fold bounds
remain finite. This fixes an implementation bug but does not make the fold
design acceptable.

## Next work

- Replace the centerline ribbon approximation with explicit rigid fold panels
  and true pentagon fold axes.
- Model the knot with separate over/under paper bands and depth-valid layers.
- Add a proper inflate ring/topology to the star, not only a center-z fan.
- Render a side/oblique sequence for every fold and validate edge/UV
  continuity.
- Only then export mesh keyframes and build the independent Qt player.
