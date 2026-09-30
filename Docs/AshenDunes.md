# The Ashen Dunes

## Late-run onslaught (0.21.4)

After 15:00, ordinary reinforcements build continuously toward Talos. A smooth
thirty-second entry ramp reaches twice the preceding build's density settings
at 15:30, then 2.5 times at 17:00 and three times at 19:00. Both reinforcement
rate and ordinary population capacity scale; the old quiet recovery windows
and low unfinished-encounter caps no longer empty the last five minutes.
Trials, lingering minibosses and brief post-encounter grace still moderate the
reinforcement rate. Actual nearby density depends on terrain and how quickly
the player defeats enemies; the multipliers are tuning targets, not guaranteed
on-screen counts. The first fifteen minutes and the Shores are unchanged.

The ordinary population ceiling rises from 414 to 828 / 1,035 / 1,242 at these
milestones. Restless Host applies once afterward, reaching 1,242 / 1,553 / 1,863
at rank five. Scheduled encounter reservations remain separate. At 20:00 the
late reinforcement ramp stops and normal boss support resumes. Surviving
enemies remain, but missed ambient waves are never queued for later delivery.

Two ordinary variants join eligible reinforcements after 15:00:

| Variant | Durability and damage | Special attack |
| --- | --- | --- |
| Armored Vanguard | Twice ordinary Dune Hoplite Life; 12% more damage | A 0.85-second lane warning followed by a short, terrain-clipped 240-unit lunge |
| Veteran Spellcaster | 80% more ordinary Ember Lamia Life; 10% more damage | A one-second warning followed by a single five-bolt spread whose gaps shift between casts |

Both retain ordinary walking speed, collision, contact cooldowns and reward
classification. They use distinct existing armor/staff animation sheets at
ordinary size and 48-pixel detail. These are not additional champions. Only a
minority of eligible infantry/casters become variants; ordinary enemies remain
the majority. Existing projectile-difficulty additions still apply to volleys.

Additional late ambient enemies carry a spawn-time scarcity factor for random
gear and hearts, retained if defeated after Talos arrives. It uses the greater
of the late density target and the new-to-old requested reinforcement rate,
including the previous quiet-window behavior. Existing difficulty normalization
applies separately. Fixed rewards, six Power Scroll opportunities, XP rules and
healing amounts remain unchanged.

## Combat presentation

All five ordinary enemies, four champions and Talos use authored animation
frames for movement, attacks and death. Attack-specific warnings use restrained
fills and crisp boundaries. Curved volleys show connected, terrain-clipped paths
including the player's collision allowance; these cues clear when fired. Ring
attacks preserve their two safe openings. Talos has distinct gestures for each
pattern and an exposed-core recovery, with falling-column art fitted inside its
warned lanes. Existing special-attack damage and timing are preserved.

Enemies on both expeditions strike immediately when a target enters valid close
range and their contact cooldown is ready. Contact is independent of casting,
ranged attacks and special recovery; it does not cancel the other ability.
Dodging and solid terrain protect the player. Ground indicators use only a clean
boundary, restrained interior and cast-progress fill, with no decorative markings.
Fired projectiles remain dangerous after source death or interruption and end
through their normal impact, flight or run-cleanup rules.

## Access and preserved progression

The Ashen Dunes is Chapter II, selected from the sanctuary's Embark panel after
an account has defeated the Stygian Warden on the Shores of Styx. The unlock is
shared by all four characters. A prior save with at least one recorded Warden
victory qualifies even if its current five-victory quest remains incomplete.
Fresh accounts see the requirement and cannot select the expedition.

Stable map IDs are `ShoresOfStyx` and `AshenDunes`. Both expeditions use the same
streaming world package; the active run's map ID drives terrain, encounters and
quest scope. Completion receipts are additive account data in the existing
quest save structure. Existing equipment, talent, character, Power and quest
IDs remain unchanged; Keiana keeps the saved identity `StyxWolf`.

Shores retains its fifteen-minute schedule and balance. Weapon progression is
still separate from six acquired Powers. Ordinary run XP retains its 0.75
factor and fractional carry; permanent character XP retains the progression
curve introduced in 0.20.3. Existing loot scarcity, healing, Heart of Life
restoration, no level-up healing and Earthsplitter tuning are unchanged.

## Map and provisional difficulty

The desert uses warm sand, pale temple ruins, dark bronze and muted turquoise,
with the same camera projection and coarse pixel-art style as Shores. Broad
basins connect through a winding dry riverbed, branching routes and ruined
courtyards. The dry river is passable. Reserved routes keep exploration
destinations accessible; scenery and rewards retain logical positions through
streaming and rebasing.

Ordinary enemy health has a map-specific multiplier that rises linearly from
**1.25 at the opening to 1.60 at the final encounter**, measured at equivalent
normalized run stages. The underlying time-based health factor uses a
fifteen-minute-equivalent clock on this twenty-minute map; its extra duration
does not multiply that factor again. Different enemy archetypes still have
their own base health. Existing optional difficulty ranks apply separately.

Ordinary enemy damage receives a **1.10 multiplier**. The desert's extra
ordinary density begins at 1.00 through the opening minute and rises to **1.15 at
three minutes**. This base factor remains; the late-run onslaught multiplies it
after fifteen minutes. Both affect reinforcement interval and ordinary
population capacity. Elites and Talos use separately authored stats.
These are initial playtest values, not a claim of settled balance.

## Independent encounter schedule

| Time | Event |
| --- | --- |
| Start | Two available exploration Power Scrolls at separate destinations |
| 2:00 | Spear Commander, first combat Power Scroll |
| 4:00 | First two-rank Closing Ring |
| 6:40 | Scorpion King miniboss, second combat Power Scroll |
| 8:20 | First Shield Pincer: four rows from above and four from below |
| 10:00 | Elite lamia, third combat Power Scroll |
| 12:00 | Second two-rank Closing Ring |
| 14:00 | Bronze Guardian, fourth combat Power Scroll |
| 15:00–15:30 | Late-run pressure ramps to twice the previous density settings; ordinary variants begin appearing |
| 16:30 | Second Shield Pincer |
| 17:00 | Late-run pressure reaches 2.5 times the previous density settings |
| 19:00 | Final Surge; late-run pressure reaches three times the previous density settings |
| 20:00 | Talos, the Last Sentinel |

Talos's fight continues beyond twenty minutes until victory or defeat. Each
scheduled event owns its due time, identity and placement retries. A living
champion, unfinished ring, active exploration encounter or earlier failed
placement does not block later events. Pause and choice screens freeze the
run clock. Rings retain off-screen, shoulder-to-shoulder arrivals.

Shield Pincers fill the gaps between the two rings and between the Guardian
and Final Surge. Nearby ordinary timed formations are replaced, leaving major
encounters and ambient spawning on their existing clocks. Each pincer reserves
both complete four-row walls, begins outside the current viewport, and advances
along a fixed screen-vertical axis. Rows span the viewport plus side margins.
Break shields or defeat their owners to keep an escape lane open. Terrain and
player collision stop the advance; the walls never forcibly crush or teleport
through the player. Survivors return to ordinary shield behavior after the push.
The existing desert shield artwork and close-strike animations provide the
warning, without ground decals.

Placement retries are bounded to 8:20–9:10 and 16:30–17:30 in a normal run.
An undelivered opportunity expires and is recorded in the playtest report;
missed walls cannot collect into a late barrage during the finale. Each reward
uses the existing ordinary-enemy drop rules, with no extra Power Scrolls or
guaranteed equipment. Shores has no pincer schedule.

Exactly four designated champions replace their normal equipment reward with
a Power Scroll; incidental elites cannot add more. Alongside the two initial
Scrolls, this supplies exactly six opportunities. Spawning or defeating an
enemy does not collect a reward: the player must physically claim its Scroll
and choose an eligible unowned Power. Markers, pending ground placement,
consumed receipts and duplicate-callback protection use the existing system.
Ordinary level-ups cannot grant an unowned independent Power. The new enemy
roster reuses existing ordinary, elite and final-boss XP crystal distributions.

## Enemy roster and boss patterns

Five ordinary archetypes are introduced progressively:

- **Dune Hoplite:** committed spear thrusts; desert shield formations preserve
  the existing large-shield collision and break rules.
- **Sand Scorpion:** flanking movement and warned burrowing strikes.
- **Ember Lamia:** curved projectile fans with previewed travel paths.
- **Bronze Sentinel:** durable pressure with sweeping attacks.
- **Sandbound Shade:** delayed lunges toward a committed target position.

The four designated champions add distinct patterns: the Spear Commander's
volley and thrust, the Scorpion King's burrowing attack and tail sweep, an
elite lamia's repeated alternating volleys, and the Bronze Guardian's charge
and gapped aftershock.

Talos has three phases around 66% and 33% Life. Phase I introduces **Marching
Ruin** targeted stomps and **Solar Lance** lanes. Phase II adds **Falling
Colonnade** with parallel warned lanes and destructible column cover. Phase III
adds **Furnace Rings** with two broad openings and more demanding stomp
sequences. Attacks use the same captured geometry for warnings and damage;
each repeated strike receives a fresh full warning. Solar Lance is clipped by
solid scenery. Essential warnings and impact flashes remain present when
optional effects are reduced.

An **Overheated Core** recovery window lasts 2.6 seconds after a Talos sequence
and makes him take 30% more hit damage. Phase damage floors require the phase's
attack sequence to be demonstrated before burst damage can skip ahead or end
the fight. This is a boss-specific rule, not an additional player damage nerf.

## Eight finite desert discoveries

Each run has two Buried Treasuries, three Broken Obelisks, one Vault of the
Buried Sun and two Oracles of the Dunes. These are finite authored destinations,
separate from the two Power Scroll destinations and the existing Ambrosial
Spring objective.

- **Buried Treasury:** defeat three guardians for 14 obols, XP and the existing
  small trial-equipment chance.
- **Broken Obelisk:** restore one inscription at no cost. All three must be
  restored in the same run to unlock the vault.
- **Vault of the Buried Sun:** defeat five guardians for 30 obols, XP and one
  Rare-or-better item. This is a finite exploration reward.
- **Oracle of the Dunes:** sacrifice 10 Life for either +10 Maximum Life or
  +25% pickup range for the run. The offering requires more than 10 current
  Life. Maximum Life does not restore current Life.

Each destination can be consumed once per run. Trial abandonment retains the
existing one-attempt behavior. Discovery rewards never add independent Powers
or restore the previous volume of ordinary equipment drops.

## Chapter II achievements

The appended journal category contains thirteen objectives: first Talos
victory; a Talos victory with each of the four characters; a treasury claimed;
all three obelisks restored in one run; the vault completed; an oracle offering;
all four designated champions defeated in one run; six Powers acquired;
Talos defeated without losing Life to his attacks; and Talos defeated with at
least five difficulty ranks.

Stable IDs begin `Ashen.`. Existing journal categories 0–5 retain their indices;
Chapter II uses category 6. Its counters cannot advance Shores objectives or
another character's victory. Actual Talos-caused Life loss disqualifies the
clean-fight objective; dodges and fully absorbed hits do not. Existing local
and platform achievement receipts prevent repeated rewards. Completion uses
the existing +0.25% run-XP bonus per quest. Existing Shores and mastery
objectives retain their original map scope.

## Validation record

The integrated checks and rendered review are documented in
[0.21.0 verification](Validation-AshenDunes-0.21.0.md). All 28 focused native
tests pass across the final applicable reports, including the checks below.
Four bounded character simulations completed; none reached Talos, so human
playtesting of late-run difficulty and boss balance remains necessary.

- `ProjectRogue.Ashen.UnlockAndSavedVictoryCompatibility`
- `ProjectRogue.Ashen.AchievementScopeAndOneTimeRewards`
- `ProjectRogue.Ashen.ActualScheduleSixScrollsAndNormalizedHealth`
- `ProjectRogue.AshenDunes.RosterAndTalosPhases`
- `ProjectRogue.AshenDunes.WarningGeometryAndSafeLanes`
- `ProjectRogue.AshenDunes.CurvedVolleyPreviewAndLifetime`
- `ProjectRogue.Dunes.World.LayoutRoutesStreamingAndMapIsolation`
- `ProjectRogue.Dunes.World.DiscoveryCostsVaultAndDurableRewards`
- `ProjectRogue.Dunes.World.TwoTimedRingsArriveOffscreenAndApproach`

The integration fixture exercises actual scheduled enemies, durable rewards
and physical pickup/choice transactions. It checks real terrain routes first,
then uses a clear reference floor for schedule and health comparisons; it does
not represent a human survival run. Its ring placement is suppressed because
the separate formation/world tests cover ring geometry.

For bounded balance sampling, the existing unattended driver accepts
`-RogueBalanceMap=AshenDunes` with the normal character/comparison flags. The
explicit fixture grants only the first-map unlock receipt on a transient
profile before normal expedition selection. It cannot write a human save and
grants no quest-XP bonus through that receipt. Results include map identity,
scheduled boss time and Talos phase/attack coverage. Start with one
representative simulation per character, and rerun only concrete failures or
important outliers. Rendered verification uses `-RogueDunesVisualAudit` with an
isolated user directory. Do not open the completed build automatically.
