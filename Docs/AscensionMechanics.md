# Characters, divine schools and armies

This milestone starts a fresh version-five profile in `ProjectRogue_Profile_02`. The prior profile is left intact, but is not loaded or migrated. New character selections, talents, equipment, protected items and pending forge choices are saved normally.

## Characters and talents

The Fallen Hoplite equips spears, Hecate equips staves and Atalanta equips bows. There is one equipped primary weapon slot. Orange Unique and red Legendary weapons remain members of those families. Loot rolls use the active character's family; ordinary equipment rates remain 1.25% from normal enemies and 45% from elites.

Each character has one connected tree containing 60 distinct nodes and six keystones, arranged into three routes of 20 nodes. A character can purchase 30 nodes and two keystones. Each route has mutually exclusive keystone alternatives. Obols pay for permanent purchases and sanctuary respecs. During a descent, the tree and equipment screens are inspection only.

Incoming connections are alternative paths: learn any one connected parent to unlock the next node. Every ordinary node has an onward connection; keystones are terminal choices. Optional cross-route links provide another entry without requiring an investment in both routes. The details panel lists each incoming talent and lets the player jump to it. This progression correction retains version-five IDs, paid costs and old connections, so existing saves stay valid.

## Divine powers

Zeus, Ares, Demeter, Poseidon, Athena, Artemis and Hermes each have six powers. Hades has ten. Each school includes a Legendary signature; Hades includes two. The 52 powers have independent ranks and quality: Common, Magic, Rare, Unique and Legendary.

Regular quality rolls use 60%, 27%, 10%, 2.5% and 0.5% weights. Quality multipliers are 1, 1.2, 1.45, 1.75 and 2.1. Existing quality never decreases. At maximum rank an offer must increase quality. Legendary signature powers require level 10, their foundation and two learned powers in that school; they have an additional 10% eligibility roll. Choices are weighted toward existing powers, with additional access to early armies for Hecate and chaining for Atalanta.

## Hades armies

Asphodel Legion maintains skeleton warriors; Shades of Styx maintains ghosts. Ossuary Archers adds ranged bone archers and Grave Captain adds one stronger captain. All four powers can establish a formation without a previous kill. Formations replenish every 0.8 seconds during combat. A round-robin allocation shares a full army's capacity between all learned formations.

Grave Pact adds summon damage, speed and capacity. Unfinished Business adds health and duration. Soul Harvest generates souls from kills and from a timer, so a solitary boss does not cut off its supply. Three souls call a temporary ghost group; the soul ledger is capped at six. Funeral Rites triggers a grave nova from a summon kill, with a two-second recovery. Its damage cannot recursively trigger another nova.

Army of the Forgotten maintains six additional veteran skeletons and increases capacity by six. Procession of Styx maintains six additional ghosts, adds six capacity and increases all ghost damage by 35%, including Soul Harvest ghosts.

The base army capacity is eight; the actor pool and effective capacity are capped at 24. Summons inherit only the explicitly named summon stats. Their base damage scales with character level (`10 + 0.8 × level`), then with their power and summon damage multiplier. They do not inherit primary weapon damage, weapon affixes, critical chance, projectiles, pierce or chains. Their kills count toward player rewards; their own death, expiry or removal never grants XP, loot or currency.

## Chaining projectiles

Atalanta has an innate periodic chain and can develop it with her talents. Artemis' Ricochet can be offered from the first level-up for any character. Farsight improves chain search range, projectile speed and retained damage. Critical and mark powers also help against a solitary boss.

A projectile resolves a swept physical hit, exhausts its piercing targets, then chooses a distinct unhit enemy and flies toward it. Chains are finite: eight additional targets maximum, search range at most 900 units, damage retention at most 100%. Targets must be in the combat view. Moving targets are followed during a jump. A dying target cannot cause repeated damage against a previously hit target. Split children share their parent's hit history and cannot recursively split, chain or trigger primary powers. The entire world shares a cap of 384 active projectiles.

## Interface and pause

The imported artwork in `ArtSource/UI` contains the sculpted panel, blessing card, button, 16 ornaments, 64 power/school symbols and three portraits. Generated source images are kept whole; source regions and scalable borders are selected when drawing the UI. The two provenance JSON files record the original prompts and generated paths.

Tab opens the run overview over combat, the pause menu, a blessing choice or a world interaction. It freezes combat, cooldowns, summon lifetimes and run time. Tab or Escape restores the exact previous phase. The overview cannot consume a blessing, select an encounter reward or edit a permanent loadout.

Power descriptions, owned ranks and rarity are read from the same catalog as the runtime effects. The overview also shows current combat, chain and summon stats, equipped item details and the active permanent tree.

## Verification

The new opt-in `RogueAscension` test driver uses an explicitly transient profile. `RogueBalance` plays normal rules using legal offered choices, and records when each build's foundation first appears, when a Legendary first appears, the highest army composition, survival and boss results. These are automated runs, not a claim of human playtesting. See the validation record for the actual completed results.
