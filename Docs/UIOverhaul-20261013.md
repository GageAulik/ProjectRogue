# Approved UI integration — October 13, 2026

The approved subtle v8 Styx frame and the revised pixel banner are integrated
into the working `ProjectRogue` game. This implements the selected UI direction;
it does not complete the historical illustrated Spirit Wings overhaul.

## What changed

- Campfire uses the complete dark outer silhouette, common crimson heading,
  upright live icons in neutral diamond frames, and integrated selection buttons.
- Matching headings throughout preparation, services, choices and results use
  the common banner. Compact panels use restrained straight rails; button end
  ornaments keep their proportions while the plain center fits its label.
- Equipment, Dealer, Forge, Salvage, gear tooltips and result loot use the actual
  item rarity for the inner rim. Focus strengthens that same color. The equipped
  badge remains separate, with no floating focus-corner chevrons.
- Settings retains all nine categories and all existing controls. Consent,
  interaction keycaps, run inspection, quests and special choice drawers use
  the same frame vocabulary. Redundant nested choice frames and collection
  arrows on single-page collections have been removed.
- Button text reserves the fixed endcaps; the Salvage hammer sits inside its
  button face. Compact Reroll/Banish/Lock tiles use plain panel rails so their
  icons, charges and names remain clear.
- Ordinary equipment/power glyphs retain a 32×32 effective sample budget and
  padding. All five new frame textures use nearest filtering, no mipmaps,
  clamped edges and retained RGBA. Frame/banner art uses its authored clusters,
  rather than imposing the character world grid or a universal 32×32 grid.

The renderer uses explicit `Menu`, `Panel`, `Button`, `Slot`, `TraitDiamond`,
and `ProtectedPowerCard` roles in `RogueUITheme.h`. Actual full power-selection
paintings keep their original sources, complete UVs and state treatment.
Ordinary tall panels such as shrine offerings and blessing upgrades explicitly
request the panel role to avoid the legacy card-shape heuristic.

## Sources and boundaries

The five frozen PNGs and their measured crops are in
`ArtSource/UIOverhaul-20261013/Implementation/Assets` and `Asset-Manifest.json`.
The selected outer-frame reference remains
`ArtSource/UIOverhaul-20261013/Review/Campfire-Concept-v8-Subtle-Styx.png`.
Only the five new `/Game/Art/UIOverhaul20261013/T_*` textures were imported.
`Saved/Validation/UIOverhaul-20261013/AssetImport.json` records that import;
its import-time status is historical, not the current integration status.

Character animation sources, world art/camera, collision, gameplay values,
stable identities and saved progression are outside this UI change. The
initial integration retained the older live flame and stone hearth instead of
the approved concept's log-fed fire. The user identified that omission; the
versioned correction is recorded in `ArtDirection.md` under "Corrected concept
campfire" and `ArtSource/Campfire-ConceptV8-20261013`. Keiana retains the
stable `StyxWolf` identity and Hoplite retains `FallenHoplite`.

## Validation

Development Editor build succeeded after the visual spacing corrections; its
log is `Saved/Validation/UIOverhaul-20261013/Build-Final-Succeeded.log`.
The final isolated `Native02` run completed 37 tests with zero failures. Two tests
report expected warnings because their transient logic fixtures have no authored
lobby actors; rendered validation loads the actual authored lobby separately.
Native results are in `Native02/Report/index.json` beneath the same evidence root.

The final report is `Saved/Validation/UIOverhaul-20261013/Summary.json`:
**3,906 bounded render/interaction checks passed with zero failures**, producing
219 unretouched game screenshots. This count is the capture corpus, not a claim
that all 219 pictures were individually reviewed.

| Final run | Screenshots | Checks passed |
| --- | ---: | ---: |
| `UnifiedUI/UIOverhaul13Baseline01` | 24 | 630 |
| `UnifiedUI/UIOverhaul13Menus02` | 42 | 629 |
| `UnifiedUI/UIOverhaul13Rework01` | 37 | 791 |
| `UnifiedUI/UIOverhaul13Cleanup01` | 26 | 486 |
| `UnifiedUI/UIOverhaul13Polish02` | 27 | 773 |
| `UIOverhaul-20261013/Settings02/Standard` | 17 | 170 |
| `UIOverhaul-20261013/Settings02/Small` | 17 | 170 |
| `UIOverhaul-20261013/Settings02/Wide` | 17 | 170 |
| `UIOverhaul-20261013/Launch02/Fresh` | 12 | 87 |

These paths are beneath `Saved/Validation`. Each unified run has `Report.json`
and a `Review.html` gallery. Settings/Launch have `Summary.json` with the exact
capture/report path inside the isolated user directory.

The captures cover ordinary and enlarged text at 1920×1080, 1280×720,
1600×900 and 2560×1080, including live Campfire/fire, all character previews,
pending Forge, future-roster paging, equipment/rarity, service transactions,
power/upgrade/Evolution choices, talents, quests, world choices, run inspection,
results states, Settings categories and first-launch consent. The new textures
are checked as actual loaded rendering resources, not just source filenames.

`VisualReview-Initial.md`, `VisualReview-Final.md` and `Settings-VisualReview.md`
in the evidence root record precisely which images reviewers opened. Initial
review found long labels crowding endcaps, the Salvage hammer touching its cap,
and oversized power-action endcaps. All three were corrected and closed against
fresh captures. Initial `Menus01`/`Polish01` retain the earlier evidence;
`Settings01/Standard` was cancelled before captures and is not a passing run.

These are automated checks and bounded visual reviews, not exhaustive viewport
coverage, human controller-hardware testing or gameplay/balance certification.
The existing Settings display-preview logic has native coverage; its separate
revert dialog was not added to the screenshot matrix for this art change.

`Scripts/ui_overhaul_state_guard.py` keeps the original 147-file protection
baseline. A supplemental baseline, created before native/render testing,
protects 34 additional real-user-profile, telemetry and title-art files; it
does not retroactively certify the earlier import period for those 34 files.
Both baselines are unchanged after validation: 181 protected files in total.
All five frozen PNG hashes also match. Runs use isolated user
directories and disposable profiles; they do not exercise transactions against
the user's normal save.

## Black background correction after user review

The first implementation incorrectly used a shared charcoal fill despite the
approved concept's black interior. The user rejected charcoal gray explicitly.
`RogueSelectionStyle::PanelFill` is now opaque black for menu, panel, button,
equipment-slot and trait wells. Independent minimap/loot-label backgrounds also
use black with their existing opacity; timer/progress bases and the scarcity
review backdrop follow the same rule. Painted artwork, firelight, rarity colors
and text remain intact. The review gallery uses black too. This is now a standing
rule in `ArtDirection.md`.

The editor rebuild succeeded (`Build-BlackBackground-Succeeded.log` in the
original evidence directory). The separate follow-up run
`Saved/Validation/UnifiedUI/UIOverhaul13Black01` produced 26 screenshots and
passed all 486 bounded checks. Campfire, Equipment and Settings were visually
reviewed; selected empty interior rectangles changed from RGB 22/25/29 to
RGB 0/0/0 throughout. Exact image names, sample rectangles and counts are in
`BlackBackground-Review.json` beside that run's `Report.json` and `Review.html`.
Both protection baselines still match all 181 files. The earlier capture corpus
above records the earlier charcoal implementation and is retained as history.

## Running this revision

`Play-Working.bat` launches this checkout and its compiled game module. Existing
packaged builds are separate and were not rebuilt by this UI integration.
Browser/mobile preview hosting is not part of this implementation.
