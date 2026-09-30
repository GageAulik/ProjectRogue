# 0.19.3 — Two circular shield ranks

**Historical verification limitation:** these checks allowed a player approach
to reveal rings that remained outside a stationary player's view, and some
placement fixtures selected favorable terrain. They did not establish reliable
delivery in ordinary crowded play. The 0.19.4 correction replaces those criteria
with stationary visibility and live stationary/moving delivery checks, and
removes dependencies between scheduled events. The results below describe only
the earlier build and must not be treated as verification of the correction.

September 18, 2026. Closing Ring now creates two concentric circular ranks of
large-shield skeletons. This supersedes the rectangular terrain outline shipped
in 0.19.2. The existing artwork, production camera, saved identities, three- and
nine-minute opportunities, and four Power Scroll champions are preserved.

## Formation behavior

Both ranks use a fixed world center and one shared movement plan. Circular
protected areas drive placement; viewport edges do not determine the outline.
Local terrain adjustments must stay within a circular annulus of at most 144
world units or 12% of the radius, whichever is smaller. Each rank must close,
the outer rank must enclose the inner, and every body and movement segment must
clear terrain and the other members. Placement is all-or-nothing and retains
the pending encounter if both complete ranks cannot fit.

The population reservation covers both ranks. Each accepted rank must make
more than 60 units of mean inward progress within a minute. Terrain can halt
further contraction before the ranks enter a stationary player's camera; this
does not discard an otherwise valid enclosure. Review verifies both ranks can
be seen after a short, collision-safe approach at normal zoom.

Actual movement rechecks terrain and player collision. The shared plan and
original slot identities survive world rebasing. Breaking a shield opens that
slot permanently, while the other rank continues to block passage. An intact
enclosure does not expire. After an earned breach and distant escape, surviving
members resume ordinary pursuit without replacements, kills or reward grants.

## Verification

The editor build succeeded. The focused production-terrain test passed all
three seeds (714, 170218 and 131071): 73+80, 78+85 and 74+82 members respectively.
Both bands moved inward by 66.7–94.6 units on average. Collision-checked walks of
224, 272 and 240 units revealed both bands at normal zoom. Assertions also cover
closure, clearance, circular shape, nested ranks, permanent breaches and real
terrain rebasing. The worst measured complete spawn attempt was 100.7 ms;
these are focused placement measurements, not a frame-rate benchmark.

The editor rendered review passed 41 assertions, including actual scheduled
arrival, both ranks visible at normal zoom, an intact outer rank after breaking
the inner shield, and actual player movement through the opening after breaking
both. Its seven captures include three retained Undertow regression scenes.
The wider arrival/overview views are review-only cameras. Runtime checks use
disposable profiles; no ordinary play session is opened.

The final Shipping build and cook succeeded with zero cook errors or warnings.
Packaged reviews passed 41 assertions each at 1600×900 (seed 714) and 1920×1080
(seed 170218). These also verify the first scheduled champion's real defeat and
the subsequent scheduled ring; the review does not directly inject an enclosure.
The on-screen arrival instruction now tells players to break through both ranks.

The full native run passed 215 of 216 tests. The sole failure was the viewport
fixture's seven-position search limit in two terrain/view combinations. Its
search now follows the same bounded, collision-checked routes used by the
production terrain test, retaining every shape and collision requirement.
The final rerun passed all 28 encounter tests. All 12 minimum/maximum zoom
cases across 4:3, 16:9 and 21:9 produced two complete approaching bands within
one to eight reachable positions (at most 1,792 units of actual walking).
All 216 unique native tests now have passing results, with no unresolved
failures. No production geometry constraint was relaxed for this rerun.
Five copied save profiles passed exact retention, reload and unchanged-input
checks. No live player profile is used by these reviews.

Reports are under `Saved/Validation/Rings193`. Representative packaged captures:

![Two circular ranks arriving; review-only wide camera](Images/Rings-0.19.3-Arrival.png)

![Both ranks at normal gameplay zoom](Images/Rings-0.19.3-NormalView.png)

![Player outside after breaking shields in both ranks](Images/Rings-0.19.3-Escape.png)

Coverage is deterministic and focused. It does not establish placement success
at every possible map position, nor frame rate with a nearly full ambient
population. Blocked sites remain pending; movement into obstructed terrain is
never used to force a circle to spawn.

## Release

`Releases/ChroniclesOfStyx-0.19.3-rings-Windows-x64.zip` is 466,285,840 bytes.
Required-runtime checks and ZIP CRC passed. The package contains 34 runtime
files, with four development metadata files excluded and no saves, logs or
source files. The root launcher now prefers this release; prior versions remain
available as fallbacks. The build was left closed.

SHA-256: `39000b5d4cb5683ab899812b883230a8188d1260110bde32e34fa2e86fdbfeba`.
`Saved/Validation/Rings193/Package.json` records the file manifest and
`VerificationSummary.json` records the final combined check results.
