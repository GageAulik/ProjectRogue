# Silver Volley: additive attacks and even cadence

The follow-up copy pass shortens the offered description to "Increase the number of basic attacks by 1" (or 2 for the actual grant). Ranged characters use "projectiles"; a choice granting no attacks says "Increase basic attack damage." The lower section retains the current and next totals. Acquired descriptions show the accumulated bonus. The wolf's display name is now Keiana; the stable `StyxWolf` identity and saved progress are unchanged.

This text/name pass compiled successfully (`Saved/Logs/Build-SilverVolley-Text.log`), passed the existing character-description test (`Saved/Validation/SilverVolley-Text-Native/index.json`), and passed all 128 card checks (`Saved/Validation/Pan/SilverVolley-Simple-135-01/Report.json`). The enlarged Unique card was visually checked. The current player profile stayed byte-for-byte unchanged through validation (SHA-256 `ACF630D2E596F141C5E4E18AD08D1E6812E19FF4835CAAE8DEBABFF8F618711E`). Earlier validation below records the preceding mechanics pass.

Each acquired rank grants one attack at Common, Magic or Rare, or two at Unique or Legendary. Grants are recorded separately for each of the three ranks during the run. Promoting rarity never retroactively multiplies earlier grants. A quality-only choice at maximum rank improves damage without adding attacks. No permanent profile or save schema changes are needed.

For melee, bonus attacks join the existing total and are distributed evenly across the attack cycle. A two-second cycle with one, two, three or four total attacks has a spacing of 2, 1, 0.667 or 0.5 seconds. Bonuses are additive, rather than repeatedly halving the previous spacing. Attack-speed bonuses still change the underlying cycle normally. Bow and staff retain their existing volley timing and gain the appropriate number of projectiles.

Examples starting with one attack:

- Three Common ranks: 2, 3, then 4 total attacks.
- Common, Rare, then Unique: 2, 3, then 5 total attacks.
- Three Unique ranks: 3, 5, then 7 total attacks.
- A Legendary quality promotion after the third rank retains the same total.

The blessing card states the gain from the current choice separately from the before/after build total, including other attack-count bonuses and the existing 11-attack cap. Acquired-power text shows Silver Volley's accumulated contribution. Melee gear and the primary attack description use attack-count/cycle language. Melee Silver Volley no longer emits the decorative three-ray arrow fan; actual timed thrusts and sweeps show the attacks that deal damage.

The editor module compiled successfully (`Saved/Logs/Build-SilverVolley.log`). The native suite passed **65 tests, zero warnings and zero failures** (`Saved/Validation/SilverVolley-Native-01/index.json`). Coverage includes real acquisitions across all four weapons and five rarities, equipped attack-count bonuses, mixed-rarity history, capped-rank promotions, grant reset, maximum count, repeated-stat-refresh safety, one actual damage event per timed melee strike and suppression of the decorative melee fan.

The focused card audit passed **128 checks, zero failures**, with six actual enlarged-text screenshots and real card-click acquisitions (`Saved/Validation/Pan/SilverVolley-135-01/Report.json`). The Common gain, mixed-rarity 3-to-5 transition and max-rank quality promotion were visually inspected. Text stayed within the frames. A final singular/plural wording cleanup compiled afterward; gameplay and grant formulas were unchanged.

The player's completed playtest save matches its pre-change baseline exactly after validation: `ProjectRogue_Profile_02.sav`, 92,545 bytes, SHA-256 `733A2917B3D21358E8457D4FAFF97AC7BFA4593826CD28059183153A068C6743`. The card harness also confirms protected profiles/settings stayed byte-for-byte intact. No distributable was packaged.
