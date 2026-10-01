# Chronicles of Styx — 0.25.0 Causeway

## Chapter III: The Mourning Causeway

- Defeat Talos in the Ashen Dunes to unlock a new Greek underworld bridge stretching from the lower left to the upper right of the screen.
- Survive 25 minutes of escalating pressure, then five mandatory minutes of the Last Passage. Aeacus, Judge of the Dead, arrives at 30:00 independently of earlier encounters.
- Face 17 new enemy and boss archetypes, with distinct veteran enemies joining at 20:00 and an apex roster at 25:00. Their attacks include committed dives, escalating gazes, breakable tethers, coordinated guards, corpse resurrection and destructible conductors.
- Break through Funeral Processions approaching from both ends of the bridge. Killing shield bearers leaves permanent gaps in their ranks.
- Find two chalices, each containing one Divine Spark. Each Spark can evolve an eligible power after three successful improvements to that power.
- Explore memorial braziers, sealed funerary alcoves, an optional guardian encounter, shrines and an Ambrosial Spring. Lit braziers lengthen openings after Aeacus's attacks.
- Earn 16 Chapter III achievements. Existing achievement layouts, completions and saved identities remain intact.
- Collect two exploration Power Scrolls and the four champion rewards at 2:30, 7:00, 12:00 and 17:00. Later elites add danger without adding more Scrolls. Weapons remain separate from the six power slots.

## Experience crystals

- Overloaded fields combine excess nearby crystals while retaining the normal crystal population. Fields below the limit remain unchanged.
- Every combined crystal preserves the exact total XP. Its color advances through the existing value tiers; collection still applies the normal XP bonuses once.
- Crystals combine only across clear, loaded ground. Boss rewards and crystals already moving toward the player remain separate.
- Uncollected XP survives terrain streaming and world rebasing. Consolidation never awards it automatically.
- Reused crystal actors reduce allocation churn. Very large rewards process level choices in bounded steps.

## Evolution balance

- Hydra Vines and Labyrinth of Thorns prefer separate enemies. Overlapping vines share each attack phase's hit record, preventing excessive concentrated damage while preserving repeated bites, contraction and visible branches. Base Thornlash damage is unchanged; all vine hits now respect directional shields from the vine's actual origin.
- Soul Harvest stores eight souls and spends four to summon a group, at most once every two seconds. Ghost lifetime and attack upgrades still apply. Other summoned armies retain their existing rules.
- Rebalanced transformed summons' strikes, charges, arrows, landings and companions while retaining their distinct behaviors.
- Blood Nova and Frost Nova Evolutions retain multiple attack phases, with one hit per enemy within each phase instead of multiplying damage where pieces overlap.
- Ball Lightning, Storm Cage, Sanguine Spears and Frost Nova Evolutions spread initial targets across enemy groups. Winter's Pursuit spreads its fronts across up to three available enemies; Selene's Descent checks for a replacement target before committing if its target dies.
- Static Field Evolutions gain more pulses as their cadence improves. Each further pulse hitting the same enemy deals 35% less damage than the preceding pulse during that storm. Ball Lightning's final discharge keeps full damage.
- Static Field Evolution hits and Echo damage remain consistent across different frame rates and uneven updates.
- Storm Loom's traveling surges strike their selected targets instead of also piercing every enemy along the path.
- Storm Sovereign and Thunderhead share cast damage across their lightning networks and discharges. Stormchain increases both coverage and damage allocation.
- Athena's Procession and Pillars of Judgment retain their full attack sequences, with increased cast damage shared across the attacks and intended victims. Healing is unchanged.

## Validation and known limitations

- The integrated editor build passed, with 137 distinct native tests having passing final results. Fifty actual-game captures at 1600×900 and 1920×1080 passed 396 capture checks.
- The completed Evolution audit covers all 58 implemented Evolutions, including 390 matched comparisons and additional focused checks. One documented health-precision warning remains in that audit; the controlled results are not promises of encounter clear times.
- A 10,000-drop workload retained all 55,000 raw XP and the full 256-actor field. CPU pickup measurements do not establish overall frame rate.
- The complete Chapter III difficulty curve, continuous combat readability and animation continuity still need human playtesting. Searing Brand's burst Evolutions and Storm Loom's large-crowd scaling remain priorities for that testing.
- The nine Legendary-only parent powers still have no Evolutions. Ordinary powers of Legendary rarity remain eligible under the normal three-improvement rule.
- This package preserves existing save identities and progression. The game is not automatically launched after packaging.
