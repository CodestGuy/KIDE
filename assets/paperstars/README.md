# Paper-star runtime asset pack

This directory is populated by:

```powershell
& D:\ana\python.exe tools\paperstars\organize_paperstars.py `
  --sync-dir D:\KIDE\assets\paperstars
```

The full PNG library is an external 84MB resource pack and is intentionally
ignored by Git to avoid bloating history. `manifest.json` is versioned and
contains the SHA-256 of every shipped file.

Runtime lookup is relative to the executable:

```text
KIDE.exe
assets/paperstars/<color>/<color>_star_<n>.png
```

The app never reads `D:\paperstars`. If the pack is missing or empty, the AC
overlay falls back to the original QRC `assets/star_*.png`.
