# Lobby pixel finishing treatment and review

The October 8, 2026 lobby overhaul includes a reversible, world-only pixel
finishing prototype. It complements the authored native pixel density, physical
prop dimensions, projection, palette and lighting. It cannot correct those
properties in the source artwork.

## Runtime treatment

`URogueLobbyPixelComponent` belongs to the playable hero's existing camera. It
does not change the camera's angle, position, orthographic width or movement.
The selected default is **Untreated**, following the final D3D12/SM6 game
captures and movement review. Subtle and Coarse remain reversible development
comparisons.

| Treatment | Target horizontal cells | 1920 × 1080 cell | 3440 × 1440 cell |
|---|---:|---:|---:|
| Untreated | Full display resolution | 1 pixel; pass removed | 1 pixel; pass removed |
| Subtle | Approximately 640 | 3 × 3 display pixels | 5 × 5 display pixels |
| Coarse | Approximately 384 | 5 × 5 display pixels | 9 × 9 display pixels |

Cell width is rounded to an integer from viewport width. Both axes use that
same width, so complete cells are square and equal-sized. The camera maintains
horizontal FOV; scaling from horizontal viewport width preserves comparable
image-plane world coarseness on ultrawide screens. Integer rounding creates a
small resolution-dependent density difference. Border cells may be cropped by
the viewport, but their sample remains inside the active view.

The original `/Game/Art/Lobby/M_LobbyPixels` material uses one point-sampled
`PostProcessInput0` fetch in **Scene Color After Tonemapping**. Its source graph
is reproducible through `Scripts/import_lobby_pixel.py`. UE 5.8's SceneTexture
node performs the viewport-to-scene-input conversion; the custom expression
only chooses the square cell's sample center. It contains no multi-sample blur,
palette lookup, depth or normal fetch, temporal accumulation, or camera snap.

Canvas and Slate are composed after the world pass. Text, menus, interaction
glyphs and cursor retain their own display resolution. The pass is excluded
from the studio splash, title-menu opening, expeditions and established art
preview. Modal lobby menus can retain the treatment behind their sharp UI.

For development comparisons, use `r.Rogue.LobbyPixelMode 0`, `1`, or `2`, or the
launch arguments `-RogueLobbyPixel=Untreated`, `Subtle`, or `Coarse`. These do not
write player settings, progression or saves. The native tests exercise square
grid density, partial viewport edges, stable cell sampling and lobby isolation.

The project currently renders at 100% screen percentage without temporal AA.
Changing spatial upscaling, dynamic resolution, AA or the projection requires
new grid/motion review. A low-resolution world render with nearest enlargement
is a distinct rendering strategy and is not implemented by this finishing pass.
The post-process pass adds work to the full-resolution rendered scene.

## Actual game review

Root orchestration runs imports, editor builds and game instances sequentially.
The launcher rejects a simultaneous ProjectRogue editor or working build,
launches its audit hidden/offscreen, and uses a fresh isolated user directory.
Player files are hashed before and after each run.

```powershell
& Scripts/run_lobby_review.ps1 -EvidenceRoot Saved/Validation/Lobby-20261008 -Label Standard01 -Motion -Width 1920 -Height 1080 -TextScale 1
& Scripts/run_lobby_review.ps1 -Action Collect -EvidenceRoot Saved/Validation/Lobby-20261008 -Label Standard01
& Scripts/run_lobby_review.ps1 -Action Encode -EvidenceRoot Saved/Validation/Lobby-20261008 -Label Standard01

& Scripts/run_lobby_review.ps1 -EvidenceRoot Saved/Validation/Lobby-20261008 -Label Ultrawide13501 -Motion -Width 3440 -Height 1440 -TextScale 1.35
```

Labels are examples; use new labels for subsequent attempts to preserve earlier
evidence. The launcher defaults to D3D11/SM5 for comparison with earlier captures.
Use `-RHI D3D12` for the Shipping default D3D12/SM6 renderer; final validation
includes that renderer at standard and ultrawide resolutions. The selected RHI
is retained in `Process.json`. The default hardware adapter is 0. For a visual fallback, add
`-SoftwareRender`, which selects the Microsoft software adapter at index 1.
Never describe those fallback captures as hardware performance measurements.

The audit captures arrival, all eight interactable station approaches and their
real menus, and the ninth service through the pool. It exercises pool shoreline,
entry, cancellation, exit/re-entry, screen-coordinate Enter, departure fade,
expedition shader removal, zero-reward outcome and normal lobby return. It
checks camera and the active character/XP/obol/inventory/equipment/talent state.

Court, Campfire, Mirror and Pool each receive Untreated/Subtle/Coarse captures
from one paused world state. Eight ordinary 1/15-second initial ticks settle
the lobby, and five ordinary ticks settle the camera-relative light selection
after each new comparison or station approach. Each view uses the same world clock, lighting,
actor frames, position and focus across its three treatments. Compare edge
stability, thin weapons, silhouettes, ornaments, light pools and water highlights.
Development Editor audits finish outstanding asset/shader compilation and flush
renderer resources before those initial ticks. They check the seven lobby
material shader maps explicitly, so fixed simulation time cannot capture a
cold compiler's temporary black/fallback floor or inactive finishing pass.

Motion review uses real keyboard input and production movement/collision for
the same square route. The world advances one normal 1/15-second tick, then
pauses while renderer readback completes. Later treatments begin at later
absolute animation phases; the raw per-frame path/time records document that
limit. Optional reduced frame counts must remain divisible by four for an even
four-direction route. Encoded videos contain the unretouched raw frames.

`Scripts/summarize_lobby_pixels.py <capture-folder>` reads the twelve comparison
PNGs and measures exact RGB uniformity in the expected complete output cells.
It excludes the top and bottom HUD bands and writes `PixelGridMeasurements.json`.
Small world labels may reduce the uniform fraction. This measures whether the
rendered grid is present; visual acceptance, UI readability and motion still
require inspection.

## Hardware timing

Use fresh labels for separate hardware-only runs without screenshot readbacks
or the capture's fixed clock:

```powershell
& Scripts/run_lobby_review.ps1 -EvidenceRoot Saved/Validation/Lobby-20261008 -Label GPU1080p01 -GPUProfile -RHI D3D12 -Width 1920 -Height 1080
& Scripts/run_lobby_review.ps1 -EvidenceRoot Saved/Validation/Lobby-20261008 -Label GPUUltra01 -GPUProfile -RHI D3D12 -Width 3440 -Height 1440
```

The dedicated profile keeps the same paused world and camera. It measures
Untreated → Subtle → Coarse → Untreated, discarding 120 warmup render frames
after each switch and collecting 300 unique hardware GPU frame timestamps per
round. Its eight initial preparatory simulation ticks use the capture step;
the original live rendering clock is restored before measurement begins.
Disjoint timestamp records are discarded. It also requests `profilegpu`
dumps without opening the GPU profiler UI.

The report records adapter/vendor identity, timestamp availability, mean,
median and p95 total GPU-frame duration. Incremental medians compare each
treatment with the average of the two baseline medians. These are **whole-frame
GPU differences**, not isolated material-pass timestamps. Retain the profiler
log and sampling limitations, including Development Editor overhead. Actual
results belong in the milestone validation record; graph simplicity is not a
performance measurement or a shipping frame-rate guarantee.

## October 8 final results and choice

The final evidence is under `Saved/Validation/Lobby-20261008`. `Standard03`
renders 1920 × 1080 with reading scale 1; `Ultrawide13501` renders 3440 × 1440
with reading scale 1.35. Both use the production D3D12/SM6 renderer on the NVIDIA
GeForce RTX 3090 and pass with zero audit failures. Each includes four settled
comparison triplets, all nine service menus, the pool transaction and 180 raw
motion frames (60 per treatment). The native `Native03` run passes all fourteen
selected regressions, including the three pixel tests, actual court movement,
pool cancellation/modal guards, live services and existing opening/transition
checks. Each run leaves all sixteen protected existing player files unchanged.

The measured rendered square grid is present in every final treated still:

| Resolution | Subtle complete-cell RGB uniformity | Coarse complete-cell RGB uniformity |
|---|---:|---:|
| 1920 × 1080 | 99.9741% | 99.9545% |
| 3440 × 1440 | 99.9750% | 99.9606% |

These values apply to each of Court, Campfire, Mirror and Pool, using the
reported world-only measurement region. They establish that the comparison is
rendered correctly, rather than establish a preferred visual treatment.

**Untreated is selected for normal play.** The quieter stone, native prop
clusters and warm local lights already provide coherent lobby art. In settled
stills and sampled walking frames, Untreated preserves the hero's face, hands,
spear edge and campfire companions, the mirror's bronze decoration, the thin
ritual circles and narrow water highlights. Subtle coalesces fine ground detail
but also breaks the thin circles into irregular steps and loses small character
features. Coarse removes more of those features and fragments the ornament and
water streaks. The same tradeoff is visible at both resolutions. Neither option
improves the final authored lobby sufficiently to enable it by default.

The bottom action prompt stays clear and unframed across all treatments.
Inspection of the nine ultrawide service menus at reading scale 1.35 found their
headings, controls, descriptions and currencies readable within the existing
layouts; the audit reports no text overflow. Menu artwork and frames retain
their established independent rendering. This review does not replace a wider
menu redesign or a comprehensive accessibility audit.

Pool stills use audit teleports followed by paused sampling. The character's
contact-shadow fixture can lag that teleport in these evidence frames; it is
not a reliable still-image test of normal walking shadows. The separate actual
walking sequence was reviewed for character grounding. Movement treatments use
the same route but different absolute animation phases, so dynamic fire, smoke
and idle frames are not synchronized across those sequences.

### Observed hardware GPU frames

`GPU1080p01` and `GPUUltra01` are separate D3D12/SM6 Development Editor runs on
the RTX 3090, without screenshot readbacks. Each of the four rounds contains
300 unique GPU-history records after 120 warmup rendering frames. Neither run
discards any disjoint timing records. All values below are milliseconds:

| Resolution | Untreated before median | Subtle median | Coarse median | Untreated after median | Bracketed baseline | Subtle difference | Coarse difference |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1920 × 1080 | 1.4887 | 1.6657 | 1.6460 | 1.5714 | 1.53005 | +0.13565 | +0.11595 |
| 3440 × 1440 | 2.2423 | 2.2752 | 2.2742 | 2.2428 | 2.24255 | +0.03265 | +0.03165 |

The 1080p untreated baseline drifts by 0.0827 ms across the run; the ultrawide
baseline drifts by 0.0005 ms. Round p95 GPU-frame durations range from
3.1867–3.4398 ms at 1080p and 3.9972–4.4344 ms at ultrawide. Mean and p95 values,
adapter identity and sample counts remain in each `Report.json`, alongside the
profiler request log.

These are **observed whole-frame differences**, not isolated material-pass
costs. Their nonmonotonic resolution relationship, baseline drift and frame
tails limit any inference beyond these two paused-scene runs. They establish
that the prototype ran on real hardware with a small observed median
difference here; they do not establish a cost for other GPUs, moving scenes,
Shipping builds or a promised frame rate. The chosen Untreated default removes
the pass and therefore does not pay its additional sampling cost.

The timing reader consumes `FRHIGPUFrameTimeHistory::PopFrameCycles`, whose
state advances once for each history record; it does not repeatedly read a
cached frame duration. UE 5.8's GPU profiler publishes one whole-frame statistic
through an exclusive branch. Log frame prefixes wrap `GFrameCounter % 1000`,
so a final prefix near `[690]` is consistent with approximately 1690 rendering
frames, rather than evidence of repeated samples.

For final review, use `Standard03` and `Ultrawide13501`. Earlier `Standard01`
and `Standard02` evidence is retained for diagnosis and is superseded: the first
exposed paused camera-cache sampling and the second exposed cold shader
readiness. Both fixture issues were corrected before the final runs.
