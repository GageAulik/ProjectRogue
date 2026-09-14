# Chronicle validation method

Execution status: the six initial editor resolution/text-scale audits, four initial normal-rule starter attempts, final 41-test native suite, and final visible editor audit completed on 2026-09-11. The final gameplay DLL includes visible Warden arrival, toned warnings and window focus. An additional rendered-arrival assertion/capture remains uncompiled source and is not claimed as executed coverage. The user has deferred a new shareable build; no further compile, launch or packaging is required here.

## Rendered audit

`URogueChronicleValidationSubsystem` runs only with both `-RogueChronicleAudit` and `-unattended`, in a game world. Run it separately from the other validation switches. It refuses to combine itself with the gear, talent, refinement, UI polish, ascension, smoke or balance drivers.

Example editor-game arguments, appended after the project path:

```text
-game -unattended -RogueChronicleAudit -RogueChronicleLabel=Editor1600Normal -RogueChronicleScale=1 -RogueRunSeed=131071 -ResX=1600 -ResY=900 -windowed -log
```

Do not use `-nullrhi` for this audit: screenshots and actual HUD hitboxes are part of the evidence. If a future task requests packaged validation, the packaged executable accepts the same arguments except `-game` and the project path; packaging is outside the remaining scope of this milestone.

Run the following matrix, using a unique `RogueChronicleLabel` per invocation:

| Viewport | Reading scale | Suggested label |
| --- | --- | --- |
| 1600 × 900 | 1.00 | Editor1600Normal |
| 1600 × 900 | 1.35 | Editor1600Large |
| 1920 × 1080 | 1.00 | Editor1920Normal |
| 1920 × 1080 | 1.35 | Editor1920Large |
| 2560 × 1440 | 1.00 | Editor2560Normal |
| 2560 × 1440 | 1.35 | Editor2560Large |

The supplied resolution is verified against the actual viewport and render-target dimensions in `Report.json`. Labels do not establish resolution by themselves. Use distinct labels when repeating an editor check after a source change.

Outputs live under `Saved/Validation/Chronicle/<label>/`. The driver writes a JSON check report, PNGs, an `ActualAttribution.txt` export, and separately named `*-SyntheticBuild.txt` exports. A fresh screenshot must exist and be newer than audit startup. Exit status is nonzero on a failed assertion, report-write failure or timeout. The bound is 240 simulation seconds / 300 wall seconds; visiting every maximum-content build page intentionally takes longer than a small menu smoke test.

### What the audit exercises

- Imported health/stamina artwork and fonts at the requested text scale; full and partly depleted meters; encounter text, timer and the STYX area label. Each screenshot checks native text-overflow telemetry and logical-canvas containment.
- Unmodified walking speed, one stamina payment per dodge activation, movement and invulnerability for the Hoplite, Hecate and Atalanta in a synthetic clear lane.
- A real swept primary projectile, health-clamped overkill accounting, a summon-owned killing blow, duplicate dead-target rejection, actual incoming health loss, invulnerability rejection and a fatal Warden-labelled hit.
- The seeded six-chapter timeline and its recovery windows. The live encounter scheduler is advanced to the ordinary run deadline to spawn a Warden. A later, uncompiled source addition defines checks for untouched arrival visibility, camera-scaled separation, full-radius terrain clearance and the 2.4-second opening, plus `02b-Warden-ActualArrival.png` before gallery relocation. Those added rendered checks and that screenshot did not execute; the final native arrival regression supplies separate tested coverage.
- The actual Warden state machine at full, 60% and 30% health. Phase one shows a captured seal, phase two advances to the wake cone, and phase three shows the three-seal pattern. Anticipation, pause freezing, release recovery and actual boss-death victory/loot are checked. Health/time placement is synthetic setup, not evidence that a character survived a full run.
- Common skeleton and ghost foundations acquired through the real power API, real ally AI attacks, formation damage attribution and the shared army capacity.
- Defeat, victory and voluntary retreat summaries for the three characters. The stress builds use generated equipment, legal equipment-slot transactions and legal talent purchases; levels, currency, power opportunities and damage contributions are explicitly supplied test data. These builds test presentation and snapshot integrity, not obtainable strength within a normal fifteen-minute run.
- Every live page of Overview, Damage and Final Build through the real rendered hitbox centers, including previous-page navigation. Every page is captured and checked for text overflow, including long named effects and all selected talent descriptions at 135% reading scale.
- Copy Playtest Report through the actual button. The clipboard text must exactly equal the complete detached backend export; its previous text is restored immediately and never included in logs. The visible copied state is captured.
- Damage rows are unique and positive and sum to total damage; summaries preserve actual run ID/seed and character; incoming history stays within twelve hits and the final ten seconds. Repeated completion, late damage callbacks, returning to the sanctuary and later inventory/character changes must not mutate the completed report or award rewards twice.

### Visual review method

Zero overflow counters establish bounded layout, not visual quality by themselves. Inspect the full-resolution images for ornament intrusion, meter fill alignment, title/body spacing, all three Warden warning shapes, name/timer separation, and complete final-build descriptions. Text that is technically bounded can still be too small or too low in contrast. Any rendering or readability claim should identify the actual inspected capture set.

## Save and settings isolation

Unattended startup bypasses ordinary profile loading. Each fixture additionally creates an explicit nonpersistent profile with `CreateTransientProfile`; generated gear, purchases, deaths and rewards remain in that object. The audit snapshots existing profile slots, the v5 migration backup and Windows/WindowsEditor settings as bytes, then requires unchanged bytes at exit. Previously absent files must remain absent. Where the development project can be located, it checks both project and packaged Saved directories. No file is restored or overwritten to conceal a mutation.

The audit writes only its named validation artifacts. It does not exercise or claim coverage of a human profile migration. External before/after save hashes provide an additional check when packaging or launching through another host path.

## Normal-rule playthroughs

The separate `URogueBalanceSubsystem` uses actual gameplay ticks, enemy spawns, stamina, damage, pickups and offered powers. Run one process per character:

```text
-game -unattended -RogueBalance -RogueBalanceCharacter=FallenHoplite -RogueBalanceLabel=ChronicleFirst -RogueRunSeed=131071 -benchmark -fps=60 -nullrhi -nosound -log
-game -unattended -RogueBalance -RogueBalanceCharacter=Hecate -RogueBalanceLabel=ChronicleFirst -RogueRunSeed=131071 -benchmark -fps=60 -nullrhi -nosound -log
-game -unattended -RogueBalance -RogueBalanceCharacter=Atalanta -RogueBalanceLabel=ChronicleFirst -RogueRunSeed=131071 -benchmark -fps=60 -nullrhi -nosound -log
```

Use a fresh label when repeating a balance pass. `-RogueBalanceLabel` routes reports to `Saved/Validation/ChronicleBalance/<label>/<character>/`; omitting it preserves the earlier `Validation/AscensionBalance/<character>/` location. Fixed-step benchmark mode advances the normal simulation at 1/60 second per engine frame and can run faster than wall time. The reported maximum tick delta should confirm the intended step. No run-duration, health, damage or combat-stat override is used.

The Hoplite prefers spear/bleed powers. Atalanta prefers chaining and archery powers. Hecate runs two independent starter attempts: one favors skeleton formations and one ghost formations. Foundation acquisition times, maximum skeleton/ghost counts and source-attributed summon damage must be read before claiming army-build coverage. A priority affects the choice among actual offers; it does not grant a missing power.

If no starter attempt for that character reaches the Warden, one additional attempt may equip only equipment earned in those baseline runs and spend only their recovered currency through normal sanctuary APIs. It is labelled `earned_after_baseline_runs` and must be reported separately. Reaching the deadline is not equivalent to winning. Death remains a valid observed outcome. A surviving attempt has up to ten additional simulation minutes to resolve the boss before an explicit timeout result.

The bot approaches visible combat, gathers nearby pickups, and avoids live warnings. Warden avoidance uses captured seal centers, the wake cone, and Soul Tithe's safe passage. Hostile projectile detection uses its gameplay flag, not sprite color. This is a repeatable agent policy, not human playtesting or an optimal build search.

Each attempt writes compact JSON plus `*-PlaytestReport.txt` from the same frozen report shown to players. JSON includes actual run seed, duration, outcome, level, kills, recovered gear/currency, minimum health, dodge/choice counts, army peaks, first boss time, minimum boss health, maximum Warden phase, an observed attack mask (bits 0/1/2 = seals/tithe/wake), and actual incoming/outgoing damage from the backend. The older sampled `observed_health_loss` field remains a lower bound if healing and damage coincide; use `actual_damage_taken` for recorded health loss.

## Observed results — 2026-09-11

The first and final gameplay editor builds succeeded (`Saved/Logs/Build-Chronicle.log` and `Build-Chronicle-Final.log`). The initial Warden native fixture failure was corrected. `Saved/Validation/ChronicleNativeFinal/index.json` records **41 succeeded, zero succeeded-with-warnings, zero failed and zero not run**, in 10.494 seconds. The successful tests include `ProjectRogue.Encounters.SeededChaptersAndRecovery`, `WardenPhasesWarningsAndSafety`, and `WardenVisibleArrivalAndBlockedRetry`. Thus the final visible-arrival behavior and blocked-spawn retry were exercised natively.

### Completed rendered checks

| Report label | Actual viewport / render target | Reading scale | Passed | Failed | PNGs | Simulation time |
| --- | --- | --- | --- | --- | --- | --- |
| Editor1600First | 1600 × 900 / 1600 × 900 | 1.35 | 1,305 | 0 | 196 | 136.514 s |
| Editor1600Normal | 1600 × 900 / 1600 × 900 | 1.00 | 1,233 | 0 | 184 | 130.629 s |
| Editor1920Normal | 1920 × 1080 / 1920 × 1080 | 1.00 | 1,233 | 0 | 184 | 130.629 s |
| Editor1920Large | 1920 × 1080 / 1920 × 1080 | 1.35 | 1,323 | 0 | 199 | 140.876 s |
| Editor2560Normal | 2560 × 1440 / 2560 × 1440 | 1.00 | 1,233 | 0 | 184 | 130.629 s |
| Editor2560Large | 2560 × 1440 / 2560 × 1440 | 1.35 | 1,305 | 0 | 196 | 138.827 s |

Evidence: the six `Saved/Validation/Chronicle/<label>/Report.json` files above, completed between 20:32:42 and 20:41:14 UTC. Their combined totals are 7,632 passed checks, zero failed checks and 1,143 fresh PNGs. Page counts vary slightly with actual font metrics at each resolution. Every report includes per-page overflow/readiness checks, actual copy-button dispatch, frozen snapshots, file-byte preservation and screenshot freshness. The first label is the enlarged-text run, despite not containing the word “Large.” The final visual signoff below identifies the reviewed captures.

These six results predate the final gameplay changes. A subsequent visible editor run, `Saved/Validation/Chronicle/EditorVisibleFinal/Report.json`, completed at 20:48:53 UTC with **1,305 passed / zero failed**, 196 fresh PNGs, and 136.626 simulation seconds. Its actual viewport and render target were both 1600 × 900 at reading scale 1.35. It ran the final gameplay DLL containing visible Warden arrival, toned warnings and `ShowWindow`/`BringToFront` behavior.

The rendered driver used in these completed runs moves the Warden into its phase-gallery position after checking that it spawned. The extra untouched-arrival assertions/capture were saved at 20:45:25 UTC, after the final gameplay compile began. Automatic approval review rejected the additional compile under the user's no-build preference, and it was not retried. Those source-only additions are therefore excluded from the rendered pass totals, and no `02b-Warden-ActualArrival.png` is claimed. The successful native `WardenVisibleArrivalAndBlockedRetry` test is the executed arrival-specific regression. The optional extra rendered checks are deferred until a future authorized compile, not required unfinished work for this milestone.

### Final visual and file-preservation signoff

The integrating agent inspected these full-resolution captures under `Saved/Validation/Chronicle/EditorVisibleFinal/`:

- `01-HUD-FullMeters.png` and `02-HUD-LowMeters-Encounter.png`.
- `03-Warden-Phase1-Warning.png`, `03-Warden-Phase2-Warning.png`, and `03-Warden-Phase3-Warning.png`.
- `FallenHoplite-Tab0-Page01.png`, `FallenHoplite-Tab1-Page01.png`, and `FallenHoplite-Tab2-Page01.png`.

Meter endcaps remain intact and the full/partial fills align. Names, timer and margins are distinct, and the reviewed page headings/descriptions stay contained at 135% reading scale. Orange seal and wake outlines remain visible. Phase-one and phase-three images show seals; phase two shows the wake. This signoff does not claim visual review of a Soul Tithe capture.

The integrating agent's final before/after manifest confirms all six recorded save files unchanged. The original friend ZIP also remains unchanged, with SHA-256 `0AA4DB4C618D892054217F6C6BF6C4AAD302D8DA4F9756D90CB77AB37841E5DB`. No replacement shareable build was delivered.

### Initial normal-rule starter runs — before the arrival fix

All four attempts used seed `131071`, an actual maximum tick delta of `0.016667`, the native 900-second run deadline, the character's common level-one starting weapon, and no allocated talents. None required the earned-progression fallback. Each completed playtest export identifies version `0.7.0-chronicle`, platform `WindowsEditor`, and the same encounter seed as its compact JSON. The Warden first appeared at 900.008 seconds in every attempt.

| Character / selection priority | Outcome | Run time | Warden duration after first sighting | Level / kills | Gear / obols | Actual damage taken | Peak enemies | Warden attacks observed |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Fallen Hoplite / spear | Victory | 975.406 s | 75.398 s | 34 / 1,353 | 13 / 384 | 223.056 | 180 | Seals, tithe, wake |
| Hecate / skeleton army | Victory | 903.773 s | 3.765 s | 54 / 2,717 | 38 / 701 | 28.917 | 47 | None before death |
| Hecate / ghost army | Victory | 904.657 s | 4.649 s | 50 / 2,717 | 32 / 702 | 0.000 | 57 | Seals |
| Atalanta / chaining bow | Victory | 907.423 s | 7.415 s | 50 / 2,719 | 40 / 702 | 201.402 | 56 | Seals |

Every attempt reached the third health phase, but reaching a phase is not the same as observing its mechanics. The attack-mask telemetry is sampled by the normal bot: it establishes which warnings the bot actually observed, not how many casts completed. Only the Hoplite observed all three attack types. There were no natural defeats in this set, so fatal-source handling is covered by the separate synthetic attribution/native fixtures, not by these successful playthroughs.

The actual minimum health values were 82.432 (Hoplite), 65.197 (skeleton Hecate), 80.000 (ghost Hecate) and 53.935 (Atalanta). Healing and maximum-health powers can make these different from cumulative damage taken; they are not percentages or a claim of equal durability.

Hecate's preferred foundations were acquired at 67.63 seconds for Asphodel Legion and 35.25 seconds for Shades of Styx. Each army attempt reached 11 simultaneous allies. The skeleton-priority attempt recorded separate peaks of 8 skeletons and 10 ghosts; those peaks occurred at different times and must not be added together. The ghost-priority attempt peaked at 2 skeletons and 10 ghosts. Both builds became mixed armies through actual offered powers rather than remaining exclusive troop types.

Summon sources contributed approximately 80.6% of skeleton-priority Hecate's total damage and 65.8% of ghost-priority Hecate's total. Atalanta also acquired Asphodel Legion: its allies contributed 24.2%, while the bow itself contributed 42.6%. These are mixed builds, not isolated weapon damage benchmarks. Atalanta acquired the prioritized Ricochet foundation at 79.64 seconds. The Hoplite never acquired its prioritized Rend foundation (`foundation_seconds=-1`); its final export instead shows Tidal Wave at 54.6% of damage, spear attacks at 18.0% and Blood Nova at 16.9%.

Evidence folders:

- `Saved/Validation/ChronicleBalance/Chronicle-FallenHoplite/FallenHoplite/`: `00-Spear.json`, `00-Spear-PlaytestReport.txt`, `Report.json`.
- `Saved/Validation/ChronicleBalance/Chronicle-Hecate/Hecate/`: `00-Staff.*` for skeleton priority, `01-Staff.*` for ghost priority, plus `Report.json`.
- `Saved/Validation/ChronicleBalance/Chronicle-Atalanta/Atalanta/`: `00-Bow.json`, `00-Bow-PlaytestReport.txt`, `Report.json`.

The corresponding `Saved/Logs/Chronicle-Balance-*.log` files confirm ordinary 900-second starts with zero talents, each final reward amount and a completed balance driver. These editor processes emitted editor widget-factory startup warnings; these runs are not being described as warning-free engine logs.

### Concrete pacing findings and limits

The full normal-rule runs establish functional progression, offered-power acquisition, ally damage attribution, rewards and a path to victory for all three characters. They expose a substantial pacing difference: the army and bow runs killed the Warden in under eight seconds, while the Hoplite fought it for roughly 75 seconds. The skeleton-priority Warden encounter ended before the bot observed any warning. Phase transitions alone therefore do not ensure that a strong build experiences a three-phase fight.

This merits additional boss burst-damage/phase-presentation review before treating the encounter as tuned. The Hoplite also stayed near the 180-enemy cap and gained substantially fewer levels; its missing Rend offer and mixed divine damage make this a build/offer sensitivity finding, not proof that the spear alone is defective. Additional seeds and human control are needed before generalizing a win rate, changing weapon numbers or claiming the army is balanced. No gameplay tuning was changed as part of this report review.

### Earlier shipping checkpoint

`Saved/Logs/Package-Chronicle-Shipping.log` records `BUILD SUCCESSFUL` and AutomationTool exit code 0, with an archive under `Saved/ChroniclePackage/Archive`. This candidate was built before the final arrival/window-focus/warning changes. It is a prior technical checkpoint, not the latest deliverable, and should not be shared as if it contains the latest work. The user's updated instruction is to continue locally without creating a new shareable build.

The four normal-rule results above remain the pre-arrival-fix baseline; no post-arrival normal-rule outcome is claimed here. Their boss-duration findings must not be relabelled as measurements of the final DLL. The localized arrival change has final native regression coverage, and no additional full balance rerun is required for this milestone. The optional source-only rendered-arrival checks remain deferred. Final visual/file-preservation signoff is recorded above. No new shareable delivery or further packaging work is required.
