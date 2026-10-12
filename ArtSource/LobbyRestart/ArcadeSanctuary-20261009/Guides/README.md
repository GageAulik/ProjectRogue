# Compact arcade sanctuary geometry

The approved reference is `../Reference.png`. This guide supersedes the earlier
mirrored red cavern spatial arrangement. Source art, implementation evidence,
and perspective correction are distinct: the reference supplies the composition,
while the existing game camera supplies rigid construction angles.

`Build-Layout.py` reproduces `RogueLobbyLayout.h`, `Layout-Manifest.json`, and the
keyboard verification receipt. It preserves the shared navigation geometry
helpers in the header. Run from any directory with Python 3.10 or newer. It does
not build or launch Unreal and does not edit raster art.

The builder reads the canopy's measured ground landmarks from
`../Sprite-Calibration.json`. Its three support centers, table center, and crate
centers follow the renderer's vertical-preserving affine transform. The table
uses base world-X/Y half-extents 160×65 WU fitted to its two calibrated edge
families, then scales both to the selected 214/264 canopy fit.
A small hidden floor pad behind the northern support provides real base support
without moving the reference station anchor. Independent painted cap edges can
still disagree locally with the selected affine fit; the separate sprite
calibration receipt records those residuals rather than claiming perfection.

`Build-Trace-Review.py` creates an SVG and an interactive HTML overlay over the
unchanged reference. The overlay includes finite floor, square mosaic, wall
courses, physical furniture bases, service approaches, and walking routes. Its
measurement report explicitly records the painted-reference angle mismatch.

## Coordinate contract

- Fixed camera: pitch −50°, yaw −45°, 1500 WU gameplay width, 16:9.
- Overview width: 3650 WU; the overview is a composition review, not gameplay zoom.
- Art density: 3 world units per logical authored pixel.
- Reference layout scale: 2.2 world units per image pixel horizontally.
- Reference ground origin: pixel (790, 500), at world (0, 0, 0).
- Plan X = screen right. Plan Y = camera-down direction on the ground plane.
- `planX = (pixelX − 790) × 2.2`.
- `planY = (pixelY − 500) × 2.2 / sin(50°)`.
- `worldX = (planX − planY) / sqrt(2)`.
- `worldY = (planX + planY) / sqrt(2)`.
- Rigid world-X/Y edges therefore project at ±37.45372°.
- The central mosaic is a physical 880×880 WU square. `CourtRadius` remains only
  a compatibility alias for its half-side; no circle is intended or generated.

## Navigation contract

All nine stable service identifiers remain unchanged. The finite floor, physical
world-axis furniture rectangles, columns, wall footings, and existing station
circles are checked together. Service approach positions remain outside every
other service's retained-focus zone, including 18 WU arrival tolerance.

Keyboard paths use cardinal and diagonal breadcrumbs. The analytical tour checks
283.5 WU/s at 15 fps, an 8 WU per-axis key deadband, 18 WU waypoint acceptance,
24 WU hero radius, and five initial positions. Every entire raw movement segment
must clear collision; success does not depend on collision sliding. The C++
automation test separately uses the actual arena and all 72 prior-service focus
transitions, checks every service route both ways, walks the square and fire,
rejects void movement, and checks that movement cannot tunnel through a chest.

The two purposeful exterior stairs descend from the continuous floor apron:
southwest center plan (−823, 920), width 240 along world Y, descending −world X;
southeast center plan (330, 967.829), width 360 along world X, descending +world Y.
Both have five treads with 28 WU run and 14 WU rise. The entrance service route
ends on the usable upper floor. The exterior flag is attached near plan (−300, 980).
`EntranceStairs()` provides both exact threshold edges and all tread dimensions;
each threshold is an actual finite-floor boundary. `IsEntranceStairEdge()` marks
the two spans where foundation fascia must be omitted. Analytical checks require
all tread centers to lie outside the floor and a full hero to fit at the upper apron.

The first engine review reduced the relative world sizes of canopy, merchant,
library and chest, and enlarged the portal. Their physical bases, canopy support
offsets and approach offsets follow those same factors, while all station feet
retain their traced reference positions. The closest service approach pair is
now about 228 WU apart, beyond the existing focus-retention radius and tolerance.

## Limits

The reference raster has a 1500×855 aspect, while a 1500-wide 16:9 viewport is
843.75 pixels high. Its hand-sampled square edges measure roughly 29–32°, with
about four pixels of endpoint uncertainty. The unchanged game camera requires
37.45°. Matching painted slopes literally would conflict with the fixed camera.
The trace distinguishes this deliberate depth correction from exact source
copying. Generated prop art requires its own measured projection calibration;
the reference overlay alone does not certify raster prop edges.

Analytical receipts do not replace an actual Unreal build, automation run, or
in-engine visual review. Those are performed by the main integration task.
