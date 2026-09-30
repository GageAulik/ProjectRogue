# Evolution design history

The proposals below record the earlier design discussion. The September 30
implementation supersedes the formerly undecided acquisition method with
three committed improvements to an owned power and a separately collected
Divine Spark; see `PowerEvolutions.md` and the current numerical ledger. They
do not consume any of the six Power Scroll opportunities. Existing
`PowerEvolution.*` IDs still denote ordinary upgrades. The nine Legendary-only
single-rank parents remain deferred; the 29 ordinary parents are the current
major-Evolution scope. Historical design rows are not validation evidence.

| Parent | Major transformation / visual payoff | Required design decisions and compatibility | Tradeoff / scaling direction | Tests before implementation |
| --- | --- | --- | --- | --- |
| MoonScythe | An orbiting lunar storm of returning blades | Owned parent; decide interaction with Twin Moons, Return Flight and Moonwake | Persistent coverage must trade cast burst or reach; retain per-blade pass accounting | Moving owner, terrain, reversal, count budget, Echo recursion, dense packs |
| PestilentBloom | A mobile plague grove with visibly advancing roots | Owned parent; preserve Contagion limits and define Wither footprint during travel | Mobility trades stationary growth or lifetime; no regeneration or maximum-Life farming | Root/path collision, branch attribution, death chains, streaming and rebasing |
| SearingBrand | A sustained dragon-shaped fire stream | Owned parent; define whether critical hits start or replenish the stream; preserve Lingering Brand and Kindled Burst meaning | Continuous damage consumes finite stored heat and a declared total budget | Stop/start timing, terrain, target loss, partial ticks, status refresh, no duplicate critical procs |
| SacredGround | A moving protective procession with a transformed sanctuary | Owned parent; separate Mercy/Consecration and any defensive benefit from damage cadence | Greater mobility trades shared pulse damage or area; healing receives no automatic increase | Shared crowd budget, capped healing frequency, cast cancellation, formation clarity |

Ordinary numerical ranks and modest delivery upgrades ship separately in
0.22.0. The researched source upgrade log, including incomplete Bard entries
and unresolved numerical values, remains in `HallsOfTormentAbilityAudit.md`.
