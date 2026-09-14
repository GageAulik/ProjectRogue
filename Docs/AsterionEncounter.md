# Asterion, the Exiled Bull

Asterion is one authored mid-run encounter on the existing Shores of Styx. Stable enemy kind 12 uses the imported Minotaur animation at a larger scale with copper tint, a dedicated name/health plate, and essential projected attack boundaries. No map layout, character progression, saved item identity, or talent state changes.

At 30% of run duration (4:30 normally), the director reserves the third scheduled elite formation. At one third of run duration (5:00), it attempts Asterion's visible arrival instead. The encounter never adds a second formation alongside that reserved wave. Existing elites and trials must finish first; committed attacks and visible hostile projectiles must clear. A terrain-clear position inside the actual camera view must also be separated from the hero, existing enemies and allies. Failed arrival waits one second and retries. The initial 2.4 seconds remain vulnerable.

While Asterion lives, new elite waves and world interactions wait. Ambient reinforcement becomes one shade every two seconds, with a 32-enemy ceiling; existing ordinary enemies are not erased or rewarded on arrival. Existing trial attacks continue normally when a trial is deferring the arrival. If the run deadline arrives before Asterion ever spawns, the final Warden takes priority. If Asterion is already alive, the Warden waits for his defeat and the eight-second collection recovery.

| Pattern | Committed geometry | Counterplay |
| --- | --- | --- |
| Hornbreaker | 1.25s warning, then a 480-unit straight charge over 0.6s. The swept corridor has a 62-unit half-width and round ends. Terrain stops the charge instead of redirecting it outside the warning. | Step sideways after the direction locks; attack during the following 2s recovery. |
| Labyrinth Stomp | 1.35s warning, then a shockwave expands from 140 to 390 units over 1s. The inner circle is safe; the wave does not extend beyond its outer boundary. | Move close enough to stand fully inside the inner circle, or beyond the outer circle before the wave arrives. |

Both attacks hit each eligible hero/ally at most once per cast, even across multiple motion substeps or wave ticks. Terrain blocks damage. There is no incidental contact damage during approach, warnings, active attacks or recovery. There are no invulnerability gates or damage-dependent health adjustments. Base health is 2,600, with the existing elapsed-time difficulty factor; baseline contact damage 28 supplies the charge's 1.35 and stomp's 1.10 damage factors. Physical resistance is 8%. Pan treats Asterion with the existing boss-grade control resistance.

Pursuit reuses the same actor, damage, lifetime-independent status timers, pattern index and recovery state. Committed warnings/active attacks cannot relocate; world rebasing translates their origins. Menus pause all attack clocks. Death cancels warning actors, pays the ordinary single death path, grants 30 obols and one physical Rare-or-better gear offering, and rolls the existing elite XP distribution. It does not open final victory. Odyn's Lightning Bolt defeats him through that same guarded death path without duplicate rewards.

Audio hooks fire once on real state transitions: `EliteBulwarkWarn`, `EliteFissureWarn`, `EliteRallyWarn`; `WardenArrival`, `WardenPhase`, `WardenSealWarn`, `WardenTitheWarn`, `WardenWakeWarn`; `AsterionArrival`, `AsterionChargeWarn`, `AsterionStompWarn`, `AsterionDefeated`. GameMode preloads the sampled catalog before combat. Essential projected boundaries remain above optional friendly attack art and do not depend on effect strength.

## Validation

`ProjectRogue.Encounters.AsterionScheduleAttacksAndSingleReward` uses a transient world and actual scheduler, attacks, terrain, summons and reward methods. It covers reserved timing, attack deferral, visible arrival, vulnerable introduction, captured aim, pause/rebase, safe inner circle, once-per-victim hits, terrain-stopped charge, pursuit state, deadline ordering, normal XP/gear rewards, duplicate defeat and proportional short-run timing.

Rendered fixture: `-RogueUnboundAudit -RogueMinibossAudit -unattended -RogueUnboundLabel=Asterion-Standard -RogueUnboundScale=1.0`. Repeat with scale 1.35. It reuses the existing file-preserving Unbound harness and writes `Saved/Validation/Unbound/<label>/Report.json` plus six captures: actual scheduler arrival, charge warning/recovery, stomp warning/active wave, and physical reward. It does not claim a human balance playthrough. This document describes implementation and test intent; recorded execution results belong in the final milestone validation report.
