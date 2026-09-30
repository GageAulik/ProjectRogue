# 0.21.0 Ashen Dunes verification

September 27, 2026. Evidence is under `Saved/Validation/AshenDunes` and
`Saved/Validation/CharacterBalance/Ashen01`. All game fixtures use isolated,
transient profiles. No human save was used or modified.

## Gameplay checks

Native02 passes 26 tests with no warnings; its new ring fixture needed correction.
Native03 passes nine updated Dunes/UI tests with no warnings. Together these
cover unlock receipts and old victory compatibility, map-scoped achievements,
the actual four champion schedule, six distinct Power acquisitions, separate
weapon progression, ordinary level-up filtering, reward duplication protection,
streaming/rebasing, map isolation, discovery costs and vault rewards, Talos
phases, curved volleys, warning geometry, and actor shadows.

The integration fixture exercises real reward and choice transactions. It
uses a clear reference floor for schedule/health comparisons after checking
real terrain routes; it does not represent a human survival run.

The dedicated ring fixture first checks delivery and approach on actual desert
terrain. It samples the second cue in a separate reachable basin while retaining
the earlier formation and champions. This is explicitly a scheduling/placement
test, not a claim that a player can walk through an intact shield wall. The
initial test froze blocking escorts and did not allow the full approach time.
A subsequent stationary fixture remained inside the first intact enclosure,
where the second event correctly kept retrying nonintersecting placement.
The corrected bounded test passes in Native04. All **28 distinct focused tests**
pass across the final applicable reports; `NativeSummary.json` indexes them.

## Rendered review

Game-rendered captures were inspected at 1600×900 and 1920×1080 using the same
1500-unit gameplay camera width. Both final roster/discovery capture reports
passed 146 checks, with no HUD text overflow. Review includes locked/unlocked
Embark panels, a Shores comparison, five ordinary enemies, four champions,
Talos, streamed discoveries and Oracle choices.

The first capture was rejected despite its visibility flags passing: texture
dimensions were not ready during geometry setup, and translucent sand could
cover sprites. Geometry now uses measured source dimensions; terrain uses its
background layer; Dunes actors use the existing foot-distance sorting policy.
New enemies also use their visible art component for overhead health bars.
Materials and textures are prewarmed before audit captures.

Source PNGs remain unchanged with true alpha. Runtime sampling limits ordinary
monsters to 48 pixels on the longest axis, champions and scenery to 64, and
Talos to 80. Talos has four articulated poses. Crops and foot anchors are
measured; none use a guessed equal-cell crop for the monster/prop sheets.
The unchanged camera, imported sprites and grounded shadows were compared
directly with the existing player. Four separate combat captures also pass
146 checks and were inspected with optional combat effects disabled: actual
stomp warning, Solar Lance clipped by a real pillar, falling-column impact,
and the gapped-ring impact. The final combat evidence is in `Talos1600v2User`.
The earlier frozen capture retained orphaned warnings from previous scenes;
the audit now cancels each cast synchronously between scenes. Runtime combat
cleanup was not changed for that fixture correction.

## Bounded character simulations

Exactly four runs used seed 131071, one per character, with the existing
Combined profile: character level 25, 25 legally allocated talent points,
level-6 unnamed Rare gear, no difficulty ranks, no quest XP bonus, no health
override and no retries. Runtime gameplay was the Editor05 build; subsequent
changes are confined to audit fixtures. The map unlock receipt was transient.

| Character | Outcome | Survival | Run level | Kills | Scrolls collected |
| --- | --- | --- | --- | --- | --- |
| Fallen Hoplite | Defeat | 3:30 | 15 | 407 | 3 |
| Hecate | Defeat | 6:55 | 29 | 1,321 | 3 |
| Atalanta | Defeat | 10:17 | 44 | 2,436 | 4 |
| Keiana | Defeat | 11:10 | 49 | 3,211 | 5 |

All four completed without invalid offers or acquisition changes. Three died
to Ember Lamia's curved volley; Hecate died to the Scorpion King. Only Keiana
recorded healing (56.05 total). None reached Talos, so these runs do not verify
a full twenty-minute victory or boss balance. Native fixtures cover the final
schedule, reward flow and boss phases separately. These are bot outcomes, not
human win rates or evidence of final balance. Prioritize a human review of
Lamia pressure and the Scorpion King before changing global player strength.
No broad rerun or automatic tuning was performed to make the bots win.

Subsequent audit correction: the bot's incoming-projectile scan only collects
`ARogueProjectile`; the new `ARogueDunesBolt` derives directly from `AActor` and
is omitted. Ground-warning avoidance still runs, but avoidance of live Lamia
bolts is incomplete. The fatal-hit distribution above therefore cannot establish
that Lamia damage is overtuned. This simulator limitation remains outside the
0.21.1 presentation pass; no balance decision should rely on those deaths alone.

## Release

Editor07 and the Win64 Shipping build/cook/stage/archive succeeded. All 423
recorded source, configuration and Dunes asset hashes remained unchanged
through the build. The existing unrelated art-preview C4701 warning remains.

The release is `Releases/ChroniclesOfStyx-0.21.0-ashen-Windows-x64.zip`:
473,126,473 bytes, 34 runtime files, required dependencies and notices present,
ZIP CRC verified, and no private saves or development files. Four development
metadata files were excluded. SHA-256:
`c21d42a1fe1c89a1c62ae744ff0f9ef92010e47baba08384128a18c5a9bc9d23`.
`Package.json` contains the full manifest. The launcher prefers this release
and retains older builds as fallbacks. The packaged game was not launched;
rendered verification used hidden editor-based game instances.
