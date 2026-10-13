# Flame-and-log preview review

`Preview.html` is a self-contained black-background animation viewer. When served, it prefers local `Animation.json` and source images. Direct-file opening uses embedded copies of the same registration and unchanged original PNG bytes. The approved v8 concept is embedded as an expandable reference.

- Both views use one eight-frame, 8-fps clock, with pause, previous/next and direct frame selection. Display scales are exactly 2× and 4× the declared native grids, not claims of exact in-game screen size.
- Flame crops sample at 44×50 and the stationary logs at 59×17. Each native pixel reads `floor(crop origin + (sample + 0.5) × crop extent / native extent)`. Source alpha is retained without thresholding. The flame foot stays at `(0, -15)` relative to the fixed log pivot; no synthetic motion or whole-body scaling is added.
- Static checks passed: inline JavaScript parses; all eight crop/sample coordinates stay inside source bounds; both displayed composites and the eight filmstrip cells fit their canvases; embedded source bytes match both original PNG hashes; embedded registration matches the local manifest.
- Source images and approved concept were visually inspected. The new base is glowing logs and coals, not a stone ring. The eight flame poses change their tongues and sparks while keeping a consistent broad foot. No obvious accidental base displacement or neighboring-pose intrusion was found in the source sheet. Read-only alpha measurements confirm that all alpha>160 source pixels lie within the declared crops and every pose's lower bound is exactly its declared crop bottom (406 for the first row, 824 for the second).
- Browser playback was **not visually verified** in this context: the supported browser tool reported the in-app browser unavailable and returned no available browsers. Static source inspection cannot certify animated continuity. Actual production-render verification is handled separately by the root task.

Only this note and `Preview.html` were created. No PNG, animation registration, production source, import or engine state was changed by the preview task.
