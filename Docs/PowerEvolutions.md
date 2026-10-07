# Power Evolutions

Current source rules, October 7, 2026: Spark collection requires an eligible
unfunded power and immediately starts a mandatory Evolution choice. The
[fractional Ascension coverage ledger](Fractional-AscensionCoverage.md) defines
damage for all 58 Evolution branches. Every transformed damage event derives
from its corresponding current unevolved parent component at 10%, replacing
earlier Ascension phase multipliers, amplified impacts and cast-wide budgets.
Ordinary parent upgrades still improve that reference. Damage does not depend
on the number of purchases made before or after Evolution.

[Unleashed cadence and scaling](UnleashedCadenceAndScaling.md),
[the earlier branch ledger](EvolutionUnleashedLedger.md), the
[spell delivery ledger](PowerAscensionDeliveryLedger.md) and
[Moon Scythe / companion ledger](EvolutionCompanionLedger.md) retain historical
0.24-era descriptions and measurements. Their superseded Evolution damage
coefficients are not current tuning targets. The
[upgrade compatibility matrix](PowerUpgradeCompatibility.md) remains a useful
index of ordinary upgrades; the fractional ledger records retained damage
relationships and exceptions. Implementation and validation are reported
separately; these source rules do not establish a new published build.

## Damage inherited from the parent

Use one corresponding parent hit, tick, projectile or summon strike after its
current rank, rarity and ordinary modifiers. A bird uses one Bird Swarm tick;
a spectral archer bolt uses one ordinary arrow, not a whole volley. Apply the
10% conversion once. Every independent permitted hit receives that fraction;
do not divide it among the transformed power's birds, projectiles or victims.
Existing per-phase duplicate-contact safeguards remain intact.

Ordinary conditional bonuses, type bonuses, defenses and Echo relationships
apply once through their usual paths. Independent Burning, Bleed and Decay
payloads derive from the corresponding parent damage rate. Status damage
derived from an already converted hit does not convert again. A newly committed
attack captures the current upgraded parent; an existing committed summon
attack retains its damage/status snapshot until it finishes.

The retained ordinary attacks are explicit: both Cinder Trail branches keep
their base trail, Titan's Boulder keeps ordinary orbiting-stone contacts, and
Moon Hunt keeps its first two ordinary wolf bites. Their additional transformed
attacks are fractional. Mountain's Embrace changes stone contacts themselves,
so those contacts are fractional. Evolved Moon Scythe has no separate
full-strength outbound hit; ordinary Lunar Volley and Return Flight damage
relationships still apply.

Attack counts, phases, movement, seeking, artwork and cadence remain distinct
from per-hit damage. Many fractional hits can still produce large totals, so
single-target and crowd measurements remain necessary. No upgrade-count damage
multiplier is added, and three improvements still govern eligibility only.

The progression contract established September 30 remains in effect, with the
pickup and interface updates documented here. It supersedes earlier proposals requiring Power Rank 3,
maximum rank, or three different attached upgrades. Implementation and its
verification must be reported separately; adding a test or capture fixture is
not evidence that it passed.

## Three improvements to the same power

Acquiring an independent power starts its Evolution progress at **0/3**.
Three subsequent successful selections improving that power make it eligible.
Base-rank improvements, learning an attached upgrade, raising an attached
upgrade's rank, and meaningful rarity increases each count once. A choice that
changes rank and rarity still counts once. Repeated purchases are valid.

For example, acquiring Moon Scythe and choosing Lunar Volley three times makes
the Rank-1 Moon Scythe eligible. A mix of Full Moon, Return Flight and a parent
rank increase also qualifies. These histories must be counted when choices are
committed: final rank and rarity cannot reliably reconstruct the history.

Acquisition itself, shared passives, equipment, permanent talents, shrine
effects, weapon upgrades, rerolls, locks, banishes, cancellation and rejected
or stale selections do not count. Parent relationships come from the actual
power catalog, not an arbitrary prerequisite or ID prefix. Existing
`PowerEvolution.*` entries remain ordinary upgrades with their saved identities.

Counts are keyed by the stable parent Power ID and stop advancing once the
three-selection threshold has been reached. There is no separate rank gate,
mastery quest requirement, character-level gate, or requirement to own different
upgrades. Each power has at most one major Evolution per run.

## Divine Spark

The Shores of Styx provide **no** Divine Spark, the Ashen Dunes provide **one**,
and the Mourning Causeway provides **two**.
`RogueMaps::EvolutionOpportunities` is the chapter configuration boundary for
future allowances. Each reward has its own durable collection and guardian
records; the two Causeway chalices may be cleared and collected in either order.

The Spark is marked from the start at a reachable exploration destination
away from spawn, both initial Power Scrolls, and the Ambrosial Spring. Checked
routes follow permanent arena walkways, including bridge crossings. Placement
retries instead of advertising inaccessible terrain. Its original art is a
cracked bronze vessel holding a divine flame; the Causeway uses its golden Chalice.
The Dunes destination is 21–27 chunks (32,256–41,472 units) from spawn,
compared with the former 7–11-chunk search. Causeway chalices occupy opposite
courts at logical X = −110,592 and +110,592, three times the October 2 source
distance of ±36,864. Chapter III exploration Scrolls move from ±7,680 to
±23,040; other fixed progression discoveries and their courts move three times
farther along the bridge while retaining reachable lateral offsets. The
thirty-minute boss and champion-earned Scroll locations remain unchanged.

The reward is sealed by five local guardians. The Dunes roster is a Bronze
Guardian, two Bronze Sentinels and two Ember Lamias. Each Causeway chalice has
an Oathbreaker Captain, a Grave Cantor, two Oathbound Hoplites and a Winged Keres.
Defeat all five and earn Evolution eligibility to collect the Spark. The encounters reserve their own actors,
retry failed spawns, never award Power Scrolls, and do not wait for scheduled
elites, formations or bosses. Unslain guards retain their health and logical
positions across streaming. Guards lured beyond their home area physically walk
back after committed attacks and recovery, remaining active until that return
finishes. Other off-screen guards stop simulating far away and resume when
approached; none can be recycled into the ambient pursuit stream. Destroying a presentation
does not count as a kill or reset cleared slots.

The off-screen icon uses the same smooth perimeter placement and arrow behavior
as Power Scrolls, with its own silhouette and yellow outline. It enters the
same marker separation calculation rather than competing through a second
independent placement system. Collection removes its marker.

An unavailable Spark remains shielded in the world. Three committed improvements
to an owned, unevolved, supported power satisfy its eligibility requirement;
already held Sparks reserve eligible powers. When eligibility and guardian
completion both permit collection, its shield drops. This updates as choices
are committed, including after evolving the last eligible power.

Collection immediately opens the Evolution choice and pauses combat. The player
must select a valid power and branch before play resumes; there is no close,
cancel or deferral route. The collected Spark is spent exactly once with the
successful Evolution. Invalid selections spend nothing and keep the choice open.
Pickup bonuses, magnets and final-encounter gathering cannot collect Sparks
remotely. The six Power Scroll opportunities remain unchanged.

The durable record owns identity, logical destination and collection state.
Nearby pickup actors are disposable presentations: unloading and recreating
them cannot duplicate the reward. Collection validates the actual registered
actor, reward identity, proximity and current run phase. Actor callbacks from
an earlier descent cannot consume a later reward. Logical coordinates handle
arena rebasing and engine origin changes separately.

## Existing interface, small additions

Ordinary choice descriptions append **Evolution progress: 1/3 → 2/3** when the
selection belongs to a supported owned power. Build cards and inspection show
the current count, **Eligible for Evolution**, or the chosen Evolution name.
Existing rank, rarity and card artwork remain in place.
Chapter I omits Evolution progress, readiness announcements and the Evolution
action because that chapter supplies no Spark. Ordinary upgrades still work.

An evolved power's owned description shows its selected branch behavior.
Numerical parent summaries in inspection and current/next rank previews are
labeled **Base power reference (before Evolution)**. They describe the component
being improved, not the damage of each new evolved hit or an entire volley.
The internal conversion coefficient is not added to player-facing descriptions.

After the third successful purchase, a dedicated notice announces that the
power can evolve. This notice has its own queue and is drawn above subsequent
level-up choices and other menus. Each power announces eligibility once per
run. Unrelated combat announcements cannot replace it. The notice is temporary;
the eligibility label in the build overview remains available afterward.

The Powers overview shows the available Spark count and **Evolve a Power** action.
Without a Spark or eligible power, the action is disabled. Collection opens the
required choice immediately. Selection first
shows every eligible owned power (up to all six), then that power's two branch
cards. The chosen branch is committed with its payment in one transaction.
Switching eligible powers is allowed within the choice. Back, Escape, controller
cancel and overview/pause shortcuts cannot dismiss a required choice. Successful
commit closes that choice and resumes combat.

Evolution preserves the same independent-power slot, ownership, rank, rarity
and acquired upgrades. No Rank 4 is created. Ordinary upgrades can still be
offered if they remain meaningful. Evolutions are absent from both the
ordinary level-up catalog and Power Scroll drafts. Reroll, banish and lock
budgets are not used by Evolution selection.

## First-release coverage and deferrals

The separate `RoguePowerAscension` catalog defines two major branches for each
of 29 ordinary parent powers. New identities use `PowerAscension.<Parent>.<Key>`
without renaming or repurposing any earlier entry.

The nine Legendary-only single-rank parents remain deferred: Olympian Tempest,
Wrath of Ares, Eternal Winter, Deluge, Unbroken Oath, Wild Hunt, Army of the
Forgotten, Procession of Styx and Stolen Time. Their acquisition and ordinary
upgrades remain functional. They receive no eligibility notice in this release.
An ordinary supported power reaching Legendary rarity remains eligible under
the same three-selection rule.

There is currently no supported persisted active-run checkpoint in this project.
Evolution counts, choices, Spark state and notice queues remain in the live
run object across menus, streaming and rebasing, then reset on the next run.
Permanent saves and identities are unchanged. A future run-checkpoint
implementation must serialize these fields explicitly and must not infer
historical purchases from rank or rarity when loading an older checkpoint.

## Verification entry points

- `ProjectRogue.Evolutions.ThreeCommittedImprovementsAndTransactionalSelection`
  exercises acquisition at zero, repeated purchases, mixed rank/rarity
  improvements, Legendary exclusions, retained upgrades, one-time payment,
  stale selection rejection and reset.
- `ProjectRogue.Evolutions.DivineSparkRouteStreamingBankingAndRebase` exercises
  the separate reward budget, checked route, proximity, early banking, marker
  removal, actor identity, rebasing, magnet exclusion and reset.
- `Scripts/run_ascension_review.ps1` records all branch deliveries as real
  fixed-step gameplay frames, with optional parent/branch filtering and a
  separate UI-only mode. It uses an unattended detached profile and user
  directory, compares protected player files, and exits automatically.
- The UI audit records Spark marker/world presentation, the third-upgrade
  notice above a queued choice, eligible overview, all six eligible parents,
  and branch cards at 1920×1080 and 1600×900.

Capture metadata includes measured enemy Life loss, transformed casts/hits,
summon attacks, projectile travel and animation-frame changes. These controlled
delivery fixtures do not by themselves establish final game balance or replace
human playtesting. Report actual completed checks and inspect clips before
claiming visual completion.
