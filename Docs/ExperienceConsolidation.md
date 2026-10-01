# Experience crystal consolidation

The normal visible crystal budget remains `MaximumExperiencePickups = 256`, clamped to 32–512. Below that budget, ordinary drops remain individual crystals. Overload combines only the excess nearby idle crystals, stopping as soon as the budget is reached. It does not collect XP for the player or collapse a normal field into a few large gems.

## Exact rewards and appearance

- Every crystal stores a signed 64-bit positive **raw XP** payload. A merge adds the two payloads exactly, without rounding to a tier or changing drop rolls.
- Existing appearances promote at 1, 3, 8, 25 and 75 XP. A 76-point crystal remains 76 points with the existing red appearance; the visual threshold is never a reward cap. Combined crystals use the same small approved silhouette and size.
- Collection applies the existing 0.75 run-XP factor, character XP multiplier and achievement bonus once. The run-XP bank is now 64-bit. A portable bounded integer multiplication preserves low input bits even above double's exact integer range; fractional XP continues across arrivals.
- Unrepresentable ledger totals are explicitly rejected before insertion (ID 0 and a diagnostic count). Unrepresentable scaled credits leave the original crystal pending instead of consuming it. No accepted reward wraps or silently saturates.
- `GetCollectedShardCount()` continues to count original source drops, including sources inside a combined crystal. Magnet pending counts and pickup sounds count actual remaining crystals: one sound per arrival, with no backlog for absorbed sources.
- Permanent character XP remains the separate run-participation calculation. Crystal consolidation does not grant it.

## Protection, streaming and presentation

Boss/victory records opt into protection at creation; their IDs never merge. Global magnet claims and locally attracted crystals are also protected. A crystal spawned after a magnet remains unclaimed. The new drop ID survives a normal merge; the absorbed ordinary ID is retired atomically alongside its density marker and actor.

Logical positions, raw amounts and the minimap density ledger survive unloading and rebasing. The surviving crystal keeps an existing world position rather than being pulled to the player. Remote crystals do not make a fresh nearby field consolidate below the normal visible budget. Spatially isolated or protected excess remains virtual until safe consolidation or collection is possible; the actor cap still applies. This is deliberately a soft limit on logical records, not a rule that deletes distant XP.

The merge index uses 400-unit cells, a fixed nine-cell stencil and a maximum 600-unit separation. Each search examines at most 64 candidates. An overloaded refresh tries at most 32 round-robin seeds. Protected and claimed records are removed from this index; there is no quadratic all-pairs search. The chosen pair must pass a short ground/obstacle clearance proof through loaded terrain; blocked or unloaded routes keep their separate logical rewards. This proof uses at most 31 samples and is performed once per search, not for every candidate. The existing presentation refresh still visits logical records to reconcile distance/streaming state, so this is a bounded merge-search improvement, not a claim that all ledger work is constant time.

XP actors are pooled. Retirement hides/disables an actor and clears its collection ID before credit is awarded; reuse resets flight, consumed, art and position state. Idle remote presentations return to the pool, while both local and global flights retain priority. Reset destroys the active/pool presentations and clears amounts, indices, markers, source counts and diagnostics. IDs remain monotonic for the ledger's lifetime, so a delayed prior-run callback cannot claim a new run's crystal.

A large credit opens the normal level-choice pause while preserving its bank. If no choices remain, fallback processing grants at most 16 levels in one call, then resumes on later playing ticks. It never loops through an arbitrarily large bank synchronously.

## Focused validation

`ProjectRogue.Experience` automation covers:

- Exact full-width scaling, 5-billion credits, signed 64-bit limits, fractional bonuses and appearance thresholds.
- No merging at/below the cap; one merge for one excess crystal; complete normal population after overload.
- No merging through physical obstacles; unsafe excess stays virtual without losing XP.
- Exact raw totals, minimap totals, actor reuse, source counters, duplicate collection and reset.
- Boss protection, global/local attraction, future drops after magnets and pause behavior.
- A 5,000-drop overload with measured merge/search/candidate/allocation counters, distant travel and rebasing.
- Rejected overflowing totals and credits, retained unpaid records, level-choice pauses and bounded fallback continuation.

The existing world magnet lifecycle test checks one sound per actual combined-crystal arrival while retaining all original source-drop and reward-conservation assertions. It also verifies that distant unloaded drops cannot force a below-cap local field to merge. All experience tests and that lifecycle regression passed in `Saved/Validation/MourningCauseway/Runs/Retry01`. The seeded CPU comparison is linked from the integrated review; it preserves all 55,000 raw XP from 10,000 drops with a full 256-actor field and makes no overall frame-rate claim.
