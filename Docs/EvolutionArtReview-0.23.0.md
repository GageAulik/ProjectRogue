# Evolution art visual review — 0.23.0, September 30, 2026

This review uses actual 1920×1080 game captures at the unchanged gameplay camera,
beside the Fallen Hoplite and dense enemy groups. It is a targeted review of
sprite detail, atlas bleed, clipping, pivots and scale, not approval of all
combat behavior or all 58 branches.

Evidence root:
`Saved/Validation/AscensionRuns/EvolutionVisual01User/Saved/Validation/Ascension/EvolutionVisual01/`

Diagnostic contact sheets are in `Saved/Validation/EvolutionArtReview/`.
They contain unchanged screenshot crops at native scale. Their crop boundary
sometimes truncates a tall summon; full screenshots were checked to distinguish
that from an actual game defect.

## Findings requiring correction

1. **LamentShade detail was too coarse.**
   `ShadesOfStyx.ChoirOfLament-0001.png`, `-0008.png` and
   `ShadesOfStyx.SoulWeavers-0012.png`, `-0020.png` showed a block figure with
   about 15–16 occupied samples per body dimension. The 736×243 shared canvas
   spent most of its original 48-pixel budget on transparent attack padding.
2. **HadesWolf detail was too coarse.**
   `AlphaPack.MoonHunt-0035.png`, `-0050.png` and
   `AlphaPack.HoundsOfHades-0001.png`, `-0008.png` lost multiheaded silhouette
   detail in roughly 7-screen-pixel blocks. Its 510×204 padded canvas produced
   only about 19 samples in height.

The measured sampler now gives these bodies roughly 32 occupied samples in
height: LamentShade canvas 102×34 and HadesWolf canvas 85×34. Their standing
bodies remain below 48×48; larger canvas counts represent padding and attack
reach. No source PNG, crop, pivot or world size changed. All other forms retain
their existing detail budgets. The generator, runtime data, preview and art
guide document this exception. **365 source/sampler checks pass. Actual-game
rechecks of the two corrected forms passed in EvolutionVisual03 below.**

3. **Spark edge icon absent in first capture series.**
   `UI-1920-SparkMarker.png` and `UI-1600-SparkMarker.png` show the lower-left
   direction arrow without the vessel/flame icon. The world relic appears
   correctly in `UI-1920-SparkWorld.png`. The run log begins building
   `T_DivineSpark` only when the UI series starts; material/texture warmup is a
   suspected cause, not a confirmed fix. Repeat after readiness before accepting
   the yellow-outline marker. The 1600 marker shot also lacks streamed terrain,
   so it is not a valid whole-screen final visual reference.

## Confirmed observations in reviewed frames

| Actual screenshot files | Observation |
| --- | --- |
| `TidalWave.PoseidonsCharge-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Three complete turquoise sea horses visible at launch. Coarse detail fits nearby sprites; later horses are heavily occluded by enemies. |
| `Riptide.SerpentWake-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Recognizable original water serpent travels into the right-hand group. No atlas neighbor visible. |
| `Retaliation.BronzeAvenger-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Bronze/indigo guardian form appears and moves toward targets. Dense shades obscure much of its body. |
| `SacredGround.AthenasProcession-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Multiple distinct guardian forms around the hero; no rectangular material background. Small size and dark palette make them subtle among shades. |
| `AsphodelLegion.PhalanxOfTheDead-0008.png` (full frame), `AsphodelLegion.MyrmidonCharge-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Spear and shield-charge poses are distinct. Full screenshot contains complete helmets and spears; apparent top cropping in contacts was the diagnostic crop only. |
| `OssuaryArchers.BoneBallistae-0001.png`, `-0003.png`, `-0005.png`, `-0008.png`; `OssuaryArchers.RainOfTheOssuary-0012.png`, `-0020.png`, `-0035.png`, `-0050.png` | Bone ballista form has a recognizable bone bow and bronze frame. No visible atlas fragments; attack effects and crowd hide some lower portions. |
| `GraveCaptain.ColossusOfTheGrave-0001.png`, `-0003.png`, `-0005.png`, `-0008.png`; `GraveCaptain.StandardOfTheFallen-0012.png` (full frame) | Large armored colossus and raised blue standard fit their role. Complete banner/head in full frame, no source crop defect. |
| `SoulHarvest.ReapingHost-0001.png`, `-0003.png`, `-0005.png`, `-0008.png`; `SoulHarvest.FerrymansPassage-0012.png`, `-0020.png`, `-0035.png`, `-0050.png` | Scythe-bearing reaper and bronze spectral skiff are visually distinct. Skiff movement/pose changes remain recognizable amid occlusion. |
| `BirdSwarm.StymphalianFlight-0012.png`, `-0020.png`, `-0035.png`, `-0050.png` | Small white/cyan birds become visible after launch; no clipped wing ends in selected frames. Crowded backgrounds reduce readability. |
| `StoneWard.TitansBoulder-0012.png`, `-0020.png`, `-0035.png`, `-0050.png` | Brown boulder is visibly larger and distinct from ordinary green stones; no hard rectangular cutoff. |
| `StoneWard.MountainsEmbrace-0012.png`, `-0020.png`, `-0035.png`, `-0050.png` | Upright amber-cracked monoliths are distinct from rolling boulders and remain complete at several orbit positions. |
| `EmberFan.PhoenixDescent-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Recognizable orange phoenix with differing wing poses crosses toward enemies. No source clipping or excessive detail. |
| `EmberFan.BreathOfTyphon-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Bright directed fire reads clearly; small dragon form is difficult to separate from the fire and dense enemies. No confirmed material defect. |
| `CinderTrail.AshenPursuers-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Small orange forms at the player's feet are visible briefly; these stills do not establish whole-cycle silhouette readability. |
| `FrozenSpikes.GlacialColonnade-0001.png`, `-0003.png`, `-0005.png`, `-0008.png` | Upright blue ice forms appear at successive locations with clear tops. Some bases are occluded by enemies. |
| `UI-1920-SparkWorld.png` | Bronze vessel and flame are complete, appropriately small and coarse beside the hero, with a clear ground anchor. |

Thornlash HydraVines/LabyrinthOfThorns, FrostNova WintersCrown, and both
PestilentBloom branches were also inspected in early/late contacts. Vines and
purple flowers are visible, but enemy occlusion prevents reliable approval of
every custom head/body and endpoint from those samples. PestilentBloom is being
recaptured after separate runtime corrections.

No high-resolution source fallback, opaque atlas rectangle, neighboring pose
bleed or confirmed ground-anchor jump was observed in the reviewed unaffected
forms. This is limited to the listed samples; it is not proof that none occurs
elsewhere.

## Limits

- Selected native screenshots, not every frame of each clip, were reviewed.
- Dense stationary fixture enemies hide portions of short and dark forms.
- Combat art was reviewed at 1920×1080 normal effects only. Reduced effects,
  streaming transitions and real player movement need separate coverage.
- Sprite poses alone do not prove hit timing, target choice or complete return
  paths; runtime checks and normal play are separate evidence.
- Acceptance applies only to the listed original and follow-up samples, not all
  possible combinations, distances or animation frames.

## Corrected-capture verification

Follow-up evidence root:
`Saved/Validation/AscensionRuns/EvolutionVisual03User/Saved/Validation/Ascension/EvolutionVisual03/`

All three concrete art findings above are closed for the inspected conditions.

- `ShadesOfStyx.ChoirOfLament-0001.png`, `-0003.png`, `-0005.png`, `-0008.png`
  and `ShadesOfStyx.SoulWeavers-0012.png`, `-0020.png`, `-0035.png`, `-0050.png`
  now show recognizable faces, sleeves and wailing poses instead of the former
  large square blocks. Bodies remain coarse beside the player and enemies;
  there is no source-detail fallback or newly visible atlas neighbor.
- `AlphaPack.HoundsOfHades-0001.png`, `-0003.png`, `-0005.png`, `-0008.png`
  and `AlphaPack.MoonHunt-0012.png`, `-0020.png`, `-0035.png`, `-0050.png`
  show distinguishable multiheaded silhouettes and leg/pounce changes. The
  full `HoundsOfHades-0008.png` confirms complete silhouettes, including the
  upper heads that the diagnostic contact crop cuts off. No pivot/crop change
  was needed.
- `UI-1920-SparkMarker.png` and `UI-1600-SparkMarker.png` now show the complete
  bronze vessel and flame at the lower-left edge with a visible yellow
  silhouette outline. Both use coarse samples and both include terrain. The
  production material loader now requests the same one-time background shader
  cache as existing approved UI materials; the previous readiness check had
  waited indefinitely without requesting missing game shaders. Capture-only
  readiness and terrain refresh also prevent premature evidence shots.

`EvolutionVisual02` is retained as failed historical evidence: it captured only
Moon Scythe after a comma-filter parsing issue and stopped on Spark material
readiness. It is not the final visual reference.
