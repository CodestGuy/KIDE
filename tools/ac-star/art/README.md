# Blender star art redesign

The runtime still uses the existing nine `qml/components/ac/assets/star_*.png`
RGBA assets and the existing QML Image overlay. Nothing in the AC, white-flash,
dismissal, WebID or reset paths was changed.

## Source

- `render_star_candidates.py` builds a high-resolution, closed, inflated star
  mesh with rounded tips, a central dome, five arm lifts, five soft fold valleys,
  a bevel and subdivision.
- It renders three different yellow directions using the same Blender model
  family but different tip rounding, fold depth, height and studio lighting:
  A soft paper, B semi-realistic, C UI illustration.
- `render_final_colors.py` renders the selected A direction in the nine Luogu
  difficulty colors.
- `compose_star_art.py` adds a separate low-opacity blurred drop shadow and a
  tight contact shadow, then writes the 1024×1024 RGBA assets.

## Selected direction

A — softer paper: rounded tips, lower fold contrast, soft key/fill/rim studio
and paper roughness. The final GUI is captured in `gui_blender_star.png`.

## Validation images

- `candidates/candidate_compare.png`
- `candidates/final_colors.png`
- `candidates/yellow_300.png` / `_380` / `_460`
- `gui_blender_star.png`

The star is still a folded-paper interpretation, not a photorealistic plush
object. The central fold language remains visible; it is intentionally softer
than the previous procedural PNG.
