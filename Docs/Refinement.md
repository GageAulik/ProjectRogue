# Presentation refinement

This document describes implemented behavior and how to reproduce the focused checks. It does not claim a passing build, rendered run or package. Historical reports in Validation-UIPolish.md and Validation.md remain evidence for their own dated revisions.

## Visible changes

- Gift cards use eight god-specific panes and large illustrated deity names, explicit rarity, whole-card hover/click targets, and left/right + Enter focus. Numeric selection remains available. One accepted input cannot spill into a queued offer before its cards render.
- Each character retains one continuous 60-node tree with unchanged ownership, prerequisites and keystone exclusivity. Opening uses 85% graph zoom. One Fit Tree button, scrolling and dragging replace branch subdivision controls and the large navigation toolbar. F/Home/Q/R remain available. Imported square frames and readable locked subjects preserve the class-colored blurred backdrops.
- Fifteen ordinary equipment bases and six named relics have stable distinct art, including four weapon identities per character family. Filtering, comparison, protection, salvage and forging use the existing item data and operations.
- The sanctuary floor/props and animated warm, cyan and violet fire/portal strips use original raster artwork. Trial boundaries use twelve candle-and-flame pairs. Ambient frames stop during run choices/pause and remain tracked through streaming and rebasing.
- All 52 divine powers have authored school-specific cosmetic mappings. Eight animated effect sheets feed a bounded 160-sprite renderer; actual damage, cooldowns and warning coverage remain in their gameplay paths. [VFXAudit.md](VFXAudit.md) records every trigger/composition.
- Overhead bars are red for enemies and green for the hero/allies. A timed ally displays the lower of health fraction and remaining-duration fraction, so a healthy temporary ally also drains toward expiry. Bars avoid menu panels and screen-edge fragments.

Current v5 character/account saves remain in ProjectRogue_Profile_02. This refinement does not reset talent purchases, change item rolls, migrate Profile_01 or change the equipment balance tables.

## Original assets and import

Fourteen new whole PNGs are preserved in [ArtSource/Refinement](../ArtSource/Refinement). [provenance.json](../ArtSource/Refinement/provenance.json) records original generation prompts and original/workspace paths. Generated alpha corrections, where used, are recorded with their source. Runtime UV measurements select the intended art without rewriting the source images.

| Source image(s) | Purpose |
| --- | --- |
| RefinementUI | Four talent frame states, eight deity wordmarks, small badges/ornaments |
| GodCards | Eight themed panes, four columns by two rows, in catalog school order |
| EquipmentVariants | Fifteen ordinary base icons and one loot satchel, four by four |
| SanctuaryFloor, SanctuaryProps | Illustrated sanctuary floor and measured decorative props |
| EnvironmentMotion | Four eight-frame strips: warm, cyan, violet and portal |
| VFXZeus, VFXAres, VFXDemeter, VFXPoseidon, VFXAthena, VFXArtemis, VFXHades, VFXHermes | Eight school sheets with directional, impact, area and cast/buff/trail sequences |

After compiling the editor target, run Scripts/build_refinement_art.py through Unreal's Python commandlet. It imports whole images to `/Game/Art/Refinement/T_<Name>` with nearest filtering, no mipmaps and clamped sampling, and creates M_RogueRefinement with texture-alpha × tint-alpha opacity. Saved/RefinementImportReport.json records imported assets. The retained twelve UI images and three desaturation materials still come from Scripts/build_ui_art.py; the HUD loads fifteen UI textures total after adding RefinementUI, GodCards and EquipmentVariants. Six named relics retain their original separate sheet. Frame-region measurements are recorded in [VFXFrameRegions.json](../ArtSource/Refinement/VFXFrameRegions.json).

## Focused rendered run

The opt-in URogueRefinementValidationSubsystem requires both `-RogueRefinement` and `-unattended`. It creates an explicit transient profile and compares source/package player-save and preference bytes before/after. It must never be repurposed to drive a real player profile. Run one Unreal validation process at a time.

Example from PowerShell, after building and importing:

```powershell
& "B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe" "B:/Rogue/ProjectRogue/ProjectRogue.uproject" /Game/Maps/ShoresOfStyx -game -unattended -RogueRefinement "-RogueRefinementScale=1.35" -RogueRefinementLabel=Editor1920Text135 -ResX=1920 -ResY=1080 -windowed -NoVSync "-ExecCmds=r.VSync 0,t.MaxFPS 0" -log
```

Use scale `1` with 1600×900 for the normal-size run, and scale `1.35` with 1920×1080 and 2560×1440 for large-text inspection. Keep the decimal flag quoted as one argument. To check the actual package, invoke `B:/Rogue/ProjectRogue/Packaged/Windows/ProjectRogue.exe` with the same validation/resolution flags after rebuilding it from the same source and assets.

Output is `Saved/Validation/Refinement/<label>/Report.json` and fresh PNG captures beneath the running source/package. The driver records actual viewport/render-target dimensions, engine frames, stress mean/P95 frame time, enemy/VFX counts, overhead-bar fractions and player-file comparisons. It checks card-body/corner targets, hover/focus, one-click acceptance, repeated-input rejection, all schools/rarities, tree fit/focus/locked purchase protection, art mapping, ambient/VFX animation and pause, trial candles, bounded cleanup and a terrain round trip. Equipment views and three before/drain/damage health-bar scenes support visual review. Allow about 60–100 seconds; explicit timeouts fail unfinished runs.

The fixtures fund legal talent paths, force offer quality, generate native sample items, emit cosmetic galleries, replenish crowd health/enemies and immobilize actors in the health-bar comparison scene. These are presentation and synthetic-load checks, not balance or human playtesting. Mouse and keyboard focus presentation is staged; screenshots still need human inspection for clipping, source fringes, legibility and visual quality. A package or import change requires fresh captures. Additional environments, directional character art, composed music and extended balance testing remain future work.
