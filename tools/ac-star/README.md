# KIDE AC white-light lucky star

A 2D-only AC reward overlay. No Blender, no Qt Quick 3D, no 3D mesh, no
additional server communication.

## Live-AC trigger fix

The first version emitted only `acceptedSubmission`, which is deliberately
gated on a valid KIDE cloud account and cloud-record eligibility. A terminal
Luogu AC with no eligible cloud record therefore produced no reward. In
addition, the tested `D:\KIDE-Publish\KIDE.exe` was the old binary built before
this overlay existed.

Fix:

- Added `acceptedReward(oj, problemId, recordId, difficulty)` to the submission
  dialog.
- It is emitted for every terminal Accepted result in the current submission
  context, before/independent of cloud-record eligibility.
- Cloud persistence still uses the old `acceptedSubmission` path and gates.
- Main's `onAcceptedReward` checks the same OJ/problem and deduplicates by
  `oj/problemId/recordId`.
- Rebuilt and copied the Release binary to `D:\KIDE-Publish\KIDE.exe`.
  Previous binary backed up as `KIDE.exe.pre-ac-backup`.

## Entrance animation

- The star assets are rendered point-down by the Blender camera, so the shadow
  composition rotates only the star body 180° before adding the screen-space
  lower-right shadow. Final asset orientation is one point up.
- QML animates a numeric `entranceAngle` proxy from `-330` to `0` over 860 ms
  with `OutQuart`, avoiding Qt rotation shortest-path normalization.
- Opacity fades 0→1 over 220 ms.
- Scale goes 0.12→1.05 over 700 ms (`OutCubic`) and 1.05→1.00 over 160 ms
  (`InOutQuad`).
- On finish the angle is forced to exactly 0 and scale/opacity to exactly 1.
- `transformOrigin: Item.Center`; QML starSize is unchanged.
- The existing `waiting` state, click consumption, click-through protection and
  no-auto-dismiss behavior are unchanged.

## Runtime flow

1. A final Accepted submission is emitted by the existing Luogu result flow.
2. Main checks the OJ and current problem, deduplicates by
   `oj/problemId/recordId`, and captures the accepted problem's difficulty.
3. `AcLuckyStarOverlay` covers the whole QML client area below the native
   Windows title bar.
4. A radial white glow expands from the client centre; the final coverage is a
   solid `#FFFFFF` rectangle.
5. The difficulty-coloured star grows from 10% to 104.5% and settles at 100%.
6. The overlay stays indefinitely.
7. The next press after the star settles dismisses it. The press is consumed.
8. Editor, problem sheet, search text, console, scroll state and layout are not
   modified.

## Files

- `qml/components/ac/AcLuckyStarOverlay.qml` — overlay, state machine, click
  dismissal, Esc support.
- `qml/components/ac/assets/star_*.png` — pre-rendered pseudo-3D star sprites.
- `qml/components/ac/assets/white_flash.png` — radial white-light sprite.
- `tools/ac-star/generate_star_sprites.py` — reproducible sprite generator.
- `tools/ac-star/gui_star_1..8.png` — actual GUI captures for the eight Luogu
  difficulties.
- `tools/ac-star/colors_contact.png` — colour contact sheet.
- `tools/ac-star/gui_after_click.png` — actual capture after dismissing; the
  original login surface is intact.
- `tools/ac-star/gui_flash.png` — actual capture during the radial white-light
  transition.
- `tools/ac-star/release_star.png` — actual Release-build overlay capture.

## Difficulty colours

The existing `SolvedProblemsRepository::difficultyColor` table is reused:

```text
0 #8C8C8C  unknown/neutral
1 #E74C3C  red
2 #F39C12  orange
3 #F1C40F  yellow
4 #2ECC71  green
5 #1ABC9C  teal
6 #3498DB  blue
7 #9B59B6  purple
8 #2C3E50  dark blue-black
```

No network request is made to obtain difficulty. An unknown difficulty uses the
neutral sprite.

## Artwork

Each sprite is 1024×1024 RGBA with a soft paper shadow. The star has a rounded
five-point mask, a plump height-like shading field, five radial paper creases,
upper-left lighting, a soft central highlight, a darker rim and a separate
blurred shadow. The sprite generator is deterministic and can be rerun:

```powershell
D:\ana\python.exe D:\KIDE\tools\ac-star\generate_star_sprites.py
```

The QML image is sized relative to the client height (`0.42 × min(w,h)`, capped
at 460 logical pixels) so the star stays usable at 1080p, 125%/150% DPI and
maximised windows.

## Build/test

```powershell
D:\KIDE\.tools\python\cmake\data\bin\cmake.exe --build D:\KIDE\build --parallel 8
D:\KIDE\.tools\python\cmake\data\bin\ctest.exe --test-dir D:\KIDE\build --output-on-failure
```

Debug build passed. CTest: **18/18 passed**.

A Release build was also produced at `D:\KIDE\build-release\KIDE.exe` and its
overlay was run visually. It is not a deployed/released binary and
`D:\KIDE-Publish\KIDE.exe` was not touched.

## Test-only preview

```powershell
D:\KIDE\build\KIDE.exe --ac-reward-demo 3
```

`3` is yellow; `1..8` map to the table above and `0` is neutral. The demo starts
the overlay 3 seconds after QML construction. This argument is only for visual
testing and does not affect normal launches.

## Not verified

- A real Luogu Accepted event end-to-end. The call site, independent reward
  signal and Release binary are now in place, but no live submission was
  performed in this debugging pass.
- WebView2 native child hiding under the white overlay.
- IDE code/problem preservation after a real AC. The overlay never mutates
  application state; only the login surface was used for GUI visual tests.
- 60 FPS on UHD 630. The overlay uses one full-window white rectangle, one
  radial image and one star image; no per-frame CPU pixel work or expensive
  shader is used, but no hardware timing was measured.
- Continuous video export.
