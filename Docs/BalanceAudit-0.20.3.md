# Character, equipment and talent audit — 0.20.3

September 27, 2026. **24 simulations completed, zero simulation failures,
zero integrity-check failures, zero victories.** Gameplay balance was not
changed. Only opt-in audit support and reporting scripts were added; no new
Shipping build was made and no game window was opened.

The strongest repeatable result is Earthsplitter's advantage for Keiana. Both
Earthsplitter runs reached the Warden; the matched Rare-weapon runs ended near
five minutes. Hecate's apparent Unique-weapon weakness reversed on the second
seed. These are controlled bot comparisons, not estimates of human win rates.

## Controlled setup

- All characters start at permanent level 25, with a legal 25-point talent
  budget. Baseline and Gear deliberately leave all points unspent. Talents,
  Combined and Signature use the same legal allocation for each character:
  repeatedly buy the first eligible catalog talent. This is a reproducible
  allocation, not an optimized build or a survey of every talent branch.
- Baseline: starter weapon only. Gear: level-6 unnamed Rare equipment in all
  nine slots. Talents: starter weapon plus talents. Combined: the same Rare
  equipment plus talents. Signature: Combined with only the weapon replaced.
- Gear comes from a fixed 96-candidate Rare-only pool, seed 131071, using the
  existing equipment-scoring heuristic before talents are purchased. It favors
  basic-attack output, health and speed; it is not uniformly optimized for every
  character. The signature swap changes the item's affixes/base as well as its
  unique effect, so it measures the complete item rather than that effect alone.
- Signatures: Styx Thorn, Ember of Hecate, Moonstring and Earthsplitter. All are
  level-6 Unique weapons. Equipment, affixes, stable IDs, talent ranks and
  starting stats are preserved in the machine-readable profile snapshots.
- Difficulty and Restless Host are zero. Starting currency and completed quests
  are zero. The unattended quest tracker is disabled to keep account XP bonuses
  neutral throughout. Current hero/talent XP modifiers still apply.
- Primary seed 170218: four characters × five profiles = 20 runs. Four reserved
  second-seed runs use 131071 for Hecate and Keiana, Combined versus Signature.
  Atalanta's shorter talent-only survival was not repeated after the larger
  Unique-weapon differences emerged. There were no automatic earned retries.

The existing bot drives actual fixed-step 60 Hz combat, movement, dodges,
targeting, collisions, enemies, drops and generated upgrade choices. It seeks
physical Power Scrolls and their designated champions, with no teleports, free
starting Powers, time jumps or diagnostic health. The full-flow policy prefers
Stone Ward and Thornlash, their upgrades, then Wild Growth, followed by the
existing character priorities. It never guarantees those offers. It cancels
optional world interactions, including Fruit Trees, shrines and the healing
spring; scroll/champion goals can override local pickup goals.

Current run XP uses the 0.75 award factor. Permanent character XP remains
separate and uses the current exponential curve. Run XP totals are reconstructed
from spent level thresholds plus remaining integer XP, omitting less than one
point of fractional carry. There are no fixed-level grants in these runs.

## Primary results

Survival time, minutes:seconds. Every entry ended in defeat.

| Character | Starter only | Gear only | Talents only | Gear + talents | Unique + gear + talents |
|---|---:|---:|---:|---:|---:|
| Fallen Hoplite | 2:15 | 4:35 | 3:29 | 5:09 | 12:10 |
| Hecate | 1:40 | 4:55 | 2:16 | 8:28 | 4:35 |
| Atalanta | 3:03 | 5:08 | 2:15 | 5:25 | 5:02 |
| Keiana | 2:22 | 3:46 | 2:27 | 5:04 | 15:59 |

Actual enemy health damage during the first minute, relative to each character's
starter case. These include movement, targeting and choices; they are not
intrinsic stat multipliers or comparisons of unequal-duration total damage.

| Character | Gear only | Talents only | Gear + talents |
|---|---:|---:|---:|
| Fallen Hoplite | 1.58× | 1.98× | 2.42× |
| Hecate | 2.72× | 2.51× | 2.73× |
| Atalanta | 3.03× | 2.58× | 3.38× |
| Keiana | 0.95× | 1.55× | 1.63× |

Second-seed checks:

| Character | Rare + talents | Unique + talents | Interpretation |
|---|---:|---:|---|
| Hecate | 4:31 | 13:55 | First-seed ranking reversed; no reliable evidence that Ember of Hecate needs a buff. |
| Keiana | 4:48 | 16:23 | Earthsplitter advantage repeated; both Unique runs reached the Warden and died to Soul Tithe. |

## Five main findings

1. **The opening is already punishing for these starter builds.** All four died
   between 100 and 183 seconds. Rare gear added 225 Maximum Life: 100→325 for
   Hoplite, 80→305 for Hecate, 90→315 for Atalanta and 110→335 for Keiana.
   Talent-only allocations increased first-minute damage by 55–158% but added
   no Maximum Life. Gear therefore has a strong defensive role; shorter talent
   survival is not proof that talents reduce power. There is no evidence here
   supporting another universal starting-damage nerf.
2. **Earthsplitter is the clearest item outlier.** Keiana survived 959 versus
   304 seconds on the first seed and 983 versus 288 on the second. Her weapon
   supplied 86% and 66% of actual damage in the Unique runs. The item combines
   +60% damage, +60% reach and a wider sweep with 40% longer attack cycles;
   reach also changes the bot's orbit distance. The complete item is strong in
   this policy, but the comparison does not isolate its effect from its affixes.
3. **Power rolls strongly affect outcomes and damage distribution.** Hoplite's
   Styx Thorn run lasted 730 seconds, but Stone Ward and Bird Swarm supplied
   47% and 34% of damage, while the spear supplied only 8%. This does not prove
   the spear itself caused the survival gain. Hecate's Rare/Unique ranking
   reversed across seeds. The batch acquired 23 distinct Power IDs; four runs
   collected all six rewards. Many Powers and talent branches remain untested,
   and the bot deliberately favors Stone Ward/Thornlash.
4. **Healing was scarce in this policy.** Eighteen runs received no healing.
   Four runs each collected one heart, restoring about 46–57 Life. Keiana's two
   long runs received 61.4 and 70.2 total healing; repeatable healing contributed
   only 11.1 and 13.6 of those totals. This does not support another blanket
   healing nerf. It also does not measure deliberate shrine/spring use or a
   player actively prioritizing hearts over scrolls.
5. **Late progression and pressure deserve targeted follow-up.** Keiana's first
   Earthsplitter run rose from run level 50 at ten minutes to 85 at boss arrival,
   despite the 25% XP cut. That run earned at least 8,042 run XP by death; this
   is run progression, not permanent character XP. Archer Volley ended 10 runs,
   Minotaur Fissure Lanes four, and Asterion's Labyrinth Stomp two. Those are
   useful pressure hotspots to inspect, not proof that those attacks are unfair.
   Only two runs reached the final boss, leaving broad boss balance unresolved.

## Proposed changes — not applied

- **First controlled tuning experiment:** reduce Earthsplitter's reach bonus
  from +60% to +40%, keeping damage, sweep and attack-cycle drawback unchanged.
  Compare the same two seeds and a human run before considering a damage nerf.
  This targets its repeated crowd-control/range advantage rather than all swords.
- **If slower late run leveling is desired:** keep the current 25% XP award cut
  and opening thresholds, but test increasing each next-level cost by 3 XP
  instead of 2 after run level 30. This would make the level-60 cost 156 instead
  of 126, while retaining the earlier curve. Do not change permanent XP again
  based on this result.
- **Hold general damage, healing and Ember of Hecate tuning.** The starters
  already die early, repeatable healing is small, and Hecate's item ranking is
  seed-dependent. Do not nerf Stone Ward or buff the staff solely from these
  policy-biased totals.

Highest-value next check: a short human comparison of Keiana's matched Rare
weapon and Earthsplitter, plus review of the 2–5 minute archer/Minotaur deaths.
Before interpreting bot survivability more broadly, separately test whether
letting emergency heart collection override its scroll goal changes the outcome.
Neither follow-up was run here; the 24-simulation limit was respected.

## Verification and limitations

Source hashes remained unchanged throughout both batches. The editor compile
succeeded; the pre-existing unrelated `RogueArtPreviewAudit`
C4701 warning remains. All 24 reports validate one attempt, normal health,
fixed-step timing, zero starting Powers, neutral quests/difficulty, exactly 0 or
25 spent talent points as intended, identical paired equipment/talents, and
weapon-only Signature replacements. Offers were eligible, acquisition counts
matched collected scrolls, and reward/Power IDs were distinct. All four complete
six-scroll flows retained six separate Powers. No confirmed gameplay bug was
established by this audit.

Actual health damage excludes overkill. Echo is already included under its
original damage source; existing telemetry cannot report it separately.
Delivery tags overlap and must not be summed. Snapshots cover minutes 1, 5, 10,
boss arrival and the end when reached; most runs did not reach later snapshots.
Matching initial seeds does not force identical later offers or combat RNG after
different builds produce different kills, paths and rewards. Single-policy bot
performance and two targeted repeat pairs cannot establish human win rates,
whole-tree talent balance, all-item balance or every Power's strength.

Evidence:

- [Compact results and comparisons](../Saved/Validation/CharacterBalance/Summary-0.20.3.json)
- [Exact starting profiles](../Saved/Validation/CharacterBalance/Summary-0.20.3.profiles.json)
- [All 24 result rows](../Saved/Validation/CharacterBalance/Summary-0.20.3.md)
- Raw reports, logs, command lines and source hashes are under
  `Saved/Validation/CharacterBalance/Progression203-Primary` and
  `Saved/Validation/CharacterBalance/Progression203-Followup`.
- [Reusable runner](../Scripts/run_character_balance.ps1) and
  [summary script](../Scripts/summarize_character_balance.py).
