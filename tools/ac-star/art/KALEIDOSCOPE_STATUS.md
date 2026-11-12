# Kaleidoscope skin status
This branch contains only an offline art prototype. It is NOT integrated into
the KIDE AC reward flow and does not satisfy the requested skin system.

Implemented:
- neutral Blender star render (`art/neutral/neutral_star.png`)
- polar vector generator (`generate_skin_vector.py`)
- five very different red style samples under `art/skin_vectors/`
- five-style contact sheet

Not implemented:
- 100-red atlas
- nine-color 20-each atlas
- deterministic seed/version/cache/provider runtime
- background generation
- QML skin selection and AC integration
- perceptual uniqueness tests
- performance measurements
- GUI/Release qualification

The current art is still a line-ornament prototype, not a finished high-density
collectible skin. Do not publish it as the final system.

Run:
  D:\ana\python.exe tools\ac-star\art\generate_skin_vector.py
