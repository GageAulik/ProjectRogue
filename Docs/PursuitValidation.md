# Pursuit milestone validation

The compact rendered driver is opt-in and requires an unattended game world. It never reads or writes the ordinary profile: startup and every scenario use transient progression. It snapshots existing profile and settings bytes, then checks them again at completion. It does not compile, package or launch itself.

After an authorized local build, launch the newly built game with:

```text
-game -unattended -RoguePursuitAudit -RoguePursuitLabel=1440p -RoguePursuitScale=1.0 -RogueRunSeed=80801 -windowed -ResX=2560 -ResY=1440 -nosound
```

Repeat with a fresh label and `-RoguePursuitScale=1.35` for larger text. The driver shares the Chronicle implementation but takes a separate, compact path; do not combine multiple audit flags. Use a real renderer for screenshots, not `-nullrhi`.

Artifacts are written under the executable's `Saved/Validation/Pursuit/<label>/`: `Report.json`, `Stress.json` and 18 screenshots. The report lists actual assertions, freshly written screenshot paths and imported texture/material diagnostics for the world sites. The scenarios cover:

- All five XP amounts, the measured atlas regions and matching subdued halos.
- All seven world-site kinds with the real ledger's nearby interaction prompt and fresh imported art. Used and failed variants are explicitly constructed presentation copies placed beside that real site; they do not claim to be earned encounter outcomes.
- Actual Hoplite melee releases and dodge cancellation, real staff attacks with maintained skeleton/ghost armies, and completed bow chains. Targets are deliberately durable and the melee/bow examples have explicitly assigned display stats so their animation and attribution can be inspected. These are separate from balance runs.

- The deadline scheduler's untouched Warden arrival; warnings from all three real phase state machines; imported warning sigils; pause behavior; recovery openings; the final boss crystal, ordinary level-up choices and safe collection window before the immutable victory report.
- Sustained director movement that repositions the same wounded pursuer outside the full view, preserves health and rewards, then lets it walk naturally into camera view.
- A bounded stress fixture with 160 high-health enemies, 24 high-health allies, 320 maintained projectiles and 512 XP records represented by the ordinary actor ceiling. It measures wall time between actual engine frames for up to 360 samples or eight seconds, excluding setup and screenshot holding. Mean and p95 frame intervals are end-to-end engine/render throughput observations, not GPU-only timing. Actual observed counts, samples and timing appear in `Stress.json`; no frame-rate claim is made before execution.

The melee screenshot is captured on a fresh damaging followup release after the separate dodge-cancellation assertion. Its attack pose and pooled effect renderer stay frozen through screenshot settling, so the short thrust effect cannot expire first. Manual combat steps advance effect ages; scene transitions clear the pool and restore normal ticking to avoid carrying old effects into the next gallery or freezing the stress sample.

The fixture has a 240 simulation-second / 300 wall-second timeout and exits nonzero if a check fails. The normal Chronicle summary/clipboard audit remains available separately and now drains the real post-boss collection window. The legacy smoke and Ascension drivers also drain that window rather than assume same-frame victory.

## Normal-rule bot

Use a separate process per character and seed:

```text
-game -unattended -RogueBalance -RogueBalanceCharacter=FallenHoplite -RogueBalanceLabel=Pursuit-80801 -RogueRunSeed=80801 -benchmark -fps=60 -nullrhi -nosound
```

Repeat for `Hecate` and `Atalanta`. The existing normal-rule bot changes no health, damage, duration or runtime values and equips only starter or actually earned items. The melee movement target is now derived from the hero's real reach and the enemy's radius; it no longer uses the ranged orbit that kept the spear out of range. It can pause movement briefly during safe followup strikes, but retains contact, hostile projectile and captured warning geometry avoidance. It dodges nearer actual melee danger rather than canceling combos simply for standing within spear reach. It resolves ordinary boon choices during post-Warden collection and bounds the attempt independently of the frozen final combat timer.

Balance output remains `Saved/Validation/ChronicleBalance/<label>/<character>/Report.json` with individual attempts and copyable playtest reports. A bot run is not a human playtest. Stress and synthetic gallery outcomes must not be used as evidence of normal progression or difficulty.

## Native regressions

Run the `ProjectRogue` automation suite against the newly built editor executable. The relevant focused groups include `ProjectRogue.Progression.ExperienceTierDistribution`, `ProjectRogue.World.TargetedFinalCrystalCollection`, the existing magnet ledger test, `ProjectRogue.Refinement.WorldSiteBodyVisibilityAndFallback`, and the new melee, pursuit and Warden collection tests. The world trial test now checks that an immediately completed guardian trial still secures its reward after the final boss crystal and normal choices finish.

This document is execution guidance. Completed results for the activated revision are recorded separately in [Validation-Pursuit.md](Validation-Pursuit.md).
