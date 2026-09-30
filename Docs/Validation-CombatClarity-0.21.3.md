# Contact, projectile and telegraph verification — 0.21.3-clarity

## Scope

Enemy contact melee is immediate, has its own repeat cooldown, and can hit during
special casting, releases and recovery. Main cast state and warnings remain
independent. Standalone strikes use existing animation; concurrent strikes use
a compatible contact response. Dodge and terrain checks remain authoritative.

Already-released desert and Warden shots persist after source death, actor
destruction and cast cancellation. Their captured damage and flight no longer
depend on a living caster. Unreleased pulses still cancel. Run reset, victory
and Odyn's explicitly authored projectile-clearing pickup remove hostile shots
directly, including curved desert bolts.

Both warning materials retain exact boundaries, restrained interiors and cast
progress, removing all internal motifs. Captured geometry, safe gaps, terrain
cover, pause and actual release/active timing remain unchanged. No anticipation
decal is added to immediate contact, Closing Rings or Shield Pincers.

## Verification

All **21 selected native tests pass**. `Native02` passed 19 cases; `Native03`
reran and passed the two corrected fixtures. Runtime gameplay did not change
between those runs. The combined per-test evidence is
`Saved/Validation/CombatClarity/NativeSummary.json`.

Coverage includes all 25 enemy kinds striking on their first eligible contact
update, unchanged 1.4-second ordinary/shield and 1.8-second elite/boss repeat
cooldowns, independent contact during actual casts and active/recovery phases,
dodge immunity, terrain, summon targeting and world rebasing. Existing ring,
pincer, shield collision, hound and flying-enemy checks also pass.

Projectile checks release actual ordinary, desert elite and Warden shots, kill
or destroy their sources, and verify continued travel, damage and attribution.
They also cover cancelled unreleased attacks, lost friendly targets, pause,
world rebasing, lifetime/range, cover, dodge pass-through, run reset, victory
and Odyn's explicit hostile clear.

Both imported warning materials compiled and saved successfully. Editor builds
completed; the existing unrelated `RogueArtPreviewAudit.cpp` C4701 warning
remains. Focused rendered reviews at 1600x900 and normal gameplay zoom passed:

- **Shores: 94 checks, zero failures**, 17 captures of actual circle, cone,
  fissure-lane, capsule and annulus casts at 0/50/100 percent, the active stomp,
  and immediate contact during a continuing Grave Seal.
  Evidence: `Saved/Validation/CombatClarity/Shores03User/Saved/Validation/Sanctuary/CleanWarnings-v3/`.
- **Ashen Dunes: 189 checks, zero failures**, four captures of Talos's stomp,
  covered Solar Lance, falling columns and gapped ring.
  Evidence: `Saved/Validation/CombatClarity/Dunes01User/Saved/Validation/DunesVisual/CleanWarnings-v1/`.

Visually reviewed clean interiors, cast fill, safe gaps, actual impact bands and
ground layers behind bodies, with optional combat effects disabled. Final
contact capture shows reduced player Life while the original cast pose,
warning location and progress remain intact. No additional melee decal appears.

Initial checks exposed fixture errors: legacy sprite assumptions for Dunes art,
an out-of-range Shade, sanctuary terrain left behind during isolated rebasing,
and frozen player immunity. These were corrected without relaxing gameplay
assertions. Screenshot capture now waits for rendering while gameplay remains
frozen; it no longer recompiles materials underneath live sprite instances.

These are focused scripted checks and rendered reviews, not a full-run human
playtest or performance benchmark. No broad balance simulations were repeated.
Audits used transient profiles and isolated user directories; protected player
files passed the audit's unchanged-file checks.

## Shipping package

Windows Shipping build, cook, stage and archive succeeded in 108.82 seconds
(`Saved/Validation/CombatClarity/Shipping.log`). All **671** recorded files under
Source, Config and Content retained their input hashes through the build.
Evidence: `Saved/Validation/CombatClarity/BuildInputVerification.json`.

Release: `Releases/ChroniclesOfStyx-0.21.3-clarity-Windows-x64.zip`.
The package contains 34 runtime files, required notices and prerequisites;
four development metadata files were excluded. ZIP CRC verification passed,
with no saves, logs, source or private development folders included.
Evidence: `Saved/Validation/CombatClarity/Package.json`.

- ZIP: 492,961,101 bytes; expanded runtime: 643,455,475 bytes.
- SHA-256: `b725d3bc502f59366c656d7258d71706f6ce9f5734f5ba59b963f7b8e33ccccc`.
- The prior 0.21.2 ZIP still matches its recorded SHA-256. The launcher prefers
  0.21.3 while retaining all previous fallbacks.
- The finished package was **not launched**, as requested. Rendered review used
  the editor's offscreen game runner, not the packaged executable.
