# Cinematic origami v1 — complete staged prototype (not accepted)

This branch follows the new visual-effects priority.  It abandons strict
five-fold material conservation and uses four representations with deliberate
overlap:

1. ide-paper halves (a real 180° top-half hinge)
2. curled white ribbon
3. flat pentagon pack
4. existing v2 inflated star

The full ordering exists in `cinematic_origami_v1.blend` and can be scrubbed
from frame 1 to 144.  It is a **visual prototype**, not a completed effect.

## What works

- Real two-half IDE paper with a rigid 180° fold and white backside.
- Black client-area background.
- White ribbon curl and pentagon pack inserts.
- Reused closed v2 star with real front/back inflation and side thickness.
- Fixed front camera at 1200×900.
- 144-frame timeline and 28 review renders.

## Why it is not accepted

- The transition from the folded sheet to the ribbon is a visible model handoff:
  the sheet final silhouette is a half-height rectangle, while the ribbon is a
  thin white curve. It does not yet read as the same paper narrowing.
- The ribbon curl is too thin and has a visible kink; it looks like a wire, not
  paper.
- The pentagon/star handoff has no white-layer overlap at the same silhouette;
  the pentagon is simply hidden when the star appears.
- The star material is too gray under the current lighting.
- No Qt export or player exists, so runtime performance and dynamic screenshot
  replacement are untested.

## Evidence

- `previews_cinematic_v1/cinematic_f001_*` — flat IDE test paper
- `f018` / `f030` / `f042` — fold and white backside
- `f054` / `f066` / `f078` — ribbon curl
- `f088` / `f096` — pentagon
- `f104` / `f114` / `f124` — star inflation
- `f136` / `f142` — exit

## Files

- `blender/generate_cinematic_v1.py`
- `blender/cinematic_origami_v1.blend`
- `previews_cinematic_v1/`

## Next

Fix the sheet→ribbon silhouette handoff first: taper the folded sheet into a
ribbon of matching width/position instead of swapping a wide stack for a thin
curve.  Then use a white pentagon cover during the ribbon→pentagon handoff,
and only then export a Qt mesh/keyframe format.
