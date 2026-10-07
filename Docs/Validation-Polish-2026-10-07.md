# 0.27.0-polish validation — October 7, 2026

Engine: Unreal Engine 5.8.2; Windows Development Editor. All capture fixtures use
disposable profiles, isolated user directories and the production camera.
The unrelated editor remains running. No final Shipping game is launched.

## Source and native checks

`Saved/Logs/Polish-EditorBuild12.log`: final editor compile succeeded.
`Saved/Validation/PowerRetrofit/Polish-20261007-Final/Report/index.json`:
**25 passed, zero failures, warnings or errors**. This covers presentation,
refinement, audio, destination identity and full-viewport background placement.

The presentation regression compares actual earned damage, hits and releases
with full, reduced and disabled effects, including saturated pools, 60/120 Hz
updates, overlapping Stone Ward/Lightning casts, molten-river expiry, pause and
world rebasing. The expanded physical Stone-contact regression passed in
`Polish-StoneFinal02-20261007`, comparing actual contact damage/count with full
and disabled visuals, including its 48-unit fragment bound and twelve-fragment
display budget. The initial 1.1 end-scale exceeded that visual bound and was
corrected to 1.0; the failed candidate is retained. The renderer cannot discard
attacks. Earlier focused purchase,
required Evolution and quest checks passed 18/18 in `Polish-20261007-01`.

## Actual UI captures

`Saved/Validation/UnifiedUI/OriginalBaselineFinal04/Report.json`:
**508 passed, zero failures; 24 screenshots**. `Review.html` links the originals.
Coverage includes four talent trees, three individually clickable destination
pictures, locked entry, Power acquisition/upgrades, required Evolution choices,
quest progress/completion/Mastery, future chapter overflow, equipment, settings
and world prompts. Captures include 1920×1080, 1600×900 and 2560×1080, with
reading scales 1.0, 1.35 and 1.6. Quest keyboard focus remains distinct from the
selected objective. Non-action hit regions share cursor and click-sound filtering.

All twelve protected player files retain their exact bytes and modification
times. UI inspection does not spend obols, purchase talents or claim quests.
Cursor artwork states use a transient visual fixture; coordinate hit dispatch
is checked separately. Unattended captures do not certify human keyboard,
controller or audio-device operation.

## Authored artwork and imports

`DestinationArt02` passed 79 checks and captured each actual production map with
gameplay actors/HUD hidden. Original PNGs and their source/crop manifests are in
`ArtSource/DestinationUI`; the three imported textures have no import failures.
The destination catalog drives display, click identity and art loading. New
chapters still require their own authored portrait and prerequisite.

The adult-drapery talent source, prompt and import manifest are retained under
`ArtSource/AscensionMenus`. Its native 480×300 grid and existing 1440×900 display
size remain. Maintained minion art and original Evolution form sources are
unchanged. New code-native molten-river, thread and contour materials imported
successfully; their complete source remains in the importer.

## Non-summon catalog and stress captures

`Saved/Validation/PowerPresentation/Final/Review.html` composes the latest
accepted normal and invested sample for all **30 powers and 46 Evolution
branches**, retaining original frames and historical report failures. Normal
catalog coverage uses `PresentationNormal02-20261007` plus the ten corrected
family clips in `PresentationNormalFinal-20261007` (79/79) and final three Stone
clips in `PresentationStoneNormalFinal-20261007` (54/54).

Invested coverage uses `PresentationInvestedFinal-20261007` (76 clips, 1072
checks passed and three failed Funeral ownership setups), with those three
replaced by `PresentationFuneralInvested-20261007` (87/87). Its Stone family is
superseded by `PresentationStoneInvestedFinal-20261007` (93/93). Investment uses
maximum parent rank/rarity and legal compatible upgrade tracks; uncapped tracks
receive five purchases. Incompatible specializations are not claimed together.

Normal and invested contact sheets and selected full-size originals were
visually reviewed. Stone's former opaque impact pile is replaced by six readable
orbiting monoliths, small contact fragments and ground fractures. Compact
Lightning impacts, connected links, stable Bloom bodies and the molten river
retain the underlying enemy silhouettes. Bright Frost Nova, Sacred Ground and
overlapping Static Fields still merit human review. Short proc/projectile phases
can fall between compact sample times, so these captures do not certify every
animation phase.

`RoadMotionMax-20261007` and `RoadMotionReduced-20261007` each passed 57 checks.
They capture five seconds at 12/4 presentation frames per second (61/21 PNGs)
while the simulation runs at 60 Hz. Sixty-four synthetic overlapping patches
turn, stop and expire; both settings deliver the same 966775 damage and 23526
hits. These synthetic totals establish rendering independence, not game balance.

## Scope and limits

This is a presentation pass. It preserves damage, targeting, cooldowns,
fractional Evolution scaling and saved identifiers. It does not rebalance the
late Causeway population or resolve its documented CPU cost. Compact captured
samples establish catalog coverage, not all motion poses, full-run balance or
a GPU frame-rate guarantee. Human playtesting remains necessary.

Early failed attempts are retained: the shader-readiness fixture initially
waited before queuing compilation; a normal Wrath fixture seeded the wrong kill
condition and then held its cooldown; the first invested fixture requested
Legendary rarity for Common-only behavior upgrades; Funeral Rites initially
omitted its required supporting summon ownership. The corrected fixture acquires
Soul Harvest through the real Power Scroll transaction and holds its soul reserve
at zero so its own attacks do not contaminate the capture. These harness errors are
corrected rather than recorded as production balance failures. The rejected
flat-frame screenshots are superseded by the original ornate baseline above.
