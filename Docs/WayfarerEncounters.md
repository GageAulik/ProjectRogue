# Wayfarer encounter changes

## Odyn's Lightning Bolt

The new pickup uses a separate seeded drop stream so its chance does not consume gear or boon rolls. Ordinary enemies have a 0.01% chance after the first two minutes; elites have twice that chance. At most one naturally drops in a run, and enemies defeated by the bolt cannot drop another. Bosses do not drop this pickup.

Collection snapshots every existing living `ARogueEnemy` in the current world, including offscreen enemies, trial guardians, elites and the Warden. It cancels committed enemy attacks and removes hostile projectiles and hostile warning sigils. Player projectiles, allies, scenery and already-dropped loot remain. Each target goes through the normal idempotent death path: kill effects, trial progress, XP, gear and obols. Damage telemetry records only the actual remaining health under `Pickup.OdynLightningBolt`; armor cannot prevent the effect. Processing is linear in existing hostile actors, whose production spawn budget is bounded, with no world-radius search or repeated target acquisition. Ordinary death VFX/audio keep their existing budgets.

Boss victory is deferred until the entire snapshot has paid its normal rewards, including a boss killed by a reentrant on-kill effect. The existing safe three-second collection window then attracts each boss reward and waits for physical collection and ordinary gift choices. The batch does not add an invulnerability phase, delete rewards or directly grant XP. Future enemies spawned after the snapshot are outside its scope. `InvokeOdynLightning` refuses menu/sanctuary/pending-victory/reentrant calls; consumed pickups cannot fire again.

HUD/VFX integration can read `OdynLightningFlashRemaining`, `OdynLightningActivations` and `LastOdynDefeated`. The pickup's measured imported symbol region is supplied through `ARoguePickup::GetOdynIconUV` on `/Game/Art/Wayfarer/T_WayfarerSymbols`; this region must be completed by the art integration before release.

## Hearts and enemy animation

The Scarcity revision sets the heart base drop chance to 0.02%, with a ×3 elite multiplier. Ordinary and elite chances divide by their respective difficulty spawn multipliers so increased enemy density does not restore the previous drop volume. Heart restoration remains unchanged at 15% Maximum Life before the existing pickup-strength modifier. It retains direct healing, full-Life refusal and clamping to Maximum Life. See [Scarcity healing](ScarcityHealing.md) for current recovery values. The previous small, identical 40-unit XP silhouette and tint-only tier distinction are unchanged.

Repeated hits refresh the enemy's hit flash without restarting the current reaction at its first frame. Committed attack poses keep priority. Contact attacks against an ally face that ally, rather than retaining an unrelated player-facing direction. Sprite-component locomotion/facing hysteresis is supplied by the progression implementation.

## Minimap marker API

Include `RogueMinimap.h` and call `Expedition->QueryMinimap(LocalCenter, Radius, OutMarkers, MaxMarkers)`. The default result limit is 160, the hard limit is 256, and radius is clamped to 200–2400 world units. Returned positions are current local world coordinates, suitable for projection relative to the player. Marker kinds are XP density, gear density, heart, magnet, Odyn lightning, shrine, treasure and trial. Count/value/rarity, consumed/available state and active-trial state are explicit.

XP and gear use incremental 400-unit logical density cells; querying does not scan all accumulated records. The maximum-radius query visits at most 169 density cells and 25 site chunks. Each rare-pickup cell examines at most twelve registered actors. Candidate counts and sorting work therefore remain bounded even after extensive exploration. `FRogueMinimapQueryStats` returns cells/actors examined and whether results were truncated. Important pickups and gear have priority over XP; ties prefer nearby markers. Density markers represent each cell's centroid and total, rather than a separate dot for every crystal. Distant logical records remain available when revisited.

Site locations are derived from stable logical chunk identities, so unloaded shrines still have consistent markers. Used sites remain visible as consumed/unavailable; active trial state is separate. Boss and pending-victory restrictions are reflected in availability. Logical positions remain fixed during rebases while returned local positions shift with the player.

Normal equipment drops now receive logical records for streaming/minimap consistency. This does not auto-award them: only the preexisting trial reward records are secured automatically at victory. Ordinary gear still requires collection. `GetPendingRewardCount` retains its existing meaning of unclaimed secured trial rewards. Rare pickup markers follow their actors, unregister on destruction/collection and are never a second reward ledger.

## Native regressions

- `ProjectRogue.Wayfarer.OdynDefeatsExistingHostilesAndRewardsOnce`: offscreen/unregistered enemies, two bosses, normal rewards, no friendly damage, projectile/hazard filtering, exact HP attribution, no self-drop or repeated collection, and physical boss XP/gift completion. A second fixture uses a real three-guardian vault and Wrath of Ares to kill a boss reentrantly, confirming trial completion, all twelve XP records and its single secured vault item survive that ordering.
- `ProjectRogue.Wayfarer.MinimapLogicalDensityConsumptionAndRebase`: dense nearby XP, five thousand remote records, logical normal gear, rare markers, consumed shrines, collection cleanup, caller bounds and an actual world rebase.
- `ProjectRogue.Wayfarer.EnemyRapidHitsDoNotRestartReaction`: sustained hit-frame advancement, committed attacks and final death transition.

These tests are authored checks. Build, native execution and rendered results are recorded by the root validation pass; no builds or player save writes are performed in this subtask.

## Rendered Wayfarer audit

Use the existing unattended rendered Chronicle harness with `-RogueWayfarerAudit -RogueWayfarerLabel=<unique-label> -RogueWayfarerScale=1.0`, a 1600x1000 viewport, and repeat with scale `1.35`. Do not combine it with the other audit or balance flags. Reports and screenshots are written to `Saved/Validation/Wayfarer/<unique-label>`. Completion emits `ROGUE WAYFARER AUDIT COMPLETE`; inspect the fresh JSON failure count and screenshot files as well as process exit status.

The driver protects existing player saves/settings byte-for-byte and uses explicitly transient profiles. Maximum-content school pages are synthetic acquisition fixtures: every power is granted through real prerequisite/eligibility and gift-choice methods, then every page of all eight schools is visited with rendered hitbox clicks. They are not presented as naturally earned builds. It captures the compact HUD/minimap, actual wolf selection and sixty distinct imported talent regions, a real unmodified sword release, actual Rime Ward readiness and absorption, then a real lightning pickup with an elite, Warden, distant enemy, allied summon and both friendly/hostile projectiles. The final stage drains ordinary boss XP collection and level-up choices before capturing the completed victory report. No enemy durability, attack statistics or drop probabilities are overridden. Each capture checks layout bounds, active reading scale and imported base HUD art/fonts; dedicated checks cover wolf icons and measured lightning art.

The preexisting world drop-distribution test now uses independent four-sigma binomial bounds around configured heart and magnet chances, rather than assuming hearts must outnumber magnets. It also verifies that default heart frequency and healing are both reduced.

The rendered pass additionally opens the real in-run Equipment and Permanent talents tabs. It inspects the wolf's actual catalog Legendary sword, uses native mouse-wheel input to reach the end of an overflowing tooltip, and clicks the longest wolf-keystone description in the fitted tree. Equipment and talents remain read-only during that inspection, and all three Tab sections return to the same playing state.
