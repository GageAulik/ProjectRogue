# The Mourning Causeway

## Chapter III

- Defeat Talos in the Ashen Dunes to unlock a new Greek underworld bridge stretching diagonally across the screen.
- Survive 25 minutes of escalating pressure, then five more minutes of the Last Passage before facing Aeacus.
- Face 17 new enemy and boss archetypes. The last ten minutes introduce veteran enemies; the last five add a separate apex roster.
- Break through two approaching Funeral Processions. Defeated shield bearers leave permanent openings in their ranks.
- Find two chalices containing Divine Sparks. Each can evolve one eligible power; the requirement remains three committed upgrades to that power.
- Explore memorial braziers, sealed funerary alcoves, a guarded bell, shrines and an Ambrosial Spring. Lit braziers give longer openings after Aeacus attacks.
- Earn 16 Chapter III achievements. Existing achievement layouts, completions and saved identities remain intact.
- Collect two exploration Power Scrolls and the four rewards carried by champions at 2:30, 7:00, 12:00 and 17:00. Later elites add danger without adding more Power Scrolls.

## Experience crystals

- Crowded fields now combine excess nearby crystals into higher-value crystals while keeping the full normal number on screen.
- Combined crystals retain the exact total experience. Their appearance advances through the existing experience tiers.
- Crystals only combine across clear, loaded ground. Protected boss rewards and crystals already moving toward the player stay separate.
- Experience remains available through terrain streaming and world rebasing. Consolidation never collects it for you.
- Reused crystal actors reduce allocation churn, and large experience rewards process level choices in bounded steps.

## Validation status

- Editor compilation succeeded. The combined native reports contain 137 distinct tests with passing final results, including previous-map regressions, reward handling, streaming, save migration and exact XP conservation.
- Captured 50 actual-game images at 1600×900 and 1920×1080, with 396 capture checks passing. The review includes every new enemy in idle, warning and release states, both chalices, processions, discoveries and XP.
- A 10,000-drop workload retained all 55,000 raw XP with the complete 256-actor field. CPU refresh cost improved in this fixture; it does not establish overall frame rate.
- The full thirty-minute difficulty curve, continuous combat readability and animation continuity still need a human playtest. Captures show selected attack patterns rather than every possible encounter state.
- No playable ZIP was packaged, published or opened. Earlier Evolution balance work remains intact.

Screenshots and retained test evidence: `Saved/Validation/MourningCauseway/Final/Review.html`.
