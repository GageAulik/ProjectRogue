# Powers and weapon mastery

For current major Evolution progression, see `PowerEvolutions.md`: three
successful improvement selections belonging to one acquired power establish
eligibility, and a collected Divine Spark purchases one branch. Power Rank 3 is
not the gate. Existing ordinary specialization IDs and mastery quests remain.

September 15, 2026 foundation, revised for Power Scroll acquisition on September
16, 2026. `RoguePowerRules.cpp` is the authoritative
classification. The original 61 catalog entries and their indices remain intact;
new content appends to the catalog. Acquired ranks and choices remain run-local.

## Acquisition

Each character has one free weapon power: Spear Thrust, Shoot Arrow, Staff Bolt,
or Sword Slash. It is the existing basic attack, with the same character signature
and weapon restrictions, not an additional autonomous attack. Damage attribution
keeps the existing `Weapon.Spear`, `Weapon.Bow`, `Weapon.Staff`, and `Weapon.Sword`
identities.

There are six acquired-power slots. Independent timed, critical-hit,
on-kill, and retaliation attacks all consume a slot. Dodge-triggered effects
modify the existing dodge and are passives. Each summon-producing power
uses one slot; the number of live summoned actors is irrelevant to this count.
Legendary powers that produce separate attacks or formations are separate powers.

Passives have no shared slot cap, but retain their own rank limits. Rend,
Winterbite, Hunter's Mark, and similar modifiers of the existing basic attack are
passives. Stormchain, High Voltage, Deep Freeze, and Living Stone are upgrades to
their named parent powers. Rank, rarity, and attached specialization upgrades do
not occupy extra power slots.

Glacial Trail, Breakwater, Slipstream and Second Wind are dodge passives. Cinder
Trail remains a power because it works during ordinary movement. Glacial Trail's
original ID, mastery quests and Potency/Breadth catalog positions are preserved.
Its attached upgrades appear with passives and never consume an acquisition.

Runs start with the weapon and zero acquired powers. New independent powers are
earned only through six collectible **Power Scroll** rewards:

| Reward | Normal 15-minute run |
| --- | --- |
| Two exploration scrolls | Available from the beginning, at separate reachable destinations away from spawn |
| First designated timed elite | 1:30 |
| Asterion | 5:00 |
| Second designated timed elite | 7:30 |
| Third designated timed elite | 10:30 |

The first exploration route targets roughly 30–60 seconds of deliberate travel
at baseline speed. Placement respects blocking terrain, water and bridge routes.
Reward timings scale with diagnostic run duration. The four designated encounters
remain pending through trials, scheduling delays and failed spawn attempts, then
resume with spacing. The Warden waits for their defeat, not for collection of
their dropped scrolls.

Only these four scheduled reward encounters replace their equipment reward with
one guaranteed scroll, with no additional equipment roll for the same defeat.
Other elites and trial enemies retain their existing loot rules and never add
scrolls. The Warden's reward remains unchanged. Difficulty modifiers do not alter
the six-scroll budget.

Each collected scroll offers up to three distinct, eligible, unowned independent
powers. Choosing one grants its first rank and fills one slot. No weapon upgrade,
passive, owned rank increase or attached specialization can appear in this draft.
Scroll collection does not award XP, a run level or level-up healing. Hecate's
first scroll reserves an eligible summon option when available, alongside normal
alternatives; Rend and Ricochet remain early level-up foundation offers.

Ordinary XP levels and bonus levels, including Fruit Tree levels, offer weapon
upgrades, passives and improvements to acquired powers. They never grant a new
independent power. Owned-power ranks, rarity promotions and attached
specializations retain the parent's slot. An independent Legendary power still
requires a scroll and another slot; all existing prerequisites and rarity weights
remain intact. Temporary shrine blessings retain their separate behavior.

`IsEligible` remains the common ownership and prerequisite predicate.
`IsEligibleForChoice` additionally enforces `LevelUp` versus `PowerScroll` on
generation, rerolls, banish replacements, fallback generation and authoritative
selection. It rejects an unowned independent power from level-up choices and any
non-acquisition offer from scroll choices. Selection rechecks eligibility so
stale, duplicate or scripted cards cannot bypass the separation or six-slot cap.
Players can continue improving weapon attacks, owned powers and passives at six
slots.

### Charges, interrupted drafts and reward persistence

Rerolls, banishes and locks use the existing shared per-run charge budgets. A
lock carries its exact rank and rarity to the next choice of the same type:
level-up locks survive scroll collection, and scroll locks survive intervening
levels. Banish preserves acquired effects and must leave a reachable sequence of
enough powers to fill the remaining slots, including dependent-power
prerequisites. Impossible or ineffective actions cost no charge. A final-scroll
draft cannot spend a lock for a nonexistent later acquisition.

Opening a scroll reserves its reward. Successful selection consumes it; closing
the menu preserves the exact offers, including paid rerolls, without advancing
the random stream. If an offer becomes illegal before reopening, only invalid
offers are replaced. Empty acquisition drafts retain the reward and safely
return to play instead of substituting a passive, upgrade, currency or automatic
power. The existing exhausted-level fallback applies only to level-ups.

Six durable reward records are independent of streamed pickup actors. They track
planned encounters, defeated encounters awaiting placement, available scrolls,
reserved choices and consumed rewards. Reachable-ground drop placement retries
without issuing a second reward. Monotonic reward identities reject stale
callbacks across run resets. World rebasing translates presentation while
preserving each logical destination. Simultaneous pickups and level-ups are
resolved serially.

Scrolls do not expire, respond to pickup magnets or auto-collect on victory.
Off-screen exploration destinations use quest-style edge markers; dropped combat
scrolls use the same design at a smaller readable size. Markers use durable
positions when terrain is unloaded, hide while the scroll is on-screen, and
disappear after the reward is consumed.

## Weapon upgrade tracks

| Weapon power | Ordinary upgrades | Mastery I upgrade |
| --- | --- | --- |
| Shoot Arrow | Draw Strength: damage; True Fletching: range/flight speed; Broadheads: pierce/damage | Twin Shot: additional arrows and damage |
| Spear Thrust | Tempered Point: damage; Long Haft: reach; Spear Flurry: cadence | Impale: damage against targets below 35% health |
| Staff Bolt | Runic Focus: damage; Swift Incantation: cadence; Arcane Reach: range/chains | Resonance: bounded impact-area damage |
| Sword Slash | Honed Edge: +20% damage per Common rank; Wide Arc: reach; Measured Cuts: +10% speed per Common rank | Moonlit Renewal: continuous Life regeneration, 0.1–0.5 per second per rank by rarity |

Ordinary upgrades have three ranks. Advanced upgrades have two and require run
level 8 plus the corresponding permanent weapon Mastery I achievement. They are
offered only for the current weapon family. Applying upgrades is also conditioned
on that family, so changing equipment cannot retain another weapon's benefits.
Resonance uses a 0.2-second shared burst cooldown, excludes the directly hit enemy,
and cannot trigger weapon-hit effects recursively.

## New power roles

| ID | Type | Role |
| --- | --- | --- |
| EmberFan | Fire | Short frontal cone that applies burning |
| CinderTrail | Fire | Distance-spaced connected fire patches left along the player's path |
| FaultLine | Earth | Advancing ground fissure; one hit per enemy per cast |
| GraniteRing | Earth | Expanding ring; one hit per enemy per cast |
| MoonScythe | Magic | Outward-firing crescent; counterclockwise spin and one piercing hit per enemy per cast |
| PestilentBloom | Magic | Stationary nearby ground patch applying decay |
| FrozenSpikes | Ice | Nearby eruption with a 0.45-second warning and frost |
| SearingBrand | Fire | Critical basic-hit brand with an independent cooldown |

Ground effects use captured world coordinates, respect blocking terrain, pause in
menus, and reset with the run. Ground effects are bounded to 32 concurrent casts,
with Cinder Trail using a separate 64-patch budget. Each live ground effect owns
one persistent visual key instead of repeatedly emitting overlapping artwork. Fault Line and Granite
Ring remember enemies already hit. Burning and decay are attributed to the power
that applied them. Static Field now applies the implemented Electrified status:
15% additional lightning damage taken for 3 seconds.

Within scroll drafts, new long-range independent strike offers retain their lower
weights. Ordinary level-ups now select a category before selecting an entry:
before the first power, 45% weapon and 55% passive; after acquiring a power,
20% weapon, 30% passive and 50% improvements to acquired powers. These are draw
weights renormalized over categories with eligible candidates, not guaranteed
card counts. Acquired powers receive equal parent weighting before selecting
their eligible rank, specialization or behavior. Character-foundation offers remain choices rather than automatic
grants. War Cry now modifies basic attack damage,
matching its description, instead of indirectly increasing every scaled spell.

### Cinder Trail and Stone Ward cleanup — September 15, 2026

Cinder Trail places one initial patch, then adds patches only as the player moves.
Following the user's quieter ember-trail reference, spacing is 150% of patch
radius, capped at 110 world units (and guarded to at least one unit). At ordinary
ranks one through three, centers are 81, 90, and 99 units apart, while their
108–132-unit damaging diameters still overlap slightly. Interpolating along
each movement segment keeps the trail connected at different frame rates. A
blocked path or a discontinuous movement over 512 units does not paint fire
between endpoints. World rebasing translates the stored trail position and all
patches together. Standing still lets existing patches expire.

For rank multiplied by rarity `V`, Cinder radius is `(48 + 6V) × area × power area`,
duration is `(3 + 0.5V) × (1 + 0.2 × Breadth value)`, direct tick damage remains
`(4 + 4V) × damage scale × power damage`, and the interval is
`max(0.15, 0.5 × cooldown × power tempo / (1 + 0.08 × max(0,V-1)))` seconds.
All patches share a clock and each enemy takes at most one direct hit per tick,
regardless of overlapping fire or duplicate enemy registration. Burning remains
three seconds and retains its original power attribution. Oldest patches retire
at the 64-patch budget; no more than 32 are inserted in a single tick. Native
tests cover movement spacing, overlap, pause, rebase, expiry and the budget.

Stone Ward rocks stay intact and continue through enemies on their existing
counterclockwise orbit. Each rock has an independent cooldown for each enemy:
`max(0.35, 1.5 × power tempo / ((1 + 0.10 × max(0,Stone value-1)) ×
(1 + 0.20 × Living Stone value)))` seconds. Swept orbit segments and terrain
checks still govern hits. Living Stone now shortens this repeat-hit delay while
retaining its original `+8 × value` maximum health. Power IDs and ranks are unchanged.

## Per-power specialization

Version 0.17.0 also adds **76 single-choice behavioral upgrades across all 38
independent powers**, two per power. These append after the 163 preserved catalog
entries and reuse their parent's art. They require ownership and any additional
status compatibility, but do not require mastery or a higher parent rank.
They are fixed Common offers with no rarity-only promotion after learning.
Rerolls, banishes, locks, restored drafts and authoritative selection use the same
eligibility checks. These join the existing Potency/Breadth choices, so each
power has at least four upgrade options, with Potency/Breadth still exclusive.
See `PowerUpgradeCoverage.md` for every upgrade and its limits.

Every independent power has two mutually exclusive specialization options, keyed
`PowerMight.<Parent>` and `PowerReach.<Parent>`. Potency requires the parent's
Mastery I; Breadth requires Mastery II. Both require run level 10 and the parent's
maximum rank, up to rank 3. This accommodates single-rank legendary powers.

At Common rarity, Potency gives 40% additional damage and reduces area/range by
8%. Breadth gives 20% additional area/range with 10% less damage and reduces timed
cooldowns by 5%. Summon variants use health and lifetime instead of area, and
Breadth improves attack interval. Quality scales these values; the single rank
can receive subsequent rarity promotions. The chosen specialization remains
exclusive for that run.

Searing Brand has no area, so its explicit tradeoff is different: Potency gives
40% additional damage with a 20% longer cooldown; Breadth gives a 20% shorter
cooldown with 10% less damage. Descriptions disclose that exception.

Displayed power damage includes the character's matching damage-type bonus but
not target-specific resistance or vulnerability. Runtime packets omit that bonus
because the common enemy intake applies it exactly once.

Delayed classic pulses/strikes/heals capture their world origin or surviving
target, pause with gameplay, rebase with the world, and clear on reset. Their
shared queue holds at most 64 events and releases at most 24 per tick. Secondary
pulses never schedule more pulses or retrigger kill explosions. Ground repeats
share the existing 32-cast budget; Cinder Trail keeps its 64-patch budget and
shared damage clock. Returning crescents keep their original drawn animation,
hit once per enemy per pass, deal half damage on return and stop at terrain.

Dedicated weapon upgrades continue to modify the basic-attack multiplier. They
do not multiply the common power-damage scale; matching damage-type bonuses
still apply once at enemy intake. The existing common equipment/base-damage
scaling is retained. This pass changes offer distribution and adds bounded
behaviors rather than replacing that equipment progression model.

## Validation

`ProjectRogue.PowerScrolls.ChoiceSeparationDraftsLocksAndBanishReachability` checks
weapon advancement before the first scroll, zero starting powers, source-specific
eligibility, exact reopened drafts, shared charge budgets, independent lock
lifetimes, six distinct acquisitions, rejected seventh acquisitions, dependency
aware banish safety, Legendary prerequisites, owned-power advancement and run
reset. Reward-ledger, schedule and packaged rendering checks are recorded in the
Power Scroll milestone rather than asserted complete here.

`ProjectRogue.Divinity.SixPowerCapAndUnlimitedPassives` checks six-slot ownership,
summon counting, independent proc classification, stale acquisition rejection,
and 160 seeded capped-build choice generations.

`ProjectRogue.Divinity.InnateWeaponTracksAndMasteryGates` checks weapon-family
eligibility, real damage/reach/cadence changes, zero slot consumption, achievement
gates, specialization exclusivity, and reset behavior.

`ProjectRogue.Divinity.GroundPowersStayAnchoredAndWaveHitsOnce` checks actual ground
damage, a moving owner leaving its fire behind, pause behavior, single-hit fissure
collision, and the delayed ice eruption.

The existing divinity suite continues to check old indices, rank/rarity upgrades,
Pan behavior, summons, character foundations, and Silver Volley. Compilation,
automation results, visual review, and packaged-build results are reported in the
milestone's final validation record rather than asserted here in advance.

Visual/combat fixture grants use `RogueValidation::GrantDiagnosticPowerRank` only
with detached transient profiles. The helper selects the correct choice source
and reuses authoritative acquisition rules without fabricating a collected world
scroll or awarding level-up healing. It is not a player action. The older
Ascension screenshot sequence still contains synthetic mixed acquisition/passive
cards in stages 14–17; those legacy scenes do not represent the revised system
and are not evidence for Power Scroll validation.
