# 0.26.3-pressure validation

## Gameplay checks

The focused native run covered 57 tests. Two fixture defects were corrected:
the coordinate-only moving-power test inherited unrelated procedural terrain,
and the new direct-purchase sword test omitted the stat refresh normally
performed by the gameplay wrapper. Their assertions were retained. Both passed
on a focused rerun, together with the Chronicle health-only scaling regression.
That is 58 distinct passing native tests. After adjusting the crowd policy,
both Causeway pressure tests and the independent-event schedule test passed again.

Evidence:

- `Saved/Validation/PowerRetrofit/Pressure-20261007-01/Report/index.json`
- `Saved/Validation/PowerRetrofit/Pressure-20261007-Focused/Report/index.json`
- `Saved/Validation/PowerRetrofit/Pressure-20261007-Tuned/Report/index.json`

These cover cadence exceptions and previews, third-spear ricochet retention,
Hoplite regeneration and character isolation, guardian/eligibility collection
gates, mandatory Evolution selection and atomic payment, two independent
Causeway rewards, hound transition/target recovery, Mastery navigation and real
enemy drop callbacks. The broad Evolution checks also exercised damage-audit
fixtures after replacing their early Spark banking with eligible collection.

## Measured Causeway pressure

The first candidate overshot middle-passage density and was stopped after its
first full comparison and one additional baseline case. Its partial evidence
remains in `Saved/Validation/Pressure-20261007/Population`. The final policy uses
lower capacity and middle-passage delivery, with a rank-zero final ambient cap
of 1,620. Scheduled encounter allocations and the 30-minute boss remain separate.

The final comparison completed all 14 scenarios in 314 seconds with zero failed
checks. It uses production spawning, terrain, enemies, pursuit and attacks at
15 Hz, two seeds, 60 simulated seconds per case and a 30-second warmup. A fixed
control deals 160 magical damage to at most eight nearby ordinary enemies each
second. The protected hero and fixed control isolate crowd delivery; they do
not represent a normal build, survival odds or a full human run.

| Case start | Center: mean enemies within 650 units | Moving beside court wall |
| --- | ---: | ---: |
| 10:00 | 169 → 414 (2.45×) | 150 → 375 (2.51×) |
| 21:00 | 509 → 1,480 (2.91×) | 487 → 1,448 (2.97×) |
| 27:30 | 627 → 1,619 (2.58×) | 594 → 1,603 (2.70×) |

Final Causeway nearby pressure was 30–31% above the late Dunes comparison.
All sampled ordinary births were offscreen and on valid terrain. Revised
arrivals included 423–898 legal rail-band births per case. The native placement
test additionally covers three camera widths, courts, broken-edge approaches,
large-distance rebasing and radius-aware routes.

**Performance limitation:** revised script-step p95 CPU cost was 16.7–17.8 ms
in the middle passage, 74.9–77.6 ms late, and 81.8–87.5 ms in the final passage.
The old final comparison was 22.4–24.5 ms; late Dunes was 57.8–62.2 ms. These are
headless, 15 Hz scripted steps, excluding rendering and full engine scheduling.
They show a material CPU cost when very large crowds accumulate, not acceptable
FPS or a rendering-performance guarantee. An older packaged game remained open;
these are not isolated hardware benchmarks. Separation manual-query counts were
zero, ruling out the suspected manual-tick fallback as the explanation.

The old director discards interval overshoot, so 15 Hz quantization slightly
reduces its middle-passage throughput. Saturated late caps are less sensitive.
Both sides retain current health scaling; this comparison isolates population
policy and placement, not the additional health factor. The first candidate's
30 Hz timing must not be used as a direct percentage-performance comparison.

Evidence: `Saved/Validation/Pressure-20261007-Final/Population/User/Saved/Validation/CausewayPressure/Pressure-02/Report.json`.

## Achievement interface

344 checks passed with four captures at 1920×1080 and 1600×900. The Mastery
board has page arrows; the Causeway board does not. Actual hit dispatch and
the guarded actions shared by keyboard/controller are checked. Chapter-tab
overflow remains available, and navigation leaves stored quest data unchanged.

Evidence: `Saved/Validation/Pressure-20261007-Final/QuestUI/User/Saved/Validation/QuestBoards/Pressure-02/Report.json`.

## Spark interaction and presentation

The interaction review passed 63 checks with 16 captures at 1920×1080 and
1600×900. It verifies eligible collection immediately opens the required choice,
back/pause cannot dismiss it, and a valid selection spends once and resumes.
Player profiles and preferences were checked for unchanged contents.
An initial visual review caught an invisible bubble despite component visibility
checks passing. A constant-color material comparison isolated depth rejection of
the billboard. Disabling depth testing on only the new objective material made
it visible. The final gold shader was restored, imported and captured again;
the existing blue player shield is unchanged. The gold shell uses the player's
48×56 pixel grid and bubble shape, and disappears when collection becomes valid.
Both the visible shell and its dropped state were inspected in the final review.

Final evidence: `Saved/Validation/AscensionRuns/Spark-Gold-VisibleFinalUser/Saved/Validation/Ascension/Spark-Gold-VisibleFinal/Report.json`.
The same directory contains `UI-1920-SparkWorld.png`,
`UI-1920-SparkShieldDropped.png` and `UI-1920-BranchChoice.png`.

## Release verification

Use `Scripts/build_evolutions_shipping.ps1` to associate the final clean source
revision with the Shipping archive. The package verifier records ZIP integrity,
runtime file hashes and SHA-256 in the build's `Saved/Validation/Shipping-*`
folder. Do not launch the packaged build automatically. Upload the verified ZIP,
checksum and matching patch notes to the designated Drive folder before moving
the previous release's files into `OLD`.
