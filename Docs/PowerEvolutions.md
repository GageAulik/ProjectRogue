# Power Evolutions

Current 0.24.0 rules: [Unleashed cadence and scaling](UnleashedCadenceAndScaling.md),
[all 58 Evolution branches](EvolutionUnleashedLedger.md), and the
[upgrade compatibility matrix](PowerUpgradeCompatibility.md) supersede earlier
offensive timing and Evolution damage-budget expectations. Independent source
damage now includes a 1.5 multiplier, and the existing numerical tracks have
the revised coefficients recorded there. Historical measurements and research
values below remain labeled for their original version.

See the [spell delivery ledger](PowerAscensionDeliveryLedger.md) and [Moon Scythe / companion ledger](EvolutionCompanionLedger.md) for branch geometry, timing, damage coefficients and ordinary-upgrade compatibility.

September 30, 2026. This is the current progression, pickup and interface
contract. It supersedes earlier design proposals requiring Power Rank 3,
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

The Shores of Styx and Ashen Dunes each initially provide **one** Divine Spark.
`RogueMaps::EvolutionOpportunities` is the chapter configuration boundary for
future allowances. The implementation currently supports one reward record
per configured chapter; increasing the number requires extending that record
collection as well as changing the configuration.

The Spark is available from the start at a reachable exploration destination
away from spawn, both initial Power Scrolls, and the Ambrosial Spring. Checked
routes follow permanent arena walkways, including bridge crossings. Placement
retries instead of advertising inaccessible terrain. Its original art is a
cracked bronze vessel holding a divine flame.

The off-screen icon uses the same smooth perimeter placement and arrow behavior
as Power Scrolls, with its own silhouette and yellow outline. It enters the
same marker separation calculation rather than competing through a second
independent placement system. Collection removes its marker.

Collection banks a Spark and does not spend it. A player with no eligible power
keeps the Spark and receives the three-upgrade explanation instead of an empty
choice screen. Pickup bonuses, magnets and final-encounter gathering cannot
collect it remotely. The six Power Scroll opportunities remain unchanged.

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

After the third successful purchase, a dedicated notice announces that the
power can evolve. This notice has its own queue and is drawn above subsequent
level-up choices and other menus. Each power announces eligibility once per
run. Unrelated combat announcements cannot replace it. The notice is temporary;
the eligibility label in the build overview remains available afterward.

The Powers overview shows the banked Spark count and **Evolve a Power** action.
Without a Spark or eligible power, the action is disabled. Selection first
shows every eligible owned power (up to all six), then that power's two branch
cards. The chosen branch is committed with its payment in one transaction.
Back returns to the preceding selection page; cancellation spends nothing.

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
