# Mastery balance validation

September 15 implementation changes increase pressure modestly while the
six-power limit and individual weapon upgrades change build strength much more
substantially. Values below describe implemented tuning, not a human playtest.

- Opening spawn cadence is unchanged. After minute three, ambient cadence
  accelerates smoothly by up to 8% relative to the former schedule. Four enemies
  remains the maximum ambient group, and the fourteen-second recovery portions
  of ninety-second cycles remain intact.
- Late ambient pools favor shields, hounds and beasts. The fourth chapter's
  ranged/caster share changes from six of ten entries to two of ten, with close
  threats taking the other slots. The actual 90-second archer unlock stays intact.
- Ordinary late durability rises from 1.80 to 1.90 times the base stage scaling;
  elites rise from 2.40 to 2.55. Warden durability changes from 2.00 to 3.00 and
  Asterion from 1.00 to 1.10. After a measured nine-second boss kill, the Warden's
  fixed base health increases from 6,500 to 54,000 (386,308 health at minute 15
  before optional difficulty). An intermediate 18,000-base test still fell in
  15–16 seconds to complete builds, prompting this final fixed-budget increase.
  The independent difficulty multipliers are unchanged.
- The Warden's fourth phase-one attack now introduces River of Souls. All
  warning durations and the protected passage angle remain unchanged. Boss
  projectiles move 20 units/second faster; phase-two/three post-cast recovery is
  1.40/1.15 seconds (previously 1.60/1.35). Phase-one recovery remains 1.90 seconds.
  Late Warden contact scaling rises from 1.45 to 1.55; Asterion retains his damage
  but recovers in 1.85 rather than 2.00 seconds. Neither gains unavoidable contact
  damage during exposed recovery. Ordinary enemies gain no bullet-hell patterns.
- Warden soul bolts continue along their warned lanes through allied summons,
  damaging each ally at most once per projectile. Player contact still consumes
  the bolt, so allies beyond that impact take no damage. Ordinary enemy shots
  retain their first-ally collision. This prevents complete bullet interception
  by a dense army without changing telegraphs, gaps or projectile damage.

## Native checks

`ProjectRogue.Encounters.MasteryPressureAndReadableBoss` samples three seeded
900-second encounter schedules, checks the archer unlock/recovery/group limits,
and verifies late close-threat emphasis. It also exercises every boss projectile
pattern with maximum additional difficulty bolts, verifying warning durations,
projectile budgets and the preserved escape corridor.

`ProjectRogue.Combat.TypedDamageStatusesAndAttribution` checks typed damage,
status lifetime/ownership, real health accounting, shield behavior and boss-hit
counters. Existing Warden, encounter, shield-ring, flying-enemy and water tests
remain applicable.

`ProjectRogue.Combat.WardenProjectilesPierceAlliesOnce` drives actual projectile
ticks through two allies, a player and an ally behind the player; it checks
one hit per ally across frames and verifies ordinary projectile interception.

## Normal-rule engine simulations

Use the existing unattended `RogueBalance` world subsystem with the current
compiled game. It ticks the normal 900-second run, real combat, movement,
equipment, XP and actual generated upgrade choices; it never jumps the timer or
forces boss damage. Its named choice priorities now include individual weapon
upgrades and each character's specialization. Movement reads the same visible
warning geometry as a player and follows the counterclockwise convention.

Example arguments, after the project filename and `-game`:

```
-RogueBalance -RogueBalanceCharacter=FallenHoplite
-RogueBalanceLabel=Mastery-131071 -RogueRunSeed=131071
-RogueQuestAudit
-unattended -benchmark -fps=60 -NullRHI -nosound
-UserDir=<isolated validation directory>
-abslog=<isolated validation log>
```

Repeat for Hecate, Atalanta and StyxWolf, and additional seeds. Outputs go to
`Saved/Validation/ChronicleBalance/<label>/<character>/`. The JSON records
duration, level, survival, boss coverage, damage received, actual damage per
source, maximum power-slot count, weapon-upgrade choices, earned achievements,
achievement XP bonus and selected upgrade IDs/ranks. The text report adds type
breakdowns and the final equipment/build.

The baseline is a fresh legal starter. Hecate separately exercises skeleton and
ghost priorities. If these attempts fail to reach the deadline, the existing
driver may make an additional attempt with the gear, currency, permanent character
XP and cumulative quest receipts those attempts earned. Rewards use original run
IDs and the normal reward API; quest currency is evaluated once rather than
copied from each independent starter account. This retry is not a heavily
progressed character. Report it separately as `earned_progression_retry`.
Fresh/moderately/heavily progressed starting-profile coverage must be explicitly
identified in any final results; do not infer it from this retry policy.

For an explicit configured progression fixture, add
`-RogueBalanceProfile=Veteran`. This runs one attempt with defaults of character
level 25, gear level 15, ten difficulty ranks and 100 completed quests (+25% XP).
Optional `-RogueBalanceCharacterLevel=`, `-RogueBalanceGearLevel=`,
`-RogueBalanceDifficulty=` and `-RogueBalanceQuestCount=` set bounded alternatives.
The fixture equips the best legal items from 96 deterministic Rare-or-better
generated candidates, purchases difficulty ranks in catalog round-robin order,
and allocates legal talents. The quest count is explicitly configured with valid
catalog receipts; it does not represent simulated achievements. All starting
values are logged. These runs are labelled `configured_veteran`, never earned
progression, and use a transient account with no platform delivery.

Use measured **actual health damage**, not pre-mitigation potential or overkill,
when choosing mastery thresholds. Large per-source challenges may require
higher difficulty or dedicated builds, but must be checked against the actual
enemy-health budget and attainable contribution of each named power.
