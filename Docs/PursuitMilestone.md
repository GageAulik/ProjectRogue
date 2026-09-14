# Pursuit milestone — 0.8.0-pursuit

This pass makes the spear a true melee weapon, adds distinct XP crystal values, keeps abandoned enemies in the encounter, and increases elite and final-Warden difficulty. It continues in the existing project without a new shareable package or a save-format change.

## Melee and build identity

The Hoplite releases a terrain-blocked capsule thrust after its animation windup. The rounded tip is part of its stated reach. Extra projectiles become additional strikes in a short sequence; movement is never locked and dodge/death cancels remaining strikes. Targets can be struck once per strike. Pierce extends full-damage cleave capacity; chains add secondary targets, chain retention controls their damage, and range/speed bonuses extend bounded melee reach. Area changes both reach and width. The runtime profile supplies actual values to the gear preview, build panel and copied run report.

Bow sprites track their actual projected heading through chain turns. Staff effects remain upright. Original imported thrust, physical-impact and arcane-impact sprites accompany distinct bounded impact sounds. Cosmetic effects share the existing pooled renderer and respect the effects setting; essential enemy warnings have their own pause-aware thin sigils.

During levels 2–4, a character without its foundation receives one foundation offer alongside two ordinary choices: Rend for the Hoplite, Ricochet for Atalanta, and either Asphodel Legion or Shades of Styx for Hecate. Nothing is automatically granted. Owned schools and eligible dependent powers gain modest selection weight later. Rank, rarity, prerequisites and duplicate-choice rules remain authoritative.

## Rewards and pursuit

See [ExperienceAndSites.md](ExperienceAndSites.md) for the five XP tiers, weighted distributions, independent XP random stream, targeted final-boss collection and shrine visibility safeguards. Rendered verification reproduced a concrete disappearance after world rebasing: stationary render proxies were left at their old coordinates. The manual actor shift now updates those render transforms, and all seven site types render after rebasing. Interaction prompts avoid the timer, chapter, announcement, objective and lower HUD regions.

See [EncounterPacing.md](EncounterPacing.md) for exact elite/Warden tuning, safe reward timing and pursuit rules. Pursuit relocates the original living actor only after sustained straight travel leaves it safely out of view behind the hero. Health, damage-over-time ownership, statuses, boss phase and cooldowns remain on that actor. It does not create kills or rewards. Re-entry is bounded, terrain checked and postponed during committed attacks, local trials, pauses and the safe victory window. Short retreats and circling remain viable.

## Deferred character progression

A persistent overall level for each character, possibly capped at 50, is reserved for a later design discussion. Its rewards, purpose and relationship to account progression are undecided. This pass adds no persistent level, stat reward, currency or save field. Existing character IDs and separate character profiles already provide a suitable ownership boundary; the temporary run level remains independent.

## Artwork and verification

The original PNGs are under `ArtSource/Pursuit`. `provenance.json` records both complete prompts and the built-in image-generation mode. The RGBA pixels and alpha were imported unchanged; runtime UV rectangles use measured silhouette bounds. `Scripts/import_pursuit_art.py` imports them into `/Game/Art/Pursuit` with nearest filtering and no streaming/mipmaps.

Validation results must be recorded after executing the final code. Automated fixture screenshots and stress scenes are separate from normal-rule full runs and human playtesting. Before/after save hashes use `Saved/Backups/BeforePursuit/manifest.json`; preserve the earlier friend ZIP.

### Delivery status — September 11, 2026

The user explicitly authorized local activation and testing. The current editor game module compiled successfully; all 50 native tests passed. The final rendered audits passed 270 checks each at 1600×900/default text and 1920×1080/1.35 text, with 18 fresh screenshots each. Four normal-rule starter scenarios completed in victory; the Warden lasted longer in each than in the prior matched-seed runs. These are bot observations, not human balance feedback.

The two original textures imported successfully with zero commandlet errors or warnings. All seven saved profiles still match their recorded byte counts and SHA-256 hashes; the existing friend ZIP retains SHA-256 `0AA4DB4C618D892054217F6C6BF6C4AAD302D8DA4F9756D90CB77AB37841E5DB`. No new shareable package was created. See [Validation-Pursuit.md](Validation-Pursuit.md) for results and limitations.
