# Unleashed cadence and ordinary investment — 0.24.0

This is the implementation ledger for the September 30 offensive cadence and
ordinary-upgrade pass. It supersedes the old rule allowing damage-only parent
purchases to keep an unchanged attack interval. This document describes the
implemented source rules; release validation must record actual executed tests
and measurements separately.

## One source owns its investment

`URogueDivinity` records every successful ordinary purchase in two run-local
maps: a 64-bit total purchase count and a double-precision accumulated attack-rate
investment. Both are independent of `EvolutionImprovements`, which deliberately
stops at three because it answers only whether Evolution is available.

A committed improvement adds `0.18 × (next rank × next quality − previous rank
× previous quality)` to its source. Quality uses the existing rarity table.
Parent acquisition adds zero; learning an attached behavioral or numerical
upgrade adds one investment. A rank-and-rarity improvement remains one purchase,
with the corresponding weighted gain. A rarity-only promotion remains useful
at maximum rank. Repeatable Lunar Volley retains fixed Common quality and adds
another 0.18 each time, without a gameplay purchase limit.

The offensive period combines its existing specialization and explicit
Swiftness effects with `1 / (1 + accumulated investment)`. A specialization
that carries a slower-recovery drawback receives enough cadence investment to
offset that slowdown before its ordinary positive increment. Its net purchase
still shortens the real offensive interval. Saved ranks, IDs and authored
specialization benefits and drawbacks remain separate.

Purchase recording happens immediately before the validated rank/rarity
mutation in `AcquireChoice`. Draft generation, locks, rerolls, banishes,
cancellations, failed acquisition, initial power acquisition and Evolution
selection never record a purchase. All offer routes retain the same ownership
and meaningful-change checks. Reset clears the maps and trigger credit.
Pending source cooldowns, flock accumulation, trail ticks, timed soul income and
persistent evolved clocks preserve their completed fraction at the new period,
so the faster cadence starts as soon as the choice menu closes. Purchases do not
advance game time, heal, or shorten protected healing and reformation clocks.

## Actual clocks and previews

The same override-aware timing API drives preview and committed runtime:

- Timed powers use their offensive cast interval.
- Bird Swarm and Cinder Trail use damage-pulse intervals.
- Every acquired summon source uses summon attack cadence; Soul Harvest also
  accelerates its timed soul production. Shared summon passives remain separate.
- Stone Ward uses orbit duration, preserving contact-based hits.
- Riptide, Divine Reprisal and Wild Hunt accumulate source-specific release
  credit from basic attacks. Descriptions report the average release interval
  at the current weapon speed rather than promising fractional basic attacks.
- Attached weapon upgrades invest only in that Weapon Power. Its current combat
  interval and explicit native speed modifiers produce the exact preview.
  This includes `Sword.MoonDance` / Moonlit Renewal: its purchase speeds Sword
  Slash, while regeneration retains the existing Life-per-second rank/rarity
  formula. The cadence factor never multiplies regeneration.
- War Cry improves only its own timed buff release. Pure healing and defensive
  recovery clocks retain their protections.

The same source cadence feeds offensive phases of evolved powers. Extra pulses
or emissions carry the new per-hit Evolution damage profiles; they are not
divided back into one old shared damage budget. Healing does not inherit these
attack clocks. Status lifetime, summon lifetime and reformation remain distinct.

Soul Harvest uses one source request factory for newly harvested ghosts, queued
ghosts awaiting deployment and living temporary ghosts refreshed by the summon
director. Strength and cadence therefore remain effective after the original
summon, and Potency/Breadth retain their health, lifetime and reach effects.
Timed soul production drains its own due clock every playing frame; the
formation maintenance interval no longer quantizes that income. Kill-count
income still needs six kills and remains separate from timed production.

Parent Now/Next text, fixed behavioral choices and repeatable choices all include
visible timing changes. Interval comparison formatting increases decimal
precision when needed. Ordinary damage and percentage values remain whole
numbers. The six acquired-power boundary, three-upgrade Evolution requirement,
Divine Spark payment and the nine deferred Legendary-only parents are unchanged.

## Ordinary upgrades strengthened

The 76 existing attached tracks retain their IDs, ownership, rank limits and
effect domains. Common per-rank values changed as follows; each track's own
rarity still scales its signed effect exactly once:

| Family | Before | After |
| --- | ---: | ---: |
| Strength, including source-specific summon damage | 20% | 30% |
| Swiftness | 10% | 15% |
| Default Reach area and size | 15% | 20% |
| Momentum travel speed / Stone Orbit | 15% | 25% |
| Targeting range / Ice Advance | 15% | 20% |
| Quickening Vines growth speed | 20% | 30% |
| Early Blossom growth speed | 25% | 35% |
| Gathering Heat growth speed | 20% | 30% |
| Rift Force damage | 10% | 30% |
| Full Moon damage / blade reach | 15% / 10% | 25% / 15% |

These are explicit Styx balance adjustments. Source links identify the original
family inspiration, not a claim that these coefficients reproduce another
game's current values. Existing flat bonuses and Relentless Wave's signed
damage drawback remain intact. Every family additionally receives source-local
cadence investment when bought, making area, count, travel and conditional
builds useful alongside direct damage without strengthening unrelated sources.

Thunderbolt's Stormchain separately gains two full-damage jumps per rank and
15% Thunderbolt damage per rarity-weighted rank, so its investment also helps
against a lone target. The shared parent balance multiplier is implemented in
the power rules and does not apply to unrelated weapons or passive summons.

## Cadence regression evidence

`ProjectRogue.Divinity.CadencePreviewAndRealTiming` checks committed parent and
speed previews, actual scheduled casts, live Bird Swarm pulses and live summon
attack intervals. `CadenceMeaningfulOffersAndControls` covers ownership,
acquisition exclusion, locks/rerolls, duplicate confirmation and shared passives.
`AllPowerCadenceInvestmentsAndRarity` covers all 38 parent powers and both of
their numerical families, rarity-only promotions, War Cry and weapon timing.
`UncappedCadenceAcrossEvolutionAndRunReset` buys 24 Lunar Volley ranks, evolves
after the third, and checks continuing cadence gains, isolation and reset.
`CadenceFrameRateAndPauseInvariance` compares actual high-rate Bird Swarm pulses
at 15, 60 and 120 Hz and verifies that pausing emits nothing.

Existing ordinary catalog, numerical ledger, ownership, signed-effect and choice
tests remain, with their expected coefficient ratios updated.

The `Unleashed02` native run recorded **Success** for each of the following
tests in `Saved/Validation/PowerRetrofit/Unleashed02/Native.log`, including the
later Soul Harvest lifetime and Searing Brand drawback preview assertions:

| Test under `ProjectRogue.Divinity` | Evidence established |
| --- | --- |
| `CadencePreviewAndRealTiming` | Parent rank/rarity and dedicated speed previews equal committed clocks; automatic cast scheduling, Bird damage-purchase pulses, live summon interval and Stolen Time acquisition preview. |
| `CadenceMeaningfulOffersAndControls` | Ownership and meaningful-offer gates; acquisition/reroll/rejection do not grant investment; pending cast and flock progress rescale; unrelated and protected healing clocks stay unchanged. |
| `AllPowerCadenceInvestmentsAndRarity` | All 38 parent powers, both numerical tracks per parent, rarity-only promotions, War Cry and weapon attachments preserve preview/commit agreement and ownership. |
| `UncappedCadenceAcrossEvolutionAndRunReset` | 24 committed Lunar Volley purchases continue before/after Evolution; the three-upgrade counter stays separate; source isolation, run reset and late Searing Brand drawback compensation. |
| `CadenceFrameRateAndPauseInvariance` | 100 offensive flock pulses per second over ten seconds at 15, 60 and 120 Hz, agreeing within one endpoint pulse; pausing emits none. |

These results establish the named cadence checks for that executable. They do
not certify a human playtest or later source edits. The targeted `Unleashed03`
rerun passed the remaining companion and legacy balance fixtures after their
specific corrections; the final validation report owns the full release test
and capture results. The source review inventory is in
`PowerUpgradeCompatibility.md`.
