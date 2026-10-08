# Project Rogue

For cloning this project, Git LFS, and development prerequisites, see [working from GitHub](Docs/GitHubSetup.md).

An original Greek mythology action roguelite built in Unreal Engine 5.8 C++. Choose the **Fallen Hoplite**, **Hecate**, **Atalanta** or **Keiana**, prepare a build in the safe sanctuary, and descend into **The Shores of Styx**. Victories open **The Ashen Dunes**, then **The Mourning Causeway**. Four character trees, nine divine schools, maintained armies and projectile chaining support different builds. The current presentation uses coarse pixel artwork, Greek bronze menus, readable serif text and an illustrated, unified talent tree per character.

Chapter III is a thirty-minute diagonal bridge expedition with two collectible
Evolution chalices, four Scroll champions, independent scheduled encounters and
Aeacus. Its final ten and five minutes introduce separate enemy families.
See [the Causeway guide](Docs/MourningCauseway.md),
[combat rules](Docs/CausewayCombat.md),
[achievements and unlocks](Docs/MourningCausewayProgression.md), and
[experience consolidation](Docs/ExperienceConsolidation.md).

## Play

The new opening sequence fades in **Drugstore Studios**, then presents a new
volcanic pixel-art title menu before the existing lobby. **Play** rises through
layered scenery and fades into that lobby. The title remains replaceable text,
and the main-menu choices are borderless. See [the opening menu guide](Docs/MainMenu.md)
for title configuration and [verification](Docs/Validation-MainMenu-2026-10-08.md)
for rendered evidence. The lobby's later visual rework is separate.

The current packaged release is **0.29.0-main-menu**. Open
`Releases/ChroniclesOfStyx-0.29.0-main-menu-Windows-x64/Play.bat`, or share
`Releases/ChroniclesOfStyx-0.29.0-main-menu-Windows-x64.zip`.
The package records its source commit. Earlier local builds remain available
as launcher fallbacks. See [the new opening's patch notes](Docs/PatchNotes-0.29.0.md).
Upgrade an acquired power three times, collect the yellow-marked Divine Spark,
and choose one of two Evolutions from your Powers overview. There are 58
branches across 29 ordinary powers, with one Spark on each map. Your weapon,
six Power Scrolls, power rank, rarity and learned upgrades keep their existing
roles. Legendary-only signature powers remain deferred. See the
[0.23.0 patch notes](Docs/PatchNotes-0.23.0.md),
[Evolution rules](Docs/PowerEvolutions.md),
[verification and comparisons](Docs/Validation-Evolutions-0.23.0.md), and
[58 gameplay clips and UI review](Saved/Validation/EvolutionFinalReview/Review.html).

The preceding 0.22.1 release made Lunar Volley add another simultaneous Moon Scythe every time it is
selected. Attack-frequency upgrades show their real current and next interval,
and choices that cannot improve the effective result are filtered out. See the
[0.22.1 patch notes](Docs/PatchNotes-0.22.1.md),
[Lunar Volley rules](Docs/LunarVolleyAndCadence.md), and
[focused checks and review media](Docs/Validation-LunarVolley-0.22.1.md).

The preceding 0.22.0 release added 76 ordinary upgrade tracks across 38 independent powers,
distinct power travel and impact behavior, and character-first quest navigation
with chapters on the right. Evolutions were deferred in that release. See the
[0.22.0 patch notes](Docs/PatchNotes-0.22.0.md),
[implementation and verification](Docs/Validation-PowerRetrofit.md),
[upgrade families](Docs/PowerUpgradeCoverage.md),
[numerical ledger](Docs/PowerNumericalLedger-0.22.0.csv), and
[controlled balance results](Docs/Balance-PowerRetrofit.md).
Sacred Ground and Eternal Winter are balance priorities for the next human playtest.

The Ashen Dunes now builds toward 2×, 2.5× and 3× density settings during its
final five minutes, with tougher Armored Vanguards and Veteran Spellcasters.
Normal-difficulty comparisons confirmed substantially more nearby enemies;
maximum-crowd performance still needs human playtesting. The verification
notes below record the completed checks and limits.
Enemy contact melee now strikes immediately and remains available during casts.
Fired projectiles persist after their source dies. Both maps use clean ground
warning boundaries, restrained interiors and cast-progress fills.
Shield Pincers now approach from above and below in the Ashen Dunes at 8:20
and 16:30: two full-width walls, each four rows deep, with breakable shield gaps.
Desert enemies now have authored attack animations and clearer warnings;
every enemy on both maps can make a visible close-range melee attack.
Defeat the Stygian Warden to unlock **the Ashen Dunes**, a twenty-minute desert
expedition with new enemies, discoveries, thirteen achievements and Talos.
See [the Ashen Dunes guide](Docs/AshenDunes.md),
[0.21.4 patch notes](Docs/PatchNotes-0.21.4.md),
[0.21.4 density, visual and performance verification](Docs/Validation-DunesLate-0.21.4.md),
[0.21.3 patch notes](Docs/PatchNotes-0.21.3.md),
[0.21.3 combat and warning verification](Docs/Validation-CombatClarity-0.21.3.md),
[0.21.2 patch notes](Docs/PatchNotes-0.21.2.md),
[0.21.2 encounter verification](Docs/Validation-ShieldPincer-0.21.2.md),
[0.21.1 patch notes](Docs/PatchNotes-0.21.1.md),
[0.21.1 combat and animation verification](Docs/Validation-DunesMotion-0.21.1.md),
[0.21.0 patch notes](Docs/PatchNotes-0.21.0.md),
[0.21.0 verification and bounded simulations](Docs/Validation-AshenDunes-0.21.0.md),
[0.20.3 patch notes](Docs/PatchNotes-0.20.3.md),
[0.20.3 verification](Docs/Validation-Progression-0.20.3.md),
[0.20.3 character balance audit](Docs/BalanceAudit-0.20.3.md),
[0.20.2 patch notes](Docs/PatchNotes-0.20.2.md),
[0.20.2 verification](Docs/Validation-Refinement-0.20.2.md),
[0.20.1 patch notes](Docs/PatchNotes-0.20.1.md),
[0.20.1 validation](Docs/Validation-Balance-0.20.1.md),
[0.20.0 patch notes](Docs/PatchNotes-0.20.0.md),
[0.20.0 balance notes](Docs/Balance-Echo-Uncapped-Armies.md),
[0.19.5 patch notes](Docs/PatchNotes-0.19.5.md),
[0.19.5 verification](Docs/RingApproach-0.19.5.md),
[0.19.4 patch notes](Docs/PatchNotes-0.19.4.md),
[0.19.4 verification](Docs/RingDelivery-0.19.4.md),
[0.19.3 patch notes](Docs/PatchNotes-0.19.3.md),
[0.19.3 verification](Docs/Rings-0.19.3.md),
[0.19.2 patch notes](Docs/PatchNotes-0.19.2.md),
[0.19.2 verification](Docs/Tides-0.19.2.md),
[0.19.1 patch notes](Docs/PatchNotes-0.19.1.md),
[0.19.1 verification](Docs/Refinement-0.19.1.md),
[0.19.0 patch notes](Docs/PatchNotes-0.19.0.md),
[scarcity verification](Docs/ScarcityMilestone.md),
[0.18.3 patch notes](Docs/PatchNotes-0.18.3.md),
[Restless Host patch notes](Docs/PatchNotes-0.18.1.md) and
[gameplay, artwork and performance verification](Docs/HostMilestone.md).

Run **`Play.bat`**. Walk north to the gate, press **E**, then choose **Embark** or press **Enter**. The armory is west, talent shrine east, character memorial southwest and forge southeast. Closing a sanctuary panel restores safe walking. Every panel is also available through the menu tabs.

The launcher first checks for the new 0.29.0 main-menu release, then 0.28.1 balance, the retained 0.23.0 and earlier releases, then `Packaged/Windows/ProjectRogue.exe`, and falls back to the installed Unreal engine. Keep the entire release folder together. Packages are snapshots and must be rebuilt after source or asset changes. For development, open `ProjectRogue.uproject` and play `/Game/Maps/ShoresOfStyx`. See [Docs/LobbyTypography.md](Docs/LobbyTypography.md) for the current blessing cards, typography and scenery fix. [Docs/Refinement.md](Docs/Refinement.md) retains world/effect provenance and focused validation commands; its earlier gift presentation is superseded. [Docs/Validation-UIPolish.md](Docs/Validation-UIPolish.md) and [Docs/Validation.md](Docs/Validation.md) retain dated evidence for earlier revisions; those results do not certify the current source or package.

| Input | Action |
| --- | --- |
| WASD / arrows | Move; pan when the talent graph is open |
| E | Interact with a nearby sanctuary station or expedition site |
| I / T / O | Sanctuary equipment / talents / settings |
| Tab | Inspect the current run, including over a boon or world offering; close the overview to return to that exact screen |
| Escape | Close the overview first; otherwise pause/resume, close a sanctuary panel or leave an uncommitted world offering |
| Space | Dodge, blink or Swift Step; one stored charge, 6s base recharge |
| Automatic | Aim at visible enemies and attack with the character's weapon |
| 1 / 2 / 3 | Choose a boon or world offering; no talent-route shortcuts |
| Left / right in gift cards | Move the highlighted gift; Enter accepts it |
| Enter | Accept a focused gift, embark from the expedition panel, resume, return after a run, or learn an eligible selected talent in the sanctuary |
| Mouse wheel / + / - | World zoom outside menus; graph zoom while inspecting talents |
| Drag in graph | Pan the connected tree |
| Home / F | Fit the complete tree / focus the selected node |
| Q / R | Previous / next talent |
| Mouse | Select characters, items, powers, talents and menu actions |
| F8 | Save a screenshot with the interface |

Preferences control master volume, sound effects, camera zoom, text size up to 135%, decorative flashes and camera shake. Drag sliders or use their plus/minus controls. Audio changes apply immediately to playing effects; zero mutes the channel. Preferences save automatically. Flash/shake strength can be zero; essential danger warnings stay visible. Health and stamina sit at bottom center, XP along the bottom and the timer above. Objectives, temporary buffs and proximity prompts appear only when relevant.

Small overhead bars show enemies in red and the player and allied summons in green. Enemy/player bars track health. A timed ally's bar shows the lower of its health fraction and remaining-duration fraction, so even an undamaged temporary ally visibly drains toward expiry. Bars appear during play and safe sanctuary walking, clear of menu panels.

**Tab** shows learned gifts grouped by school, their ranks, rarity and actual current effects. Separate tabs inspect equipment and the active character's permanent tree. The combat sidebar reports current primary damage, cadence, critical chance, projectiles/pierce, chain targets/range/retention, and active summons versus capacity with their composition. Inspection pauses gameplay through the run phase and restores the previous screen without committing its pending choice.

A descent lasts about fifteen minutes before the Stygian Warden appears. Defeat the boss to win. Geography continues as you travel, but victory or defeat ends the expedition. Collected equipment, shared obols, character XP and permanent talents persist. Run XP, divine powers, shrine bonuses and consumed sites reset. **End & keep rewards** retains collected rewards and earned character XP.

## Characters and talents

All four characters are available immediately. Each has its own inventory, equipment, permanent level, talent ranks and forge choices; obols belong to the shared account. Weapons are restricted to the character's family. Fresh characters receive an equipped Common weapon and a second Common weapon in that family. Character level appears next to names in Characters and Embark.

| Character | Weapon | Identity |
| --- | --- | --- |
| Fallen Hoplite | Spear | Bronze warrior with physical spear attacks; routes develop martial, defensive and battle-tempo builds |
| Hecate | Staff | Magical splash attacks; every fourth volley releases a hex burst. Space blinks to a terrain-safe destination. Lower health, greater stamina and area |
| Atalanta | Bow | Faster movement and arrows; every third volley gains a chain jump. Swift Step increases dodge movement |
| Keiana | Sword | Sweeping melee attacks, pursuit and survival; stable character identity remains StyxWolf |

Strength improves basic attack damage for every character. Ranged attacks use projectiles, piercing and chaining; melee strikes hit every enemy within their actual reach, once per strike. Bows trade per-hit damage for speed and critical chance; staffs fire slower splash projectiles. Attacks wind up before releasing once at their animation timing. Dodging, blinking or death cancels a pending attack.

Each character has **one unified 36-node tree** with five columns and eight tiers, a distinct fixed layout, and four gaps containing downward prerequisite arrows. Most ordinary talents combine bonuses into 3 or 5 ranks. Spend one point by clicking a node; hover to inspect its current and next effects. The counter shows available / earned points: **6/12** means six of twelve remain. Higher tiers require points spent in earlier tiers across the whole tree, in five-point steps. An arrow additionally requires fully ranking its source talent. Unlinked nodes require only their tier's point investment. There is no global keystone-count cap. Twelve new talents add optional tradeoffs, and the existing talent icons and runtime keystone identities are retained.

The full-screen tree has original Greek goddess and temple background art, a compact character selector and a paid reset. Changes are available in the sanctuary; run inspection is read-only. Reset costs **10 obols per allocated rank**, restores all talent points and preserves character XP. Defeats and retreats retain earned character XP. See [permanent progression](Docs/CharacterProgression.md) for tuning and save rules.

## Divine powers and armies

**38 independent powers** span Zeus, Ares, Demeter, Poseidon, Athena, Artemis, Hades, Hermes and Pan. Six collected Power Scrolls are the only acquisition route; ordinary level-ups improve owned powers, weapons and passives. The 76 new ordinary upgrade tracks supplement existing upgrades and specializations without using another power slot. Rank and rarity are separate, and a higher-rarity offer can improve an eligible power already at its rank limit. Rarity never decreases. Legendary-only gifts retain their run-level, school and prerequisite requirements.

Choose among three complete illustrated cards on a black background, beneath the “Echoes of Olympus” header. Thin bronze frames carry small Greek meanders and laurels, with a diamond power icon, readable power name, compact type/school label, rank and rarity. Current effect values are gray and next values green. Amber highlights show the hovered or keyboard-focused card. Each original frame keeps its full proportions; the older ornate deity panes are superseded. Click anywhere on a card, use 1/2/3, or move focus with left/right and press Enter. A displayed-offer guard prevents repeated input from accepting a queued gift before its new cards have rendered. Gifts include periodic attacks, bleed/frost, defense/healing, mobility, critical effects and finite projectile chains. Ricochet is eligible from the first level-up; chaining also appears on gear and Atalanta's permanent tree.

Hades can maintain skeleton warriors, ranged skeleton archers, ghosts and a heavy grave captain. An army begins without a kill requirement and replenishes within capacity. Soul Harvest adds temporary ghosts and has passive soul income for isolated boss fights. Damage, speed, health, duration and capacity modifiers support army builds. All formations share a bounded pool of at most 24 allied actors. Allies have their own health, movement, targeting, attacks and animation.

Primary projectiles finish their available pierce before chaining to another unhit enemy. Each jump retains a disclosed portion of damage. Shared hit lineage, finite jump/split budgets and lifetime/distance limits prevent endless revisits or proc loops.

## Equipment and the forge

Equipment covers weapons, armor, boots, necklaces, rings, gloves, belts and helms. Stable base/named IDs select artwork consistently without altering the item's identity or rolls. Common, Magic and Rare items carry zero, one and two ordinary modifiers. Modifiers include Strength, Life, stamina, attack/movement speed, critical chance/damage, projectiles, piercing, area, recovery, chaining and summon properties. Compatibility restricts each item slot's pool. Every base has inherent properties. The full named catalog now has 26 items, including the sixteen additions detailed below.

**Unique** is orange and **Legendary** red. Named equipment has its own icon, ordinary modifiers and an immutable special effect. Original weapon examples include:

| Rarity | Named weapon | Power |
| --- | --- | --- |
| Unique | Styx Thorn | Bleeding on hit |
| Unique | Moonstring | Slowing arrows |
| Unique | Ember of Hecate | Stronger, larger staff splash |
| Legendary | Aegis of Dawn | Nova every sixth volley |
| Legendary | Artemis' Last Light | Extra arrows every fourth volley |
| Legendary | Hecate's Judgment | Nonstacking damage-amplifying curse |

The armory displays complete properties and resulting character-stat comparisons. Incompatible weapon families show their restriction and cannot be equipped. Click anywhere on an equipped weapon, armor, boots or amulet panel to filter the collection to that category, including an empty slot. Clicking the active category returns to all slots. Category changes return to the first page while retaining rarity, favorites and sorting. Filter controls also support slot, rarity and favorites; sort by newest, rarity, slot, name or level. Equipped, favorite and locked items are protected from salvage. Locked items cannot be forged. Salvage shows the reward and requires a second click.

At the forge, select an ordinary modifier and review possible types, value ranges, relative weights and exact obol price. The first paid roll binds that item to the chosen modifier slot. Later attempts cost more and use that slot. After paying, keep the current modifier or accept the new one. The pending choice survives closing or restarting and never charges again when resumed. Resolve it before embarking or changing character. Base properties, rarity and named powers cannot be rerolled.

## Explore the shore

Deterministic terrain streams ruined courts, burial sites, columns, vegetation, paths and crossings. At most **25 chunks**, each 1,536 world units across, are active. Revisiting a logical location recreates its layout; rebasing keeps local coordinates small.

The sanctuary uses an original illustrated floor, dark stone outside the courtyard and measured prop artwork. Its floor draws behind upright scenery so northern station props remain visible as the camera moves. Warm, cyan and violet flames and a portal animate from imported frames throughout relevant scenery. Trial boundaries use twelve candle-and-flame pairs in place of flat square markers. Ambient motion freezes during run choices and pause, skips distant animation work, and remains tracked by terrain cleanup and rebasing.

Reliquaries offer obols, experience and possible gear. Divine shrines offer **three choices** from a wider pool. Each complete card is clickable and shows its cost, duration and drawbacks; 1/2/3 also select an offering. Unavailable cards cannot consume currency, and holding Alt supports keyword inspection. Cursed altars disclose a health sacrifice for Magic-or-better equipment and an ambush. Canceling costs nothing; acceptance consumes the site for the rest of the run, including after unloading and rebasing.

| Optional trial | Objective |
| --- | --- |
| Bronze Watch | Defeat a minotaur guardian |
| Hecate's Vigil | Survive 35 seconds inside the grounds |
| Oathbound Dead | Sacrifice 10 Life, then defeat three guardians |
| Forgotten Vault | Defeat three empowered guardians for a named weapon |

Only one trial runs at a time. Spending eight seconds outside its 600-unit boundary abandons it; each site permits one attempt. Successful trial equipment remains recorded across unloading/rebasing and is secured on victory; collect it to retain it on defeat. Ordinary unclaimed non-XP drops can be culled after traveling far away.

Larger XP shards and equipment have colored halos. Equipment artwork, halos and named badges are half their previous dimensions; collection range is unchanged. Rare hearts still restore **15% Maximum Life** before existing talent modifiers. Magnets recall **all existing uncollected XP**, including distant unloaded records. Shards arrive before awarding XP. Physical shard actors remain capped even when the logical ledger is larger.

Random equipment rates are 15% of their former values: ordinary enemies 0.1875%, other elites 6.75%, reliquaries 2.7%, and random trial gear 4.5%. Ordinary/elite rates also compensate for the corresponding difficulty spawn multiplier. The four designated champions retain scroll-only rewards. The final boss and disclosed costly exploration rewards retain their guaranteed gear. Heart chance is 0.02% for ordinary enemies and three times that for elites, also adjusted for spawn cadence; restoration amount is unchanged. Magnet chance and rarity weights are unchanged. Normal generated equipment rarity remains 55% Common / 35% Magic / 9% Rare / 0.9% Unique / 0.1% Legendary before existing difficulty bonuses and minimum-rarity rewards.

One **Ambrosial Spring** starts at a separate reachable exploration destination. Its yellow-outlined edge marker leads to a choice of **+1 Life regeneration per second** or **+20 Maximum Life**, lasting only for that run. Neither heals immediately. One claim survives streaming and world rebasing; the next descent resets it. See [objective rules](Docs/ScarcityObjective.md).

**Level-ups never heal**, including bonus levels and exhausted upgrade pools. Maximum Life increases leave current Life unchanged. Non-heart recovery is fractional, small and bounded by shared or source-specific cooldowns. Decimal Life, combat feedback and healing-by-source reports retain fractional amounts. See [healing values](Docs/ScarcityHealing.md).

The named catalog now includes **26 items**, adding two Unique and two Legendary items themed for each hero. The sixteen additions have original 32-pixel icons and conditional effects without healing or free powers. Their exact effects and stable IDs are listed in [new named equipment](Docs/ScarcityItems.md).

## Presentation, saves and development

The current pixel-art standard is documented in [ArtDirection](Docs/ArtDirection.md) and [PixelArtOverhaul](Docs/PixelArtOverhaul.md). The unified talent scene and illustrated menu emblems are preserved with their original sources and prompts in `ArtSource/AscensionMenus`. Existing talent icons retain stable atlas cells through catalog consolidation. Runtime Canvas adds crisp text, dynamic values, connections and hit regions over imported art. Earlier artwork provenance remains in [refinement provenance](ArtSource/Refinement/provenance.json) and [ClassicUI provenance](ArtSource/ClassicUI/Provenance.json).

Cinzel supplies display headings and navigation; Crimson Text SemiBold supplies power names, descriptions and smaller labels. Text wraps, fits and centers using actual font metrics, with margins inside the slimmer borders. Both imported font faces remain owned by the HUD across garbage collection. [Font sources and licenses](ArtSource/Fonts/README.md) accompany the original typefaces.

Divine effects use school-specific casts, hits, movement, healing, summons and acquisition feedback, with separate Pan visuals including Spirit Wings. Cosmetic renderers reuse bounded pools, cull distant effects and preserve gameplay damage and timers. Effects freeze with choices/pause and clear on run reset. [Docs/VFXAudit.md](Docs/VFXAudit.md) retains the earlier spell-mapping audit.

Original synthesized sounds distinguish weapons, blink, hexes, hits, deaths, loot, healing, magnets, forging and menus. XP notes and pickup chimes retain their original tones, pitch sequences and lengths. Each pickup starts its own sound immediately, without a custom concurrency limit, cooldown or waiting queue. Other sound effects also discard unavailable requests instead of lining up for later playback. Muting clears active pickup sounds, and interrupted sounds never restart.

The game uses a **version 9 profile in `ProjectRogue_Profile_02`**. Supported v5–v8 profiles receive a byte-exact backup before conversion. Historical talent allocations are cleared once, their recorded prices are refunded exactly, and characters start the new permanent XP system at level one. Inventory, equipment, forge state, blessing capacity, difficulty purchases and reward receipts are retained. Earlier `ProjectRogue_Profile_01` files remain untouched. Invalid or unsupported data blocks overwriting. Save failures are visible; talent purchases and resets roll back failed writes. Automated sessions use transient profiles or isolated test slots.

Gameplay lives in `Source/ProjectRogue`. GameMode owns run state; progression owns characters/builds/crafting/saves; Divinity owns run powers; SummonDirector owns the allied pool; Expedition owns XP/sites/trial rewards; Arena streams terrain. Source tables are authoritative for tuning. [Docs/ImplementationContract.md](Docs/ImplementationContract.md) records the interfaces.

Build `ProjectRogueEditor Win64 Development` before running Unreal editor Python imports:

- `Scripts/build_art_assets.py`: base world art, materials and map setup.
- `Scripts/build_animation_assets.py`: whole animation sheets and measured animation profiles.
- `Scripts/build_relic_art.py`: six named weapon icons.
- `Scripts/build_ui_art.py`: the twelve retained UI textures imported whole and three muted-state talent materials.
- `Scripts/build_refinement_art.py`: fourteen retained whole images and their shared translucent UV/alpha material.
- `Scripts/import_classic_ui.py`: the final three whole blessing card/header paintings.
- `Scripts/import_fonts.py`: inline Cinzel and Crimson Text SemiBold font faces.
- `Scripts/prepare_editor_map.py`: refresh the sanctuary preview after native changes.

Completed scope is one environment, three playable characters and the systems above. Additional maps/characters, fuller directional animation, composed music and extended human balance testing remain future work. [Docs/LobbyTypography.md](Docs/LobbyTypography.md) describes the final presentation pass; [Docs/Refinement.md](Docs/Refinement.md) retains the world/effect reproduction workflow. Final confirmed build and rendered results are recorded separately in [Docs/Validation-LobbyTypography.md](Docs/Validation-LobbyTypography.md). Historical reports identify only the revision/run they actually tested.
