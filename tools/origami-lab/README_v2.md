# Origami Lab v2 — closed 3D lucky star

This round deliberately narrows to the first blocking geometry problem: the
final star itself.  Knotting and pentagon wrapping remain at the old prototype
quality and are **not** claimed as fixed.

## Result

**Final 3D star geometry: improved and validated.**
**Complete Gate 1: still not passed** because the knot/wrap and rectangle-to-strip
continuity are not yet acceptable.

## Files

- `blender/generate_star_v2.py` — reproducible generator
- `blender/lucky_star_v2.blend` — editable Blender project
- `blender/validate_star_v2.py` — closed-mesh checks
- `blender/star_v2_validation.json` — generated report
- `previews_v2/f01_*` — flat pentagon
- `previews_v2/f20_*` — half inflated
- `previews_v2/f42_*` — fully inflated
- `previews_v2/f72_*` — held final star, five views

## Star topology

- 10 alternating boundary vertices (5 spikes, 5 notches).
- 4 radial rings on each of the front and back surfaces.
- Separate front/back centers with real +Z/−Z depth.
- Closed side wall with nonzero edge thickness.
- 82 vertices / 90 faces before evaluation.
- One UV layer over the whole star.
- Flat-shaded paper facets and a subtle procedural paper bump.

## Inflation

`HalfInflated` and `FullyInflated` shape keys use the same topology:

| Frame | State |
|---|---|
| 1 | flat pentagon-like paper pack, 0.04 thickness |
| 20 | half inflated, 1.10 thickness |
| 42 | fully inflated, 2.30 thickness |
| 72 | held final star |

The inflated boundary radius ratio is about 0.58, and the front/back centers
are ±1.15 from the mid-plane. The centre bulge and both surface rings are real
geometry, not a shaded flat star.

## Validation

`star_v2_validation.json` currently reports:

- finite coordinates: true
- degenerate faces: 0
- non-manifold edges: 0
- UV layers: 1
- full thickness: 2.30
- 82 evaluated vertices at flat/half/full base topology

The render checks are at five cameras for every key frame: front, left 3/4,
right 3/4, side and back.

## Remaining Gate 1 blockers

- `generate_origami.py` / `origami_star.blend` still use a circular ribbon and
  a sweep path for knot/wrap. That stage is not a real pentagon wrap.
- The rectangle sheet and the star are still separate objects; the hand-off
  has not been proven continuous.
- There are no rigid pentagon flaps, no over/under knot, no five-step wrap and
  no tail tuck in the v2 star project.
- No Qt player and no KIDE integration; no Release change.

The next geometry task is to build the pentagon pack and its rigid flaps from
this closed star backwards, then connect that pack to the strip.

## Run

```powershell
& 'D:\blender\blender.exe' --background --factory-startup `
  --python 'D:\KIDE\tools\origami-lab\blender\generate_star_v2.py'

& 'D:\blender\blender.exe' --background `
  'D:\KIDE\tools\origami-lab\blender\lucky_star_v2.blend' `
  --python 'D:\KIDE\tools\origami-lab\blender\validate_star_v2.py'
```
