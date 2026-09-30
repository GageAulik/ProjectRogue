# Scarcity milestone — 0.19.0

## Scope and source of truth

The pass reduces equipment toward 10–20% of prior comparable totals, halves
ground gear visuals, removes all level-up healing, sharply bounds other repeatable
healing, adds a single Ambrosial Spring, and adds sixteen named items. The user's
follow-up explicitly preserves heart restoration amounts. Existing stable IDs,
saved equipment, weapon progression and six Power Scroll opportunities remain.

- [Player patch notes](PatchNotes-0.19.0.md)
- [Exact healing values](ScarcityHealing.md)
- [Spring placement and persistence](ScarcityObjective.md)
- [All sixteen item effects and integration](ScarcityItems.md)
- [Required art acceptance rules](ArtDirection.md)

## Loot policy

`RogueLootScarcity.h` centralizes random gear rates at 15% of their old values.
Ordinary gear chance divides by the ordinary-spawn difficulty multiplier; other
elite gear chance divides by elite frequency. This keeps increased crowd density
from restoring the former loot flood while existing rarity bonuses still apply.
Reliquary and random trial gear chances use the same 15% factor. The four designated
champions retain scroll-only rewards. The Warden and explicitly guaranteed costly
altar/burial/vault rewards retain their gear contract.

The 128-seed native budget comparison models 10,000 normal or 15,000 Host kills,
ten ordinary elites, eight chests, four random trials and four fixed rewards
(one Warden and three illustrative costly exploration rewards). It compares
each difficulty against its own previous expected kill/drop budget. This is a
loot simulation, not 128 completed combat playtests.

Hearts keep 15% Maximum Life restoration with their existing modifiers. Their
base drop chance is 0.02%, with a 3× elite multiplier and spawn-rate compensation.
Magnet, XP and obol rules remain unchanged.

## Art production and review

Original sources and complete built-in image-generation prompts are preserved in
`ArtSource/Scarcity/`. The first equipment sheet is retained as a rejected fine
study. `EquipmentIcons-Pixel.png` is the simplified production revision. Sixteen
measured, non-overlapping square crops from `RogueScarcityItemArt.h` replace the
initial equal-cell UVs: those cut the top of Gravetide Fang and Huntscar. Every
item uses the shared 32px UI sampler and matching 32px world sampling, a 0.76
centered fit, and rejection of alpha at or below 0.08. The crops preserve aspect
ratio, all silhouette tips and at least 12% clear display padding, with no
high-detail fallback during shader load. The alpha cutoff changes presentation
only; the original source pixels remain unchanged.

The Ambrosial Spring uses a measured 724×790 source region and foot anchor, an
aspect-correct 150-unit world height, and 64px sampling with fit 1. Its material
opts into the scenery lighting receiver and uses the shared silhouette ground
shadow. The menu header, both choice cards and off-screen marker use
`/Game/Art/Scarcity/M_UISpringPixel64` through `ARogueHUD::SpringIcon`: the same
64px grid, measured crop and alpha cutoff, with the established Canvas color
transfer and a centered 724:790 aspect fit. This replaces the full-resolution,
square-stretched menu draw and prevents high-detail fallback. Imports retain
nearest filtering and no mipmaps.

`ArtSource/Scarcity/ArtMeasurements.json` records the source hash and baseline
findings separately from the corrected `measured_crop_revision`. Static checks
confirmed sixteen non-overlapping crops, no lost silhouette or neighboring
pixels above alpha 0.08, at least four source pixels of crop padding, and at
least 12% display padding. These measurements were followed by the rendered
reviews below; numerical bounds alone were not used as visual approval.

`run_scarcity_visual.ps1` captures an actual rendered comparison against the four
existing Host helm icons at equal 64-unit display size, with 32/48-unit samples.
It also captures all 16 ground items, initial markers, streamed Spring, prompt,
two choices, enlarged text, consumed state, collection, equipped tooltip, forge,
dealer and salvage. All twelve scenes were captured and inspected in the actual
Shipping package at both 1600×900 and 1920×1080. Every new icon was compared at
32/48/64 logical UI sizes, including equal-size comparisons with existing helms.
Complete silhouettes, clear padding, readable smaller drops and a consistent
coarse detail level were confirmed. The Spring retained its source proportions
in the menu, marker and world. The frozen salvage review retains a prior forge
toast; it does not obscure the art, and this capture does not establish how long
the transient message remains during ordinary navigation.

Capture roots under `Saved/Validation/Scarcity/`:

- `ScarcityShip1600-01User/Saved/Validation/ScarcityVisual/ScarcityShip1600-01/`
- `ScarcityShip1920-01User/Saved/Validation/ScarcityVisual/ScarcityShip1920-01/`

Each contains twelve PNGs and `Report.json`: **105 passed, zero failed**.
The additional human-readable reviews are `VisualReview1600.md` and
`VisualReview1920.md`. Static captures do not establish animation or dynamic
lighting behavior; marker motion, streaming and reset behavior have native
coverage separately.

## Verification status

- Editor compilation passed (`Scarcity-EditorCompile05.log`).
- Shipping build/cook/stage/archive passed (`Scarcity-UAT.log`).
- **209 unique native tests passed**: the full run passed 208/209; the only
  failure was the older drop test's previous 1.25% / 45% expectations. Its
  updated, fixed-seed 20,000-ordinary / 2,000-elite integration test then passed
  in 0.25 seconds. Reports: `Saved/Validation/Mastery/ScarcityNative01/index.json`
  and `ScarcityNativeLoot02/index.json`. All eleven new Scarcity tests passed
  in the full run, alongside copied-profile, Power Scroll and existing combat
  coverage.
- The 128 paired loot-budget simulations produced 3,048 versus 17,466 gear at
  base density (**17.45%**), and 3,132 versus 25,655 at Host density (**12.21%**).
  The two new absolute budgets differ by 2.76%. These are budget simulations,
  not completed human runs.
- Packaged visual validation passed at both supported review resolutions.
- The Windows ZIP contains 34 runtime files, with CRC and SHA-256 verification,
  and excludes saves and development files. Manifest: `Saved/Validation/Scarcity/Package.json`.

All 27 matched autonomous attempts completed, across 17 case fixtures (fresh
fixtures include earned-progression retries). Final results are recorded in
`Saved/Validation/ScarcityBalance/AfterReview.md` and `Summary.json`, with the
three paired comparison files and all raw attempts retained beside them.

| Starting profile | Before | After |
| --- | --- | --- |
| Fresh and earned retries, two seeds | 18 defeats | 18 defeats |
| Configured intermediate, four heroes | 4 victories | 1 victory, 3 defeats |
| Configured veteran, four heroes, Host 0 | 4 victories | 4 victories |
| Configured veteran Hoplite, Host 5 | 1 victory | 1 victory |

The six pairs that completed both runs collected **115 gear versus 862 before
(13.34%)**. Individual completed-run ratios ranged from 9.22% to 21.90%; this
is an aggregate target, not a per-run quota. Shortened defeats are excluded from
that comparison. The five Host 0 pairs retained 96/656 (14.63%), and the Host 5
pair retained 19/206 (9.22%).

All after attempts reported zero diagnostic Life, invalid choice offers and
invalid acquisition changes. Every victory collected all six Power Scrolls,
acquired six distinct powers, and progressed the weapon separately. Actual
restoration across the 27 attempts was 752.08 Life: 636.88 from 13 heart
applications and 115.20 from other sources. Heart amounts remain unchanged;
before reports do not support a source-by-source healing comparison.

Fresh bots already lost before this patch, so these results do not demonstrate
that a previously winning fresh human must now lose. Loot and catalog changes
alter later random choices, and earned retries use the progression actually
earned in their preceding attempts. The Host 5 pair took less damage after the
patch; difficulty did not increase uniformly in every scenario. Human playtests
are still needed to assess feel and win rates. Maximum Life bonuses add empty
capacity, so subsequent healing can exceed incoming damage without any bonus
granting immediate Life.

Before-combat runs use the previously compiled gameplay module and isolated
profiles. The matrix covers every hero at fresh, configured intermediate
(character 15 / gear 6 / 20 quests), and configured veteran (50/20/100) progress.
The primary seed is 170218, with additional fresh-profile seed 40291 and a
veteran Hoplite rank 5 Host seed 91827. The bot uses physical scrolls and normal
eligible choices, without diagnostic Life. Its world-interaction policy cancels
optional sites, so Spring benefits and costly trial rewards are separately
verified through their native interaction tests. These are autonomous scenarios,
not human win-rate estimates. Before reports lack healing-by-source telemetry;
after reports add actual restoration totals and sources.

All validation uses disposable profiles. The release ZIP is
`Releases/ChroniclesOfStyx-0.19.0-scarcity-Windows-x64.zip` (465,903,303 bytes),
with SHA-256
`a453cc2dcef4be250f61fe4316267309f4c375cbd041cb2197063f2c50b43310`.
No normal player session was launched; unattended validation sessions exited
after their checks, and the player's real saves were not used.
