# Blessing shrines and focused Pan validation

## Discovery and three-choice behavior

The old natural distribution produced 32,042 shrines in a fixed 262,144-chunk sample (12.223%). The revised deterministic thinning keeps 16,584 (6.326%, or 51.8% of the previous frequency). Natural shrines never occupy cardinal-adjacent chunks. The existing nearby teaching shrine at logical `(1,0)` is an explicit introductory exception; its adjacent chunks cannot contain another shrine. Other site and trial candidate distributions are preserved.

Each natural shrine chooses three different groups from primary offense/reach, defense/recovery, armies/area, and travel/resources, then draws one seeded reward from each. This produces three unique choices from the full sixteen-reward pool and always preserves an unconditional free option. Offers use a separate coordinate seed and do not consume gear, enemy, experience or run-offer randomness. The teaching shrine presents Ares, Demeter and Hermes.

The shrine retains its imported altar and animated flame. The illustrated menu presents three readable columns with god emblems, titles, effects, durations and costs. Every available card is clickable across its entire pane. Number keys 1–3 or left/right followed by Enter select an offering. Alt keyword inspection blocks acceptance. Unavailable choices explain insufficient obols, full health or absence of lost XP. Leaving consumes nothing; accepted sites are consumed before rewards are created so duplicate clicks cannot buy twice.

## Reward catalog

| Reward | Effect | Duration | Cost / drawback |
|---|---|---|---|
| Ares' Favor | 20% more primary and damaging-power damage | 60s | Free |
| Demeter's Mercy | Restore 18% maximum health, capped at full health | Immediate | 10 run obols |
| Hermes' Passage | 10% movement speed, 50% pickup reach | 75s | Free |
| Pan's Giantstep | +40% area, +15% primary attack range | 60s | 6% slower movement |
| Artemis' Farsight | +30% primary attack range, including melee | 60s | 8 run obols |
| Hephaestus' Tempo | 20% faster attacks | 50s | 8% less primary/power damage |
| Athena's Aegis | 18% less incoming damage | 60s | 10 run obols |
| Hermes' Second Breath | 20% shorter dodge charge recovery | 60s | 8 run obols; no immediate refill |
| Iron Resolve | 30% less incoming damage | 45s | 12% slower movement |
| Hades' Legion | 25% summon damage, +2 shared army capacity | 75s | 12 run obols; hard cap unchanged |
| Pan's Wild Chorus | 25% summon attack speed and duration | 60s | 10 run obols |
| Persephone's Shelter | 40% summon health and duration | 75s | 8% more incoming damage to player |
| Apollo's Harmony | +20% area, 12% summon damage | 60s | Free |
| Mnemosyne's Memory | 30% more XP when collected | 75s | 10 run obols |
| Charon's Tithe | Receive 22 run obols | Immediate | Pay ceil(12% maximum health); must survive |
| Poseidon's Gathering | Existing map XP flies to the player | Immediate | 12 run obols; future drops unaffected |

Durations use active gameplay time and pause in gift choices, shrine interaction and Tab menus. A repeated blessing refreshes its authored duration without increasing strength or extending beyond that duration. Different blessings combine. Area and primary range add into their respective shared pools; primary reach does not inflate Pan or chain-jump radii. Defense modifiers multiply once after divine mitigation. Health offerings are payments and cannot be negated by dodge or wards.

Consumption is committed to the logical expedition ledger before rewards execute. Repeated callbacks, actor reconstruction, streaming and revisits cannot claim again. Consumed sites retain recognizable art and a distinct unavailable minimap marker. Run reset removes every blessing and restores fresh site state. No profile migration or permanent save fields are introduced. Existing reduced heart and combat-healing rules remain unchanged.

## Source integration

- `RogueShrineCatalog` owns reward IDs/text, seeded offerings and spacing.
- `RogueShrineBlessings` owns validated cost/effect dispatch, incoming modifiers and named active-effect diagnostics.
- `RogueExpedition` owns run clocks, stat application and logical consumption.
- `RogueShrineCanvas` owns the extracted world-choice panel; parent HUD code retains input dispatch.
- `GetBlessingDetails()` exposes named active effects; `GetBlessingText()` provides a compact count/next-expiry line.
- GameMode forwards world-origin shifts to Divinity so orbiting stones and growing thorn origins stay aligned.

## Validation (source added; engine results recorded separately)

Native `ProjectRogue.World.ShrineRaritySpacingAndOfferDiversity` samples 65,511 nonintro chunks, verifies approximately half the previous density, cardinal separation, all sixteen rewards, four unique stable offers and free availability. `ProjectRogue.World.ShrineRewardsCostsRefreshAndConsumption` acquires every reward through actual streamed sites and choice methods. It verifies costs, healing, nonlethal payments, true magnet flight, exactly-once claims, consumed minimap state, additive reach/area, defense drawbacks, paused clocks, refresh without strength stacking, full expiry and unavailable payments.

The complementary combat agent's `ProjectRogue.Pan.*` tests cover actual primary range, bird fixed damage ticks, thorn once-per-target and terrain behavior, independent stone collisions/recovery, mixed alpha/Hades formations and bounded VFX. These are independent of the rendered fixtures.

Focused rendering flags:

```
-game -unattended -RoguePanAudit -RoguePanLabel=Standard-01 -RoguePanScale=1.0
-game -unattended -RoguePanAudit -RoguePanLabel=Reading135-01 -RoguePanScale=1.35
```

Use a visible rendered 1600x1000 viewport (not null RHI); output is `Saved/Validation/Pan/<label>/Report.json` and PNG captures. Completion logs `ROGUE PAN AUDIT COMPLETE` with failure count. A process exiting by itself is not a passing audit.

The driver uses the existing protected-player-file snapshot and transient profile harness. Twelve combat HUD captures cover all four portraits, full/half/low health and 2/1/0 actual dodge charges with partial recovery. Shrine captures cover every reward's text, actual fourth-choice acceptance, consumed streamed revisit, loaded art and minimap state. Further captures show common bird ranks 1/3, a spent/reformed stone, mixed alpha/skeleton/ghost formations and a real damaging thorn cast, an actual extended spear hit, eligible Pan rarity cards and every ninth-school Tab page. All gift acquisitions and shrine actions use the runtime methods; explicit health/time presentation setup is not claimed as ordinary playtesting. Every screenshot checks text bounds, imported art, reading scale and viewport fit. Loops, pages and total runtime are bounded; real profile/config bytes must remain unchanged.

Pan captures advance gameplay and the actual renderer together before freezing. Rank-one and rank-three birds use the same loop phase; thorn captures occur after visible growth. Assertions inspect registered, visible sprite components and their loaded texture/material, UV region, opacity and world dimensions. Stone checks compare those rendered components with current combat orbit positions and independent ready/recharge frames. This is required because persistent effects queue their new positions and dimensions before the renderer copies them into components; a combat-only snapshot could pass while a frozen image still showed stale art.
