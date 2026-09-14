# Player-facing naming and wording

This is the shared language guide for Chronicles of Styx. Apply it to talents, equipment, divine gifts, tooltips, the build screen, and future content. The goal is to let a player understand a choice quickly without learning implementation details.

## Names and identities

- **Quest Pedestal** opens **Quests**. **Chapter I: The Shores of Styx** contains
  map achievements; each character has a **Story** page. Discovery connections
  reveal objectives and never imply a prerequisite to completing them. Keep
  undiscovered objectives' names, icons, rewards and tooltips hidden.
- **Shady Dealer** / **Trade** names the sanctuary equipment shop. Purchases use
  permanent obols and go into the shared collection. Explain the actual stock
  rotation requirement; do not suggest that reopening the shop changes offers.
- **Fruit Tree**, **Pick a Fruit**, and **Resist Temptation** are run encounters.
  The fruit grants run levels, never permanent character levels. State the exact
  Life sacrifice and Maximum Life benefit; resisting does not heal.

### Life costs and signed rewards — September 13, 2026

For offers or blessings that cost health, use **Life** and lead with the exact
negative cost followed by the explicit signed reward: **-50 Life: Grants +2
Levels.** Color only the signed cost number red and each signed gain number
green; keep names, units, punctuation and explanatory prose in their ordinary
neutral color. Preserve the literal signs so meaning does not depend on color.
Apply this to Fruit Tree, Charon's Tithe, Cursed Altar and Burial Trial offers and
future Life-cost blessings. Use the actual calculated cost, including rounding.

**Life** is current health; **Maximum Life** is health capacity. Resist Temptation
says **Grants +20 Maximum Life for this run.** and **Current Life stays the same.**
Never present a capacity increase as healing. Clarify that Fruit Tree's Levels
are run levels with divine blessing choices. Keep survival requirements, enemies,
victory conditions and ground-drop rewards explicit. This display convention
does not rename saved stat keys or alter costs/effects. Existing health wording
elsewhere remains until a deliberate broader terminology pass.

### Established identities

- Keep character and god names consistent everywhere. The playable wolf is **Keiana**; `StyxWolf` is its internal identity, never its displayed name.
- Use Title Case for named powers, talents, and items: **Silver Volley**, **Colossus Fang**, **Army Commander**. Prefer short, distinctive names; do not append a stat explanation to the name.
- Use an action or image for an active power and a clear theme for a passive talent. Avoid giving unrelated effects nearly identical names.
- Keep established names unless the user requests a rename. Change display text without changing stable IDs, save keys, asset references, or ownership.
- Preserve intentional names such as **Odyn's Lightning Bolt**. Do not silently rename them to match a mythology reference.

## Shared terms

| Use | Meaning / avoid |
| --- | --- |
| basic attack | The character's normal weapon attack. Avoid alternating between primary attack, weapon volley, and strike in general explanations. Use sword attack, spear attack, arrow, or bolt when the distinction matters. |
| attacks per cycle | Melee attack-count bonuses. Extra attacks are evenly spaced. Do not describe them as extra projectiles or repeated halving of attack time. |
| basic attack projectile | An additional ranged projectile. Do not promise another separately timed attack. |
| attack speed | How quickly basic attacks repeat. |
| basic attack range | Reach of a basic attack. Keep this separate from chain jump distance and spell radius. |
| all enemies within reach | Melee strikes have no target-count cap or ordinal damage falloff. The attack shape and terrain determine who is hit; each enemy is hit once per strike. Never promise extra melee targets, full-damage targets, or secondary-target damage. |
| critical hit chance / critical hit damage | Use the full term in descriptions. |
| power cooldown | Time before a timed divine power is ready. Avoid divine cooldown, quality recovery, or internal timer names. |
| dodge charge / dodge recharge | Available dodges and their refill. Stamina improves recharge; do not show the underlying formula in ordinary descriptions. |
| summon limit / summon lifetime | Maximum active summons and how long timed summons live. A limit bonus does not itself grant a summon power. |
| rank | An upgrade to a divine power or talent. Powers use Rank 1, Rank 1 to 2, or Max rank. Talent nodes show allocated / available ranks, such as 2/5. |
| rarity | Common, Magic, Rare, Unique, Legendary, in that order. Do not call rarity quality in player-facing text. |
| character level | Permanent progression earned by playing runs with that character. Show Level N beside names in Characters and Embark; do not advertise the level cap. |
| run level | The level earned during the current descent through XP crystals and divine blessing choices. Keep separate from permanent character level. |
| item level | The level of a piece of equipment, separate from character and run levels. |
| shared collection / loadout | All recovered gear belongs to the account and appears for every character. A loadout is one character's equipped selection. Weapon-family restrictions still apply. Favorite, lock and forge changes affect the shared item; equipment referenced by any character's loadout cannot be salvaged. |
| talent points | Earned by permanent character levels. The tree counter is available / total earned: 6/12 means six points remain from twelve earned. Each node click allocates one rank. |
| talent tree / tier | One unified tree per character, with a fixed, distinct layout. Higher tiers require points spent in earlier tiers across the whole tree. A downward arrow adds a mandatory prerequisite: fully rank the talent above the arrow. Unlinked talents need only their tier's point requirement. Do not describe three separate branches or branch-specific spending requirements. |
| learned / not learned | Single-rank talent state. Multi-rank talents show their actual allocation such as 0/3, 2/5 or 5/5, with current and next effects. |
| health, XP, obols | Use these consistently. Health and obols are lowercase in sentences; XP is uppercase. |
| combat numbers | Actual health damage only: normal damage is white and displays only the number, while critical damage is red with a burst. Damage absorbed by a shield produces no combat number; communicate shield loss through wear, break, or consume visuals instead. Actual healing is green with a heart. Damage, critical-damage, and healing numbers each have their own default-on option. |
| Shield Skeleton / Whirl Bat | New enemy names. A Shield Skeleton's shield must break before its health can be damaged. Whirl Bats spiral in groups and deal damage only on contact. |
| River of Souls / Oarbreaker | Final Warden attacks: a counterclockwise sweeping fan with a protected opening / three bursts along captured projectile lanes. These names are not new divine gifts or ordinary-enemy attacks. |
| obol coins | Run obols are collected gold coins on the ground. An uncollected coin is not part of the player's balance. Magnets also gather coins. |
| difficulty rank | A refundable account-wide purchase that is immediately active for the next descent. Plus buys one rank; minus removes the highest rank and refunds its original obol price. Show one rank count, not separate owned/active counts. The run keeps its starting difficulty. |
| equipment rarity | Difficulty reward that increases relative weights for Magic and better equipment. Show the combined percentage and explain weights in its glossary; do not promise extra drops or percentage-point gains. |
| blessing reroll / banish / blessing lock | Run charges bought as permanent capacity for one character. Reroll replaces unlocked offers; banish excludes future offers of a power this run without removing acquired effects; lock carries an exact offer to the next level-up. Distinguish these from forge rerolls and equipment locks. |
| charges each run | Purchased capacity refills at the start of every run. Remaining charges are a separate run-only value; leveling or reopening a menu never refills them. |

## Description structure

**Talents and gear:** state each benefit on its own short line. Name the stat once and show its signed value. Put drawbacks on their own line. Explain an unfamiliar stat with a short phrase, not an equation. Named item effects and keystones may use one or two short sentences.

**Conditional effects:** put the trigger first: "After dodging...", "Every fifth sword attack...", or "Below 35% health...". Keep meaningful timing, thresholds, target restrictions, damage types, and non-stacking rules.

**Divine gifts:** use a short opening sentence describing the action or benefit. Put exact values in the existing **Now** and **Next** sections. Do not repeat the entire mechanic in each section. A maximum-rank rarity upgrade must not promise an extra rank or attack.

**Requirements:** show prerequisites, exclusivity, cost, and unavailable reasons in their own interface sections. Do not repeat "Choose one [branch] keystone" inside every effect description. Retain clear instructions such as **Learn one to unlock** and **Choose this or [name]**.

## Numbers and accuracy

- Keep actual values and meaningful tradeoffs. Shorter copy must not turn a basic-attack bonus into a bonus to all damage or a summon limit into a guaranteed extra ally.
- Use compact seconds (`3s`), signed stat bonuses (`+15%`, `-10%`), and useful decimal precision. Never print `+-10%` or unnecessary trailing decimal zeros.
- Percentage stat bonuses remain additive where the game uses additive stats. Use stat-label wording such as "Attack speed -25%" instead of falsely claiming a multiplicative "Attack 25% slower."
- Equipment comparisons retain actual before/after values and favorable/unfavorable colors. A percentage comparison such as `+2% (5% → 7%)` states a change in the displayed percentage, not a relative multiplier.
- Prefer "recharge in 30% less time" for a 30% duration reduction; "recharge 30% faster" is mathematically different.
- Explain formulas, stacking internals, implementation limits, and attribution details in development documentation. Include a gameplay cap in the UI when omitting it would materially overpromise the upgrade.

## Examples

- **Bronze Discipline:** `Basic attack damage +6%`
- **Stamina bonus:** `+12 Stamina (faster dodge recharge)`
- **Army Commander:** `Summon limit +2.` / `Summon damage -20%.`
- **Moonlit Reprisal:** `Your next sword attack within 3s after dodging deals 60% more damage.`
- **Silver Volley:** `Increase the number of basic attacks by 1.` Use the actual offered gain; ranged characters use projectiles.

## Shared sources and review

The September 12 Ascendant pass replaces melee target-count and retention bonuses. Preserve stored affix IDs; `ResolveAffixForWeapon` supplies both calculation and display conversions: Pierce becomes +6% basic attack damage per point, ChainCount becomes +6% attack speed per point, ChainRange becomes basic attack range at the same percentage, and ChainDamageRetention becomes basic attack damage at the same percentage. These are per-source conversions; default ranged stats are never converted. Ranged characters keep their existing projectile/pierce/chain behavior. Explicit melee talent and power descriptions must describe their replacement effects.

Use the shared keyword glossary for dotted-underlined inspection links. Each keyword has one stable ID, canonical label and concise definition, with related terms linked by ID. Definitions explain this game's mechanics and the inspected character's weapon context. Keep deeper examples in inspection panels rather than lengthening the ordinary item or talent description. Adding a new named item or mechanic requires its relevant terminology to be represented in the glossary and this guide.

Sanctuary features use **Golden Light** / **Choose difficulty** and **Blessing
Altar** / **Buy blessing charges** for nearby prompts. Their menu titles are
**Difficulty** and **Blessing Upgrades**. The displayed character in the upgrade
altar is the purchase recipient, independently of the currently played character.
Blessing controls use gold Reroll, red Banish and green Lock with actual remaining
counts. A lock is a reservation, never an automatic grant. Its promised offer can
be renewed with another charge. New catalog text lives in
`RogueSanctuaryUpgrades.cpp`; keep catalog costs, effects and descriptions aligned.

The refundable Difficulty revision supersedes the earlier buy-once/free-selection
convention. Its rows use **Rank N / Max**, minus/plus controls, and **Next: N obols**
or **Max rank**. A concise explanation may say **Plus buys a rank. Minus refunds
it.** Do not call these purchases permanent unlocks. Blessing capacities remain
permanent per-character purchases and still use their existing purchase flow.

Named effect wording distinguishes multiplicative bonuses from the ordinary additive stat pool. Earthsplitter's basic-attack damage and range bonuses use separate factors, so they do not strengthen unrelated spells or disappear at the ordinary range limit. Packwarden's Bond uses **wolf limit**, **wolf damage**, and **wolf health**, separate from the corresponding all-summon stats. A listed wolf limit is a maximum, not a promise to create wolves without Alpha.

Gear and ordinary talent stat descriptions share `URogueProgression::DescribeAffix` in `Source/ProjectRogue/RogueProgression.cpp`. Talent-specific triggers and keystone text live in `RogueTalentCatalog.cpp`. Divine effect summaries live in `RoguePowerCatalog.cpp`; dynamic rank, rarity, and current/next values live in `RoguePowerChoices.cpp`. Keep UI labels consistent with these sources.

Before finishing a wording change, read the copy as a player, check it against its actual effect, and inspect representative short and long descriptions at normal and enlarged text sizes. Preserve saves and gameplay. Use proportionate existing checks rather than adding tests that merely repeat every sentence.

## Character progression and menu revision

Talent ranks use earned points rather than obols. Describe tier requirements as
"Spend N points in earlier tiers" and count ranks, not distinct nodes. For an
arrow prerequisite, say "Requires [Talent] at [max]/[max]" and show its current
rank separately from the tier requirement. Both conditions must be met; do not
use "or" for these requirements. Ordinary resets
show their actual obol cost and return allocated points without lowering character
level. A one-time legacy reset refunds recorded talent purchase prices; it is a
save migration, not the ongoing reset rule. Do not retain the old 30-talent or
two-keystone cap in copy or explanations.

The **Shrine of the Crossroads** shows three offerings from the larger pool;
the whole offering card is selectable. All offerings are free of obol costs.
Do not display a price, "Buy", or repeated "No cost" labels. Keep duration,
health sacrifices, other drawbacks, and meaningful unavailable reasons explicit.
Choosing one offering exhausts that shrine for the run. A full-health hero cannot
choose healing, and gathering needs uncollected XP or obol coins. This convention
does not change sanctuary upgrades, difficulty ranks, forge prices, or other
purchases. The run obol counter shows collected coins only, excluding ground coins
and the account's banked balance. Use "Sound effects"
and "Master volume" for audio controls. Zero means muted, including warnings and
pickup sounds; do not promise mute while leaving protected audio audible.
