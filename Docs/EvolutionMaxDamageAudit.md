# Evolution maximum-investment damage audit

This audit measures the current combat implementation. It does not change balance,
build a playable release, or prove a human win rate.

## Comparison rules

- Cover all 29 supported powers, each unevolved and with either of its two
  Evolutions: 58 Evolutions plus 29 matched baselines.
- Test Potency and Breadth separately. They cannot coexist in a legal build.
- Purchase each applicable capped upgrade to its authored maximum and highest
  legal rarity. Purchase an uncapped upgrade exactly five times in total. Lunar
  Volley therefore has five purchased ranks; this is a comparison budget, not a
  new gameplay cap.
- Commit real selection transactions so ownership, prerequisites, rarity rules,
  cadence investment and Evolution eligibility remain active. Use a real Divine
  Spark collection and Evolution transaction. A detached transient profile holds
  explicit synthetic prior-run mastery evidence; player saves are never used.
- Include required supporting powers for Conduction, Wild Concord and Funeral
  Rites. Attribute their damage separately. Ordinary upgrades remain distinct
  from Evolutions. Record every purchase, final rank, rarity and exclusion.
- Use neutral gear and permanent talents with the default spear. Preserve the
  character's calculated combat stats and purchased upgrades. These are maximum
  investment fixtures at a fixed run level of 20, not a claim that so many
  purchases are available by level 20 in an ordinary run.

## Crowd fixtures

Each case runs five seconds of warmup followed by 30 measured seconds at 60 Hz.
The continuous simulation retains normal cast clocks, projectiles, statuses,
summon attacks, deaths and kill callbacks. Warmup attacks can continue into the
measured window; warmup damage is excluded.

The durable fixtures contain 100, 250 or 500 targets with one million Life,
restored between frames without clearing statuses or changing hit behavior. A
lethal hit fails the fixture. Signed and absolute floating-point rounding error
are reported alongside actual and resolved damage. These crowds measure sustained
coverage; they do not reproduce low-Life executions or a normal kill loop.

The mortal fixture contains 250 Dune Hoplites using the production health and
resistances at minute 18 of Ashen Dunes on default difficulty. Dead targets are
replaced every half second after real death callbacks. This replenishment rate
can limit kill throughput; overkill and minimum remaining population expose that
limit. Their measured spawn Life is 423.848999, so continuous full replacement
supplies approximately 211,924.5 Life per second and 500 kills per second.
An empty crowd proves it ran out of live targets at least once; it does not
measure how long the power waited, and a nonempty crowd does not prove every
attack could find a suitable target. It is not an unlimited supply of enemies.

Enemies occupy a hex lattice with 60-unit spacing and a small opening around the
hero. Larger crowds have larger footprints. Terrain and enemy attacks are absent;
the hero follows the same movement path and rotating aim in every paired case.
Normal weapon attacks supply real critical and basic-hit triggers. A one-damage
incoming hit each second supplies retaliation opportunities. Funeral Rites and
Soul Harvest receive a documented auxiliary kill opportunity each second through
an actual short-lived summon and a one-Life prey target. Neither that prey's
damage nor unrelated supporting damage contributes to the focal power total.
Supporting statuses and trigger opportunities remain active, so this is a
support-assisted maximum-investment comparison, not a power acting alone.

## Accounting and limits

A development-only observer records actual Life removed before victims die or
despawn. It splits secondary damage attribution without adding the hit twice.
Source totals must reconcile with the existing run report, and recorded last-hit
kills must reconcile with actual enemy deaths. Overkill is damage beyond the
victim's remaining Life, kept separate from actual Life removed.

Delivery tags overlap: an attack can be both a summon attack and area damage.
Do not sum those categories. `evolved_summon_attacks` counts Evolution attack
releases only; source hit counts also include normal summon attacks. Observed
victims, casts, hits, weapon volleys, kills and peak actor populations accompany
the damage measurements.

The harness imposes no new attack or chain cap. Each case has a wall-clock
timeout, with an independent process watchdog for a frame that never returns.
Timeouts and incomplete measurements are failures, not zero-DPS results.
Simulation elapsed time includes harness work and may compete with a running
game; it is not renderer performance or a reliable in-game frame-time benchmark.

## Reproduction and evidence

Compile `ProjectRogueEditor` before running the focused native automation test
`ProjectRogue.Evolutions.MaxDamageAudit`. The runner
`Scripts/run_evolution_max_damage_audit.ps1` requires a unique output label,
defaults to six pilot cases, and accepts parent, scenario, specialization, seed,
duration and limit filters. `-Full` selects all matching cases; an unfiltered full
run contains 696 cases. It launches the headless editor with an isolated user
directory and never opens the playable game.

Outputs go to `Saved/Validation/EvolutionMaxDamage/<label>`. Per-case JSON files
and append-only JSONL/CSV results survive interruption. Each run records source
hashes, revision, method, arguments, progress, process result and automation logs.
Use `Scripts/summarize_evolution_max_damage.py` to produce searchable HTML,
CSV, full JSON and comparison tables. Baseline ratios must match parent,
specialization, crowd, seed, timing, target profile, source hashes and purchases.
Incomplete cases receive no baseline ratio. Recheck only identified outliers with additional
seeds instead of multiplying the entire matrix unnecessarily.

The completed [result report](EvolutionMaxDamageResults.md) covers 696 primary
cases and 24 additional seed checks. All retained cases completed with zero
unresolved validation findings. Its links include the searchable comparison
tables, purchase manifests, source verification and preserved retry evidence.
