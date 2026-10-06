# Passage refinement: all 58 Evolution branches

Reviewed October 2, 2026. This is a decision record based on **prior** measurements,
not a report of newly measured Passage-refinement damage. The current controlled
58-branch audit and paired Bird/Stone measurements must be reported separately.

Sources: [prior case CSV](../Saved/Validation/EvolutionBalance/Final/After/AllCases.csv),
[prior role review](../Saved/Validation/EvolutionBalance/Final/RoleReview.json),
[prior comparison report](../Saved/Validation/EvolutionBalance/Final/Report.md),
[stable branch catalog](../Source/ProjectRogue/RoguePowerAscension.cpp), and
[current tuning policy](../Source/ProjectRogue/RoguePassageBalance.h).

Every row below selects the highest reported `damage_per_second` across Potency
and Breadth for that branch's **max-budget, durable250, seed 933271** cases in the
prior After CSV. Numbers are rounded to whole DPS. The ratio is the selected
case's matched Evolution/base ratio, not the largest ratio across both builds.
These are 30 measured seconds of aggregate damage against 250 durable targets;
they are neither per-target DPS nor mortal-wave throughput or boss-clear times.
The CSV separately records resolved damage, overkill, supply and driver metrics.

The current action is to change the two Bird Swarm and two Stone Ward branches
through their shared parent families, while retaining the other 54 branches'
runtime behavior and coefficients. Bird family captured damage is multiplied by
0.80 and Stone by 0.75; their automatic purchase-tempo gain coefficient is 0.09
instead of 0.18. This halves that gain coefficient, **not** final attack speed or
overall DPS. Dedicated cadence and specialization still matter. Base forms and
Evolutions share these family adjustments; authored paths, contacts, phases,
summon lifetimes and Stone's uncapped new contacts remain intact. The prior base
Potency figures were 855,988 DPS for Bird and 4,784,620 for Stone, so changing only
the evolved forms would miss substantial parent output.

Enemy Life progression is a separate change. It does not validate a power nerf
and must be isolated from power-only measurements. “Retain” below means retain
for this pass with the stated evidence limit; it is not a declaration of final
balance. “Watch” identifies a priority for the new controlled results and actual
encounter review, without inventing a reduction from crowd ratios alone.

| Parent ID | Evolution | Highest prior DPS (build) | Prior vs base | Current action and reason |
| --- | --- | ---: | ---: | --- |
| `AlphaPack` | Hounds of Hades | 682,980 (Breadth) | 3.39× | Retain: prior overlap reduction preserves finite attacks; sparse paired evidence exists. |
| `AlphaPack` | Moon Hunt | 645,189 (Breadth) | 3.20× | Retain: finite marked-prey attacks; prior sparse checks support the retained role. |
| `AsphodelLegion` | Phalanx of the Dead | 592,895 (Breadth) | 5.15× | Retain: prior reduction addressed overlapping thrust damage while preserving coverage. |
| `AsphodelLegion` | Myrmidon Charge | 433,523 (Breadth) | 3.77× | Retain: prior charge-overlap reduction; no new sparse-target conclusion. |
| `BirdSwarm` | Stymphalian Flight | 2,084,802 (Potency) | 2.44× | Change: priority Bird family damage and purchase-tempo tuning; preserve radial flights and returns. |
| `BirdSwarm` | Murder of the Storm | 1,314,104 (Potency) | 1.54× | Change: same Bird family tuning; preserve separate outward/return strikes and test parent payoff. |
| `BloodNova` | Crimson Maelstrom | 517,063 (Potency) | 4.67× | Retain: shared per-phase contacts already corrected overlap; prior sparse/mortal/approach cases exist. |
| `BloodNova` | Sanguine Spears | 198,993 (Potency) | 1.80× | Retain: distinct destinations and shared wave contacts; inspect approach coverage separately from overlap. |
| `CinderTrail` | Road of Phlegethon | 1,547,897 (Breadth) | 8.70× | Retain; watch: movement-built trail coverage needs moving-hero fixtures, not stationary sparse inference. |
| `CinderTrail` | Ashen Pursuers | 686,610 (Potency) | 4.56× | Retain: pursuing emissions depend on surviving trail patches; prior evidence is crowd-only. |
| `DivineReprisal` | Sentinels of Light | 2,377,826 (Breadth) | 44.54× | Retain; watch: piercing greatly expands the narrow parent's coverage; confirm useful encounter throughput. |
| `DivineReprisal` | Prismatic Judgment | 6,448,009 (Breadth) | 120.77× | Retain; high-priority watch: extreme absolute output and ratio; piercing role alone is insufficient validation. |
| `EmberFan` | Breath of Typhon | 219,338 (Breadth) | 2.15× | Retain: finite independently damaging flame releases; no new sparse-target claim. |
| `EmberFan` | Phoenix Descent | 549,039 (Breadth) | 5.38× | Retain: finite landing and eruption phases distinguish it from the parent fan. |
| `FaultLine` | Titan's Uprising | 271,970 (Potency) | 6.29× | Retain: staged fissures and final impact expand a narrow parent's crowd coverage. |
| `FaultLine` | Molten Divide | 466,451 (Potency) | 10.79× | Retain: repeated Earth-damage pulses; a weak narrow crowd baseline inflates the ratio. |
| `FrostNova` | Winter's Crown | 998,804 (Potency) | 1.65× | Retain: shared lance/crystal phases already limit sparse stacking; broad prior fixture coverage. |
| `FrostNova` | Glacial Rupture | 2,209,714 (Potency) | 3.66× | Retain; watch: high crowd output remains after shared front/eruption contacts; prior sparse/mortal checks exist. |
| `FrozenSpikes` | Glacial Colonnade | 470,064 (Potency) | 8.91× | Retain: finite pillars/shards; prior supplemental sparse ratios were 4.20–4.52×. |
| `FrozenSpikes` | Winter's Pursuit | 1,170,091 (Breadth) | 38.22× | Retain; watch: prior reduction and three-front limit; supplemental sparse ratios were 2.25–2.91×. |
| `FuneralRites` | Funeral Pyre | 1,738,027 (Potency) | 9.63× | Retain; watch: real summon-kill driver and broader reactive coverage require encounter-context review. |
| `FuneralRites` | Dirge of the Fallen | 706,807 (Potency) | 3.92× | Retain: kill-triggered procession uses the explicit summon-kill driver; no autonomous DPS promise. |
| `GraniteRing` | Crown of the Mountain | 760,955 (Potency) | 2.38× | Retain: separate outward/return attacks; mortal results may be limited by overkill and supply. |
| `GraniteRing` | Seismic Crucible | 1,243,328 (Potency) | 3.88× | Retain: finite collapse/eruption phases; inspect useful damage before changing crowd coefficients. |
| `GraveCaptain` | Colossus of the Grave | 1,031,256 (Breadth) | 5.81× | Retain: prior tuning reduced damage per observed crowd victim while retaining broad phases. |
| `GraveCaptain` | Standard of the Fallen | 685,924 (Breadth) | 3.86× | Retain: broad warrior charges differ from focused parent hits; already reduced in the prior pass. |
| `IonSparks` | Living Lightning | 118,771 (Potency) | 23.68× | Retain: finite visited-target networks; high ratio reflects coverage of a weak crowd baseline. |
| `IonSparks` | Storm Loom | 363,172 (Potency) | 72.41× | Retain; watch: follow-up travel already changed to endpoint-only damage; verify sparse payoff and chain coverage. |
| `MoonScythe` | Harvest Orbit | 6,303,514 (Breadth) | 2.71× | Retain; high-priority watch: prior base/orbit retained, with mortal evidence; strong parent also contributes. |
| `MoonScythe` | Selene's Descent | 4,006,936 (Breadth) | 1.72× | Retain; watch: distributed landing targets improved prior mortal throughput without inflating Breadth durable damage. |
| `OssuaryArchers` | Bone Ballistae | 925,885 (Breadth) | 66.55× | Retain; watch: piercing versus few focused parent victims; prior sparse checks support the coverage exception. |
| `OssuaryArchers` | Rain of the Ossuary | 286,840 (Potency) | 12.15× | Retain: separate landing targets broaden the focused parent; prior single/moving-boss checks exist. |
| `PestilentBloom` | Wandering Plague | 2,277,546 (Breadth) | 2.95× | Retain; watch: moving coverage and bounded pulses showed no prior crowd regression, but lack new sparse evidence. |
| `PestilentBloom` | Garden of Persephone | 2,593,125 (Breadth) | 3.36× | Retain; watch: garden overlap is authored; prior crowd-only retention is not current playtest proof. |
| `Retaliation` | Bronze Avenger | 745,794 (Potency) | 2.85× | Retain: counter-triggered phases depend on real damage intake; crowd output does not prove survivability. |
| `Retaliation` | Spear Tribunal | 393,093 (Breadth) | 1.80× | Retain: finite counter-triggered spears; preserve trigger conditions when comparing usefulness. |
| `Riptide` | Poseidon's Trident | 7,424,969 (Potency) | 6.03× | Retain; high-priority watch: prior role review explicitly flags high weapon-triggered crowd output. |
| `Riptide` | Serpent Wake | 7,488,782 (Potency) | 6.08× | Retain; high-priority watch: same weapon-triggered concern; compare primary/driver damage and mortal pressure. |
| `SacredGround` | Athena's Procession | 298,509 (Potency) | 3.52× | Retain: frozen per-cast allocation replaces overlap multiplication; healing remains separately limited. |
| `SacredGround` | Pillars of Judgment | 337,084 (Potency) | 3.98× | Retain: shared cast budget preserves focused payoff and crowd reach; broad prior fixture coverage. |
| `SearingBrand` | Typhon's Brand | 681,107 (Potency) | 15.81× | Retain: captured heat and finite streams; prior supplemental sparse ratios were 5.08–5.18×. |
| `SearingBrand` | Phoenix Seal | 1,859,468 (Potency) | 43.16× | Retain; watch: captured heat and several phases; prior sparse ratios 5.49–6.03×, with parent cancellation caveat. |
| `ShadesOfStyx` | Choir of Lament | 870,617 (Potency) | 3.06× | Retain: prior repeated-phase damage reduction preserved lifetime/geometry and above-parent sparse payoff. |
| `ShadesOfStyx` | Soul Weavers | 781,215 (Potency) | 2.74× | Retain: prior tether-phase reduction; sparse single/moving-boss evidence exists. |
| `SoulHarvest` | Ferryman's Passage | 5,793,040 (Breadth) | 5.68× | Retain; high-priority watch: recruitment is bounded, yet aggregate output and feedback need actual encounters. |
| `SoulHarvest` | Reaping Host | 6,947,768 (Breadth) | 6.82× | Retain; high-priority watch: bounded recruitment/lifetime has prior sparse and stress evidence, not new balance approval. |
| `StaticField` | Storm Cage | 494,504 (Potency) | 3.22× | Retain: repeated pulses decay against each victim within one cast, including captured Echo strength. |
| `StaticField` | Ball Lightning | 670,658 (Potency) | 4.37× | Retain: per-victim repeated-pulse decay preserves cadence and a separate full-strength final discharge. |
| `StoneWard` | Titan's Boulder | 6,002,556 (Potency) | 1.25× | Change: priority Stone family damage and purchase-tempo tuning; preserve contacts, boulder travel and impact. |
| `StoneWard` | Mountain's Embrace | 9,635,947 (Potency) | 2.01× | Change: same Stone family tuning; highest prior aggregate, retaining monolith contacts and eruption phases. |
| `Thornlash` | Hydra Vines | 20,138 (Breadth) | 2.11× | Retain: prior targeting/phase fixes and three-seed boss checks; max Potency reached only 1.04× base. |
| `Thornlash` | Labyrinth of Thorns | 30,477 (Potency) | 1.73× | Retain: shared phase contacts, distinct targets and actual-origin guard already address sparse overlap. |
| `Thunderbolt` | Storm Sovereign | 2,976,221 (Potency) | 3.39× | Retain; watch: frozen chain budgets corrected multiplication; mortal supply can conceal raw-damage changes. |
| `Thunderbolt` | Thunderhead | 2,931,813 (Potency) | 3.34× | Retain; watch: frozen wave/discharge allocations preserve branching; dense execution cost remains separate. |
| `TidalWave` | Poseidon's Charge | 510,162 (Breadth) | 2.86× | Retain: finite travel, separate lanes and terminal impacts; prior evidence is crowd-only. |
| `TidalWave` | Breaker of Shores | 786,497 (Breadth) | 4.42× | Retain: finite advancing and second-crash phases; no fresh sparse-target conclusion. |
| `Undertow` | Sovereign Current | 952,193 (Potency) | 5.49× | Retain: separate outward surges also provide control; no universal crowd-ratio target. |
| `Undertow` | Abyssal Geysers | 840,118 (Breadth) | 7.74× | Retain: separate geyser/front phases and outward control; validate role in actual moving encounters. |

The largest retained absolute outputs are Riptide, Soul Harvest, Divine Reprisal
and Moon Scythe. Their prior role evidence explains why a crowd ratio alone did
not trigger a universal reduction: weapon-triggered broad phases; eight stored
souls, four per group and a separate two-second recruitment interval; piercing
against a non-piercing parent; and learned multi-crescent/return behavior. The
prior Soul Harvest stress review recorded 67 total summons including support at
60 seconds. These bounds and role differences do not establish acceptable
incoming pressure or clear times in Chapter III.

Large ratios also deserve context: Prismatic Judgment's 120.77×, Storm Loom's
72.41×, Bone Ballistae's 66.55×, Phoenix Seal's 43.16× and Winter's Pursuit's
38.22× are each from the selected row above. Prior notes cite narrow parent
coverage, fixed endpoint damage, supplemental sparse tests or captured heat;
those are specific review leads, not exemptions from further measurement.
Conversely, Hydra's prior max Potency 1.04× warns against indiscriminate nerfs.

Acceptance for this pass requires current legal-build controlled results for all
58 branches, paired base/Evolution Bird and Stone cases with identical purchase
receipts, and separate power-only/health-only/combined comparisons. Useful Life
removed, overkill, coverage, contacts/casts, moving and mortal targets, incoming
pressure and contribution windows should decide follow-up tuning. Old rows in
this document must remain labeled prior evidence when new reports are linked.
