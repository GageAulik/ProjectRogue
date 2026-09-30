# Spellcraft — 0.16.1-spellcraft

September 15, 2026. This milestone implements the user's approved eight spell-effect concepts, subsequent Fault Line and Cinder Trail corrections, basic-attack presentation changes, and build-inspection cleanup. The authorized scope is preserved in [SpellEffectCleanupPrompt.md](SpellEffectCleanupPrompt.md).

Implementation, native tests, final UI verification, and packaged spell-effect verification are complete. The tested Windows release is recorded below; subjective acceptance of the revised artwork remains with the user.

## Implemented changes

| Effect | Result |
| --- | --- |
| Ember Fan | A connected yellow-orange cone with its narrow end at the cast origin and its direction aligned to the attack. |
| Cinder Trail | Low dark-red embers and scattered small flames, animated through four frames into fading embers. Movement places anchored patches at reduced frequency. |
| Fault Line | A separate horizontal, tapered fissure source with branching cracks. It reveals from the captured origin along the advancing attack front. |
| Granite Ring | A complete stone circumference expanding on the world ground plane, centered on its captured cast position. |
| Moon Scythe | A silver-white crescent with lilac edges and a violet wake, oriented to the close-range sweep. |
| Pestilent Bloom | The approved purple-flower and olive-growth identity retained in a low stationary patch. |
| Frozen Spikes | A separate 0.45-second frost warning followed by an upright crystal eruption. |
| Searing Brand | Compact molten cuts displayed on the target of the actual critical-hit proc. |

Live ground effects update persistent pooled renderers instead of emitting duplicate artwork repeatedly. Origins remain fixed when the hero moves, translate on world rebasing, pause in menus, and clear with the run. Upright patches and crystals use the shared camera-depth ground clearance so their lower edges remain above opaque floors without changing their apparent anchors. Reusing a renderer resets material and sorting state. The approved camera remains pitch −50°, yaw −45°.

The first runtime Fault Line was rejected as stretched and rectangular. Its initial atlas cell remains for provenance, but production now uses `FaultLine-v2.png` and reveals the source without the former diagonal shear. The first Cinder implementation was rejected as too dense and intense. Its dedicated replacement uses shorter, dimmer flames and an ember phase; production no longer samples the original fire-patch cell.

Cinder patch centers are now spaced at 150% of the actual radius, capped at 110 world units. Common ranks one through three use 81, 90, and 99 units between centers, compared with the earlier 37.8, 42, and 44. Adjacent damaging footprints retain light overlap. This correction leaves damage, tick interval, burning, radius, and duration unchanged. Standing still does not replenish patches, blocked paths and teleport gaps are not painted, and a shared damage clock prevents overlapping patches from multiplying damage. The live budget remains 64 patches. Ranks and specializations affect size, persistence/length, damage, and tick interval as described in [PowerMasterySystem.md](PowerMasterySystem.md).

Stone Ward rocks remain intact on their counterclockwise orbit. Each rock tracks a repeat-hit interval separately for each enemy; terrain and swept collision still apply. Living Stone shortens that interval and retains its maximum-health benefit.

Every third successfully released Hoplite basic attack is a traveling spear, replacing that melee strike. Weapon attribution, upgrades, critical hits, on-hit effects, and the existing fifth/sixth-attack mechanics remain part of the same weapon sequence. Titan's Reach visibly scales affected basic-attack projectiles with their collision coverage once. Staff shots use authored spell art instead of the generic stone/dot appearance. Keiana's sword-swing artwork sits slightly farther forward while the damaging melee reach remains unchanged.

New power, weapon-power, and helm icons use an effective 32×32 sampling grid from the preserved original atlas. Diamond-framed icons are clipped and fitted to their interior. The Tab build screen supports hover inspection for acquired powers, the free weapon power, passives, and weapon upgrades, using current ranks, effects, and upgrade information. Long tooltip content supports scrolling and bounded placement. Final rendered UI checks are recorded separately below.

The six acquired-power limit, free weapon power, unlimited passive slots, account progression, and stable saved identities are preserved. This milestone does not replace the power-acquisition system or introduce ordinary-enemy bullet hell.

## Art sources and complete prompts

The user approved all eight original concepts. That approval establishes their visual direction; it does not imply approval of every runtime revision. Original concept and production PNGs remain unchanged on disk. Runtime sampling, alpha thresholds, animation, and measured regions determine their in-game presentation.

| Source | Complete generation prompt / provenance |
| --- | --- |
| [Eight approved concepts](../ArtSource/Concepts/SpellEffects-20260915/README.md) | [All concept prompts](../ArtSource/Concepts/SpellEffects-20260915/GenerationPrompts.md) |
| [SpellEffects.png](../ArtSource/SpellEffects/SpellEffects.png), 1774×887 | [Production atlas prompt](../ArtSource/SpellEffects/GenerationPrompt.md) |
| [FaultLine-v2.png](../ArtSource/SpellEffects/FaultLine-v2.png), 1536×1024 | [Fault Line correction prompt](../ArtSource/SpellEffects/FaultLine-v2-Prompt.md) |
| [CinderTrail-v2.png](../ArtSource/SpellEffects/CinderTrail-v2.png), 2172×724 | [Cinder Trail correction prompt](../ArtSource/SpellEffects/CinderTrail-v2-Prompt.md) |
| [Existing MasteryIcons.png](../ArtSource/Mastery/MasteryIcons.png) | [Original icon-generation prompts](../ArtSource/Mastery/GenerationPrompts.txt); its source is preserved while runtime sampling changes. |

Imports are implemented in [import_spell_effects.py](../Scripts/import_spell_effects.py) and [import_power_icon_sampling.py](../Scripts/import_power_icon_sampling.py), with [import_spell_cleanup.py](../Scripts/import_spell_cleanup.py) coordinating them. Runtime spell textures and their material are under `Content/Art/SpellEffects`. The icon material is `Content/Art/Mastery/M_UIIconPixel32.uasset`. Existing projectile and weapon art is reused where appropriate; this pass does not claim newly generated replacements for every weapon sprite.

## Completed verification

- **Native03:** 158 tests passed, zero warnings, zero failures, zero skipped. Report: `Saved/Validation/Mastery/SpellcraftNative03/index.json`. Coverage includes power and weapon behavior, repeat-hit timing, Cinder spacing/overlap/lifecycle, VFX projection and pooling, tooltip calculations, and existing progression regressions.
- **Copied-profile verification:** all five v6/v8/v9/v10/v11 fixtures passed preservation, exact backup, unchanged input, and save/reload checks. Report: `Saved/Validation/Mastery/SpellcraftNative03-CopiedProfiles.json`. Tests use isolated copies; they do not modify the player's live profile.
- **Editor03 spell render:** 148 checks passed, zero failures, 20 captures at 1920×1080. Report and PNGs: `Saved/Validation/SpellEffects/Editor03User/Saved/Validation/SpellEffects/Editor03/`. This covers actual gameplay-driven casts, fissure/ring progress and direction, sparse Cinder movement, Frozen Spikes warning/eruption, Stone Ward impact, the third spear release, ordinary/enlarged staff bolts, and Keiana's sword swing. The final eight-effect overview is explicitly presentation-only.

Automated geometry checks and captured images do not prove subjective visual approval. Earlier rejected art and earlier validation runs are not the final acceptance evidence. This milestone has not independently established a new full-run balance win rate.

## Final UI verification

**SpellcraftShippingUI02:** 6,330 checks passed, zero failures, and 144 captures from the final Shipping executable. The 24 scenes cover 1280×720, 1600×900, and 1920×1080 at both 100% and 135% text size. Report and images: `Saved/Validation/Mastery/SpellcraftShippingUI02User/Saved/Validation/QuestMastery/SpellcraftShippingUI02/`.

Actual pointer movement verifies all six equipped powers, the free weapon power, passives, and weapon-upgrade tooltips. Panels stay within the viewport and leave the power icons accessible. Human review covered the smallest enlarged-text layout, normal 1080p layout, grayscale quest states, and live blessing-card diamonds. Whole glyphs fit inside their diamond borders without neighboring atlas art or square backing. The choice screen and its inspector consistently identify Passives, Power Upgrades, and Weapon Upgrades.

The first editor UI pass caught two text-fit issues and a cropped staff glyph. The final version gives the blessing subtitle more vertical room, shows one full-height overview card per page at 720p or enlarged text, and fits each diamond glyph using its measured occupied bounds. Earlier failed captures are preserved as iteration records and are superseded by the final packaged report.

## Shipping package verification

The final Windows x64 Shipping compile, cook, stage, and archive succeeded. Build log: `Saved/Logs/Spellcraft-ShippingBuild02.log`. The release includes the final choice-label correction; the earlier candidate is preserved separately under `Saved/FriendBuild/Spellcraft-Candidate01`.

- Playable folder: `Releases/ChroniclesOfStyx-0.16.1-spellcraft-Windows-x64/`; open `Play.bat` or `ProjectRogue.exe`.
- ZIP: `Releases/ChroniclesOfStyx-0.16.1-spellcraft-Windows-x64.zip`, 457,000,486 bytes (about 457 MB).
- Expanded size: 606,896,005 bytes across 34 runtime files.
- SHA-256: `94cde63403523ba3ac7c396a82c5bb16b3ca83300b4c77ea016e8acfb6d6d953`.
- Package report: `Saved/Validation/Spellcraft-Package.json`. ZIP CRC and per-file hashes verified; required runtime prerequisites and notices are present. No player saves, source code, debug symbols, logs, or development metadata are included.

**ShippingFinal01 spell render:** 148 checks passed, zero failures, and 20 captures directly from the bundled release executable. Report and PNGs: `Saved/Validation/SpellEffects/ShippingFinal01User/Saved/Validation/SpellEffects/ShippingFinal01/`. The final Cinder Trail capture was inspected for its sparse flame placement, low height, ember phase, and floor contact. The production materials load successfully in the cooked game.

Representative final game captures:

- [Restrained Cinder Trail](Images/Spellcraft/CinderTrail.png)
- [Branching Fault Line](Images/Spellcraft/FaultLine.png)
- [Diamond icons and upgrade categories](Images/Spellcraft/BlessingDiamondFrames-1080p.png)
- [720p tooltip with 135% text](Images/Spellcraft/PowerHover-720p-135.png)
