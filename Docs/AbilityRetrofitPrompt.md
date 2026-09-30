# Quest navigation and power identity implementation prompt

Later approved scope: `PowerEvolutions.md` supersedes this earlier prompt's
Evolution deferral and unspecified acquisition route. The ordinary-upgrade
research and preservation requirements below remain applicable to base forms.

Status: approved implementation specification, September 30, 2026. The resulting
changes are recorded in [Power delivery and upgrades](PowerRetrofit.md), with
completed checks and limitations in [validation](Validation-PowerRetrofit.md).
The companion [ability audit](HallsOfTormentAbilityAudit.md)
contains the source records, current-code findings, adaptation map, ordinary
trait research and future Evolution references. The approved numerical policy
and source damage values are in [Power numerical baselines](PowerNumericalBaselines.md).

Implement a cohesive quest-navigation, base-power and ordinary-upgrade pass for Chronicles
of Styx in `ProjectRogue`. Give powers distinct targeting, trajectories, timing
and battlefield roles inspired by the documented Halls of Torment research,
using original Greek themes and the approved Styx art style.

**Add ordinary Upgrades now. Add new Evolutions later.** This supersedes the
earlier instruction deferring all new upgrades. Upgrades improve an owned
ability's effectiveness or modestly change its behavior while retaining its
identity: cadence, projectiles, summon count, reach, duration, status application,
targeting refinements and meaningful tradeoffs all qualify. Evolutions create
major transformations in attack pattern or battlefield role, with a dramatic
mechanical and visual payoff. Size or rarity alone does not make an Evolution.
The approved base redesigns below remain in scope; they do not require a new
Evolution purchase. New optional transformations beyond those base redesigns
remain deferred.

Existing upgrades and their saved unlocks must remain functional. Some already
use internal `PowerEvolution.*` IDs; do not remove, rename, gate or relabel them
as future Evolutions solely because of that internal prefix. Use explicit
design classification. Halls of Torment calls its ordinary choices traits and
its special choices upgrades; use Styx's two-category vocabulary instead of
equating the source's names directly with our categories.

## Repository and scope

Read repository guidance, `Docs/ArtDirection.md`,
`Docs/PlayerFacingLanguage.md`, `Docs/QuestJournal.md`,
`Docs/PowerMasterySystem.md`, `Docs/PowerUpgradeCoverage.md` and
`Docs/HallsOfTormentAbilityAudit.md` and `Docs/PowerNumericalBaselines.md`
before editing. Current code takes precedence
over superseded historical documentation. Preserve unrelated work.

Keep item, character, quest, power, category and mastery identities stable.
Keiana retains `StyxWolf` as her code/save identity. Audit runtime behavior,
existing attached upgrades, damage attribution and visuals together before
changing a power. The current classifier contains 38 independent powers;
Glacial Trail remains a passive despite older documentation counting 39.

## Quest navigation

Across the top, place characters first in this exact left-to-right order:
**Fallen Hoplite, Hecate, Atalanta, Keiana**. Keep **Mastery** accessible after
the characters. Place chapters in a distinct group on the right, ordered
**Chapter I, Chapter II**, followed by future chapters in numerical order.

Use category metadata with stable identity, group and presentation order.
Do not renumber existing saved categories to achieve this layout. Remove the
fixed seven-label rendering assumption, single-digit category parsing and
numeric-index keyboard cycling. Mouse, keyboard and controller must follow the
same visible order. Selected categories must remain visible and reachable.

Keep character navigation stable while the chapter section expands. Provide
readable chapter overflow or paging within the right section; do not shrink
everything into tiny tabs. Support different aspect ratios and larger text.
Validate with temporary Chapter III–VI definitions without shipping invented
chapters, quests or unlocks.

Preserve each board's saved random center starter, distinct layout, neighbor
reveal rules, progress, completed rewards and hidden-objective tracking.
Completing a hidden achievement must still reveal itself and its connected
neighbors. Navigation changes must not reroll boards or change eligibility.

## Three priority power redesigns

**Tidal Wave, stable ID `TidalWave`:** replace the immediate remote pulse with
a broad crest that visibly advances from the player toward a captured nearby
enemy position, ending in its impact area. Lock the path at release so it does
not swivel after moving targets. Terrain must block its advance. Use an animated
crest, leading edge, splash and recession that match the real damage footprint.
Budget travel and terminal impact together; an enemy already hit during travel
must not receive an accidental duplicate full hit at impact. Preserve Ebb as
the existing delayed Echo at the captured impact position, rather than turning
it into an unrelated return wave. Preserve Crest's conditional displacement
and vulnerability, including terrain and protected-enemy restrictions.

**Pestilent Bloom, stable ID `PestilentBloom`:** replace the featureless patch
with a targeted seed that lands on reachable ground, roots, visibly grows into
an attacking bloom and withers. Prefer a nearby enemy cluster rather than
always placing it at a fixed offset ahead of the player. Growth must change
its real occupied damage area over its lifetime; the mature bloom uses readable
attack pulses within that area. Keep it anchored after planting so movement and
placement matter. Preserve Decay, the existing tick cadence and damage budget,
and make the active outline, tendrils and pulse timing agree with collision.
Contagion and Wither must continue to operate on the actual living footprint
with their existing limits. Do not give the base power free branching attacks,
death-spore projectiles, regeneration scaling or maximum-Life farming.

**Searing Brand, stable ID `SearingBrand`:** replace the small critical-hit flash
with a readable banked-fire attack. When its own cooldown has recovered, show
heat gathering; cap stored heat so long periods without enemies cannot produce
an unlimited strike. The next eligible critical basic hit releases that heat
as a distinct fire strike toward the struck enemy, with visible release,
travel and impact instead of a decorative claw. Keep the critical-basic-hit
condition and separate cooldown meaningful. Do not deal both the old instant
hit and a new duplicate impact. Preserve Burn and the current effects of
Kindled Burst, Lingering Brand and the Potency/Breadth tradeoff. Define target
death and terrain handling so a released effect cannot damage a deleted target
or silently jump across walls. Budget any charge-dependent damage explicitly.

## Broader base ability pass

Apply the audit's adaptation map, with these concrete roles:

| Existing power | Intended base behavior |
| --- | --- |
| Static Field | A slow traveling storm core carrying timed electric pulses. Existing perimeter checks and Echoes use the captured pulse center. |
| Eternal Winter | Growing orbiting ice releases as a targeted hail cluster when movement stops or a timeout expires. Use movement thresholds and a minimum charge interval so stop/start jitter cannot create extra casts. |
| Frozen Spikes | A short advancing sequence of visible ice eruptions along a captured lane. Preserve a clear eruption time and existing follow-up effects. |
| Ember Fan | A short traveling fire fan whose body and Burn application follow its actual path. |
| Riptide | A narrow piercing water lance on its existing fifth-attack trigger, distinct from Tidal Wave's broad crest. |
| Divine Reprisal | Two sacred bolts visibly travel and briefly linger; retain forward base emission, the fourth-attack trigger and budget. Distinct-target aiming remains the existing Crossfire upgrade's benefit. |
| Wild Hunt | A readable volley whose arrows select valid targets individually; retain its existing trigger and bounce rules. |
| Ion Sparks | A visible spark travels between the existing source and destination. Keep lightning typing; additional jumps still require the existing Fork upgrade. |
| Deluge | A short rain salvo with distinct landings and water impacts, preserving current control and healing limits. |
| Stolen Time | Visible time rifts arm, then discharge at expiry or through player contact after arming. Preserve cooldown benefit, slowing and existing Echo behavior. |
| Retaliation | A visible spectral counterstrike when its existing damage-taken trigger qualifies. Use a known attacker direction when available; otherwise preserve the current player-centered attack rather than suppressing the trigger. |
| Sacred Ground | Readable sanctuary pulses with deliberate crowd-damage budgeting and the same limited healing. |
| Blood Nova | A phased outward bleeding burst whose emission timing is visible and whose total footprint and damage remain controlled. |

For every change, explicitly map existing upgrade geometry and triggers onto
the new delivery. An Echo repeats captured hits once; it does not follow a newly
selected target, create additional proc generations or grant a new independent
attack. Do not silently turn an existing upgrade into a different effect.
Retaliation must still work for damage from dead sources and status effects;
its current callback does not supply an attacker. Preserve Counterblast and
Resolve in those cases. Multi-impact redesigns must not multiply healing,
defensive benefits or once-per-cast upgrade events. Eternal Winter must release
reliably for both continuously moving and stationary players.

Retain Thunderbolt's focused strikes, Olympian Tempest's storm sequence,
Frost Nova's immediate close control, Granite Ring's expanding edge and
Fault Line's advancing lava fissure. Improve their readability where needed.
Undertow continues pushing outward and respects bosses, elites, intact shield
formations and solid terrain. Cinder Trail stays distance-based, with shared
overlap timing. Keep the conditional identities of Wrath of Ares, Funeral
Rites and Unbroken Oath.

Preserve Moon Scythe's flat saw-like rotation, its existing simultaneous
multishot and its return upgrade tracking the moving player. Preserve Stone
Ward's clockwise orbit, approved increased speed and rank progression of two,
four and six stones. Wild Concord adds one, allowing a maximum of seven.
Rocks retain repeat contact opportunities;
do not introduce a per-rock lifetime hit cap. Thornlash must retain independent
targeting and visible vines from player or branch origin to each target.

## Summons and genuinely missing roles

Keep the identities of Asphodel Legion, Shades of Styx, Ossuary Archers,
Grave Captain, Soul Harvest, Army of the Forgotten, Procession of Styx and
Alpha. Preserve their distinct melee, ranged, phasing, command and pack roles.
Improve targeting, hold/advance/rejoin behavior and animation only where the
audit finds a problem. Bird Swarm keeps its approved flock art and unupgraded
baseline damage cadence; readable dives may illustrate its real pulse events. Do not convert
every summon into the same orbiting damage source.

Consider two distinct base roles from the source audit: a **Clay Guardian**
that alternates deliberate melee with a committed roll, and a **Chained Star**
whose damaging head follows a figure-eight around the player. Append these as
new independent powers only if comparison with the existing catalog confirms
a distinct role. Otherwise document the overlap and defer them. Neither may
replace an existing stable ID. The Chained Star's connecting chain is visual
only at base; an additional independently attacking chain system is future
Evolution material. Any new base power added must receive the same ordinary
upgrade coverage as existing powers. Do not generate placeholder Evolutions
or new mastery unlock quests automatically. Integrate with established
Potency/Breadth choices without duplicating their effects or mutual exclusions.
Use available power art where suitable; create original art only
where the new role requires it.

Summon populations remain uncapped. Do not penalize individual summon damage
for having a larger army. A summon-producing independent power uses one Power
slot, regardless of how many allied actors it creates.

## Ordinary Upgrades to implement now

Use the ordinary-trait research in `Docs/HallsOfTormentAbilityAudit.md`.
Preservation of baseline cadence or counts means the unupgraded version;
explicitly purchased ordinary Upgrades may alter the listed parameters.
Preserve hard limits and existing fixed effects where the prompt names them.
Give each independent power at least four meaningful upgrade families, aiming
for four to six rather than a long list of near-identical cards. Existing useful
upgrades and rank progression count toward this coverage; add the missing
families. Include at least two delivery, timing, coverage, status or tactical
choices beyond flat damage/critical damage. Small behavior improvements belong
here and must not all be deferred as Evolutions.

The following is a proposed Styx design matrix, not a transcription of Halls
of Torment. Implement appropriate missing options, reuse matching existing IDs,
and document exact choices. Semicolon-separated effects are separate candidate
families, not a bundle of free bonuses on every rank.

| Power ID | Ordinary upgrade families for this pass |
| --- | --- |
| Thunderbolt | Strike cadence; direct damage; chain reach; existing extra-chain coverage; existing Conduction payoff when an owned source can electrify targets. Thunderbolt does not itself grant electrification. |
| StaticField | Pulse cadence; pulse radius; core lifetime versus travel speed; electric damage; existing outer-perimeter control. |
| IonSparks | Damage; spark travel speed; jump reach; existing Fork extra destination; existing Grounding status payoff. |
| OlympianTempest | Storm cooldown; time between strikes within one storm; target coverage; strike damage; existing Storm Brand. |
| BloodNova | Pulse cadence; radius; direct damage versus bleed strength; bleed duration; existing payoff against bleeding targets. |
| WrathOfAres | Explosion damage; blast radius; existing inherited bleed; inherited bleed duration; existing captured repeat. Preserve death and recursion rules. |
| FrostNova | Pulse cadence; cold damage; radius; slow duration with boss resistance; existing damage against chilled targets. |
| EternalWinter | Release cooldown; hail impact radius; ice-mass count with a shared damage budget; charge-growth time; cold duration. |
| TidalWave | Cast cadence; crest width; travel speed/range tradeoff; impact damage; existing Ebb or Crest choices. |
| Undertow | Pulse cadence; radius; outward displacement strength; damage; existing damage vulnerability. Never bypass displacement immunity. |
| Riptide | Lance damage; reach; width; projectile speed; existing Twin Wake/Receding Water. Keep every-fifth-attack triggering unless an explicit existing modifier changes it. |
| Deluge | Cast cadence; impact radius; salvo count with budgeted per-impact damage; rain damage; slow duration. Offensive cadence must not multiply healing. |
| Retaliation | Counterstrike damage; reach/area; offensive recovery interval with defensive uptime protected; existing Counterblast; existing Resolve. Never duplicate damage-taken events to create triggers. |
| SacredGround | Offensive pulse cadence; sanctuary radius; active duration; pulse damage; existing Consecration. Healing keeps its independent limits. |
| DivineReprisal | Bolt damage; travel speed; persistence; bolt size; existing Crossfire targeting. Preserve the fourth-attack trigger and avoid granting Crossfire at base. |
| UnbrokenOath | Protective burst damage; burst radius; existing Vigilant Oath threshold; existing Respite. Preserve the current recovery clock and healing budget; do not add damage-taking incentives. |
| WildHunt | Arrow damage; travel speed; reach; bounded spread adjustment; existing bounce/split delivery. Keep its basic-attack-count trigger. |
| AsphodelLegion | Warrior attack cadence; attack reach; warrior durability; an additional maintained warrior; existing Cleave/Shield Wall tactics. |
| ShadesOfStyx | Ghost attack cadence; approach speed; attack reach; an additional ghost; existing curse and Soul Chill improvements. |
| OssuaryArchers | Firing cadence; arrow speed/range; attack damage; an additional archer; existing Barbed Arrows/Crossfire. |
| GraveCaptain | Swing cadence; sweep coverage; attack damage; durability; existing third-attack or control payoff. Keep its single-captain identity. |
| SoulHarvest | Ghost attack damage; temporary ghost duration; ghost attack cadence; time-based soul generation interval; existing Soul Rend/Harvest Echo. Souls are awarded automatically, so collection radius is not a useful stat. |
| FuneralRites | Funeral blast damage; blast radius; trigger cooldown; curse duration; existing Mourning captured repeat. Do not scale Communion healing. |
| ArmyOfForgotten | Veteran attack cadence; melee coverage; durability; an additional veteran; existing Veteran Cleave/Last Stand. |
| ProcessionOfStyx | Ghost attack cadence; phasing approach speed; attack reach; an additional ghost; existing Grave Chill/Haunting Echo. |
| StolenTime | Rift cast cadence; armed duration; detonation radius; pulse damage; slow duration. Preserve once-per-cast defensive or movement effects. |
| AlphaPack | Bite cadence; pursuit speed without changing player speed; bite reach; another wolf; existing Pack Tactics/Hamstring. |
| Thornlash | Cast cadence; lash reach; distinct primary-target count; vine growth speed; existing Branching/Barbs. Preserve once-per-cast target accounting. |
| BirdSwarm | Offensive pulse cadence; flock coverage; damage; existing third-pulse payoff; existing Clipping Wings. Cosmetic bird count alone is not an upgrade. |
| StoneWard | Orbit speed; orbit radius; rock contact size; existing Charged Impact/Shards; existing two/four/six rank count and Wild Concord's extra stone. No new way past seven stones. |
| EmberFan | Cast cadence; cone width versus reach; front travel speed; direct damage versus Burn strength; existing burning-target or Backdraft payoff. |
| CinderTrail | Patch duration; trail width; existing damage cadence; damage; existing Banked Heat/Clinging Ash. Overlapping patches keep one shared damage interval. |
| FaultLine | Cast cadence; fissure length; fissure width; advance speed; existing Fracture/Aftershock. Preserve one hit per enemy per pass. |
| GraniteRing | Cast cadence; maximum radius; moving edge thickness; propagation speed; existing Return Wave/Resonance. Preserve edge collision and pass accounting. |
| MoonScythe | Cast cadence; blade size; travel speed/reach; existing Twin Moons count; existing Return Flight/Moonwake. Reuse Twin Moons rather than creating duplicate multishot. |
| PestilentBloom | Planting cadence; growth speed; mature radius; living duration; extra seed with budgeted damage and no overlap exploit. Preserve existing Contagion/Wither choices. |
| FrozenSpikes | Cast cadence; eruption reach; lane width; spike-cluster count with budgeted damage; existing Second Eruption/Brittle Ice. |
| SearingBrand | Its own recovery interval; ready-state heat growth; bounded charge payoff; strike reach/travel speed; existing Kindled Burst/Lingering Brand. Critical chance remains a separate weapon/stat property. |

If added, Clay Guardian receives melee cadence, strike reach, roll duration
versus recovery, durability and damage options. Chained Star receives head
damage, swing cadence, chain reach, head size and modest swing-coverage options.
Neither gets a new transformation in this pass.

Before writing catalog entries, record each family's real effect, parent ID,
existing overlap, rank limit, rarity behavior, actual prerequisite, exclusions,
tradeoff and before/after value. Replace any unsupported candidate with a
meaningful compatible option; never ship a card that changes only presentation
or an unused stat. Prefer two or three ranks for ordinary numerical tracks and
one deliberate purchase for fixed behavior changes. Keep existing rank limits
and fixed-effect rarity rules unchanged unless an explicit compatibility plan
justifies a change. Do not add empty rarity promotions for fixed behaviors.

### Approved numerical baseline

**Use the verified Halls of Torment damage numbers as the Common baseline and
apply Styx's existing rarity scaling.** This supersedes the earlier tentative
10–15% damage suggestions. Follow `Docs/PowerNumericalBaselines.md` for raw
component damage, ordinary damage-trait increments, units, source links and
explicit unresolved cases. A source's raw damage and its damage-upgrade increment
are different inputs; use both where the mapped component supports them.

Reuse `URogueDivinity::QualityMultiplier`: **Common 1.00, Magic 1.20, Rare 1.45,
Unique 1.75, Legendary 2.10**. An ordinary +20% Common damage track therefore
grants +20% / +24% / +29% / +35% / +42% at rank one. For supported linear tracks,
use source increment × that upgrade's rank × that upgrade's rarity factor.
Rank three Rare for the same track is +87%, not three compounded bonuses.
Preserve documented non-linear and fixed-effect exceptions.

Anchor a directly mapped attack to its verified Common rank-one damage, retain
its explicit normalized rank curve and apply the parent's rarity once. Do not
accidentally multiply by rank or rarity twice through an old formula. Keep
flat damage, percentage bonuses, critical bonuses, charge, statuses and existing
hero/source modifiers separate in the shared pipeline. Preserve full internal
precision and round only player-facing damage and percentages.

Match the source's unit. For example, Radiant Aura's 3,000 is a shared pulse
budget; Lightning Strikes' 300 is one raw strike, while 384 is a critical-weighted
average. Do not copy DPS into per-hit damage, multiply by a volley count twice,
or give a base attack a component that belongs to a source special upgrade.
Retain signed tradeoffs with their correct flat or percentage interpretation.
Test every allowed rank/rarity and explicitly bound profiles that could otherwise
produce nonpositive damage, range, lifetime or cooldown. Do not hide ineffective
purchases behind clamping.

If the source baseline is missing or contradictory, retain the current Styx
raw anchor as a documented exception while using verified ordinary upgrade
increments. Do not invent a supposed HoT number. Powers deliberately preserved
without a transplanted attack component retain their existing raw baseline.
All 38 powers need a numerical ledger, including retained-baseline exceptions,
and exact first-rank through maximum-rank values at all rarities before release.
Do not import HoT's late-rank trait doubling on top of Styx ranks and rarity.

Count additions still need explicit handling. Distinguish simultaneous
projectiles from sequential shots, and total from per-projectile damage.
Existing fixed count/behavior upgrades keep their rules; +1 summon must not
become 2.1 actors through indiscriminate rarity multiplication. New fractional
count tracks require documented accumulation and meaningful delivery. Never
round them away silently or reinterpret them as random procs.

Separate cast frequency, pulse frequency, projectile travel speed, orbit speed,
summon movement and summon attack cadence. A +10% rate bonus produces an interval
of old interval / 1.10, not old interval * 0.90. Radius growth changes actual area
quadratically. Status application chance, duration and strength are separate
stats. Preserve additive versus multiplicative rules, strongest-status refresh,
Echo generation limits and one-time-per-cast effects. Increasing effect count
must not multiply healing or defensive rewards unintentionally.
Check each runtime consumer: Bird Swarm currently uses a fixed one-second pulse
clock, so changing a shared cast-cooldown multiplier alone will do nothing.
Its cadence Upgrade must control the real pulse interval, preserve the baseline
without investment and keep frame-rate-independent pulse accounting.

Ordinary tradeoffs may favor fewer stronger hits, more weaker hits, longer-lived
slower projectiles or wider but less concentrated coverage. Added summons do
not reduce existing summons' individual damage or impose a population cap.
Budget them through purchase cost, rank limits and role instead.

## Acquisition and future Evolutions

Preserve the separate weapon, basic attack and weapon progression. Runs begin
with zero independent powers. Two exploration Scrolls and four designated
timed-elite Scrolls remain the only six acquisition opportunities. Ordinary
levels improve weapons, passives and owned powers; they cannot grant unowned
independent powers. Keep all eligibility, reroll, banish, lock, fallback and
authoritative-selection checks consistent with this separation.

Research every reference ability using the audit. Preserve the complete known
named-upgrade log and explicitly mark the three incomplete Bard records and
other source discrepancies. Do not invent their missing effects or claim a
verified reproduction. Announced Archives content stays in a future appendix.

Ordinary Upgrades are normal level-up improvements to an owned parent and use
no additional power slot. Apply parent ownership, capability and prerequisite
checks to initial offers, rerolls, banishes, locks, replacements, exhausted-pool
fallbacks and authoritative selection. Power Scrolls still offer only unowned
independent powers. Dash improvements remain passive upgrades. Shared upgrades
require at least one owned power that can actually benefit, and must not stack
as duplicate copies of an equivalent parent-specific offer.

Preserve the existing category-first, then eligible-parent selection weights.
Adding more upgrade entries to one power must not let it dominate the draft.
Offer variety across owned powers, continue excluding maxed or ineffective
choices, and test a level-up pool after all available families are exhausted.
Do not import HoT's character-level 8–80 gates into Styx's shorter run economy;
choose availability from actual run pacing while retaining established gates.

Keep a separate **Evolution backlog**, with parent ID, major transformation,
visual payoff, prerequisites, compatibility, tradeoff, scaling and tests.
Examples for later: Moon Scythe becoming an orbiting lunar storm, a bloom becoming
a mobile plague grove, or a fire strike becoming a sustained dragon-like stream.
These are proposals, not promised unlocks. No new Evolution offers, recipes,
quests, runtime transformations or placeholder cards ship now. The future
Evolution acquisition method is not decided by this pass; do not reserve or
consume any of the six acquisition Scrolls for it.

Preserve all existing upgrades, unlock receipts and mastery progress. If a changed behavior
makes an existing objective impossible, revise its measurement without deleting
earned progress or changing its stable identity, and document the migration.

## Balance and visual requirements

Preserve scarce healing, decimal Life regeneration, the absence of level-up
healing, and current movement/dodge constraints. Do not import external healing
conversion, weapon disabling, movement-speed damage scaling or free starting
powers. Record before/after damage, status uptime, coverage and crowd control
at equal investment; stronger presentation is not justification for an
unmeasured damage increase.

Follow the current art guide's pixel density, alpha, sampling, palette, camera
and animation rules. Use original art and names appropriate to Styx. Actual
growth, travel, impacts and recoveries need readable animation; rotating or
tinting a single sprite is not sufficient. Reuse suitable approved art and
preserve source assets. Keep enemy telegraphs visible in dense combat. Ground
warnings remain clean outlines, restrained interiors and cast-progress fills,
without internal arrows, runes or decorative lines.

Match hit shapes and timing to the visuals. Respect terrain, pause, run reset,
world streaming and rebasing. Handle lost targets and released projectiles
without stale references. Use stable source attribution and actual damage for
reports and mastery progression. All player-facing numbers and descriptions
must use the shared formatters and accurately reflect current effects.

## Verification and delivery

Use targeted automated checks and deterministic runtime scenes. Cover every
modified power at baseline, with its existing upgrades, and with every new
ordinary upgrade at first and maximum rank. Check offered rarity values, actual
runtime effect and compatibility with existing Potency/Breadth exclusions,
plus representative
cross-power Echo/status combinations. Check sparse enemies, dense packs,
bosses, terrain, targets dying during travel, moving/stationary players,
large summons, pause, run restart and rebasing. Measure frame time and effect
counts under the late Ashen Dunes load. Do not cap armies as a performance fix.

Verify the six-power acquisition boundary, separate weapon progression and
existing and new ordinary upgrade eligibility, balanced parent selection,
absence of new Evolution offers, and absence of ineffective choices at limits.
Compare equal-investment damage and
control before/after on each character; inspect outliers rather than running
an unnecessarily exhaustive random simulation suite.
Verify source Common anchors, every rarity factor, normalized rank curves,
separate flat/percentage additions, signed tradeoffs, shared damage budgets,
fixed-effect exceptions and runtime/tooltip agreement against the numerical
ledger. Report balance outliers and any required tuning explicitly rather than
silently substituting the superseded generic damage percentages.

Capture actual game screenshots of the navigation at fresh, early, partial
and complete progression, including expanded chapter navigation and larger
text. Capture short motion clips of the changed powers at normal gameplay
zoom; static concept art alone does not verify animation or collision.
Use transient test profiles and preserve the player's real save.

Update the gameplay, quest and validation docs. Report implemented base
changes, each power's ordinary upgrade families, reused upgrade identities,
deferred Evolutions, retained mechanics, upgrade compatibility,
balance measurements, checks performed and remaining limitations. Build using
the repository workflow if code or content changes require it; do not launch
the packaged build for the user afterward.
