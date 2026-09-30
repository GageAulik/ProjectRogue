# Movement and returning moons — 0.17.1-mobility

September 16, 2026. This pass preserves movement through enemies while reducing
movement stacking and dodge availability. It also extends Moon Scythe without
changing the approved camera, artwork, catalog identities or six-scroll rules.

## Movement and recovery

All ordinary positive movement bonuses share one additive budget: full value
through the first 20 percentage points, half value for the next 40, then quarter
value, up to an effective +50%. Negative movement modifiers apply separately so
a capped build still pays its stated drawbacks. Temporary bonuses share another
additive budget capped at +20 percentage points of character base speed. These
are resolved from the same base once, not compounded against already modified
speed. Base effective walk speeds remain Hoplite/Hecate 378, Atalanta 414 and
Keiana 396 world units per second, before gear and talents.

Positive movement talent values are halved. Fleet Foot supplies 4% per effective
rank/rarity value instead of 7%. Slipstream supplies 3% per value instead of 10%
for 1.5s instead of 3s. Windrunner's movement effect is +12% for 1.5s; its existing
+25% attack speed for 3s is unchanged. Borrowed Moment is +15% for 1.5s instead
of 2s. Hermes' shrine movement bonus joins the sustained budget. Repeated speed
triggers refresh their duration; they do not add duration or compound speed.

Heroes store one dodge charge, previously two. Base recharge is 6s, previously
5s, with a 3.5s minimum. Dodge recharge bonuses add together. Above 100 stamina,
the recovery contribution is extra stamina / (100 + extra stamina); below 100,
the missing fraction increases base recharge duration. Recharge is base duration
divided by 1 + stamina contribution + recharge bonuses, bounded to 3.5–10s.
Power cooldown bonuses no longer change dodge recharge. Dodge distance, burst
speed, invulnerability, post-hit protection and character-specific movement
styles are unchanged. Fresh Hecate's innate 110 stamina makes her recharge 5.5s;
the other fresh characters use 6s. Stat refreshes preserve recovery progress.

## Contact and pursuit

Normal walking still passes through bodies. Each terrain-resolved movement
segment now checks intended enemy contact damage, closing the between-frame
crossing gap. A snapshot of weak enemy references keeps retaliation and death
callbacks safe. Dodge immunity, post-hit protection, contact cooldowns and
special-enemy exclusions remain authoritative. Shield Skeletons and enemies in
their intentional safe attack/recovery phases do not gain incidental damage.

Hounds engage within 430 units instead of 350 and tighten their approach for
1.8s instead of 3.4s. Their full 0.7s warning, committed aim, 1.15s recovery,
4.8s cooldown and base speed are preserved. The existing off-screen pursuit
relocation is unchanged: it already preserves living actor state, rewards,
terrain checks, off-screen margins, batch limits and committed-attack exclusions.

## Moon Scythe

Return Flight follows its original owner's current position each update. Range
expiry or terrain contact begins its return. Recovery ignores terrain and the
outbound lifetime, suppresses blocked-terrain damage, and catches at the current
player position. Return speed exceeds ordinary running and dodging. Pauses freeze
it; owner death/replacement, run transitions and catching clean it up. World
rebasing shifts both actors without leaving a stale target point.

Twin Moons appends `PowerEvolution.MoonScythe.TwinMoons` at catalog index 239.
It fires two crescents simultaneously at -8/+8 degrees, each dealing 70% damage.
Both inherit Return Flight and Moonwake; each has its own per-pass hit ledger.
Return Flight's 50% multiplier applies to each blade (35% of original base damage
on each return). A full volley must fit the shared projectile budget before any
blade is initialized. The upgrade is a fixed owned-power choice, not another
power slot, weapon upgrade or scroll reward. Existing 239 catalog entries remain
in place. The eight changing drawn poses and fixed visual plane are unchanged.

## Verification

The live twelve-case movement matrix uses fresh profiles, direct mobility-node
allocations, valid level-5 equipment/Common passives for intermediate cases,
and valid level-20 equipment/Legendary passives for heavy cases. These are
diagnostic allocations, not fully earned legal talent paths. Old values below
reconstruct the old formulas from the same equipment and talent inputs; new
values come from the actual live hero. Speeds are world units per second.

| Character / fixture | Sustained speed, old → new | Post-dodge running, old → new | One-charge recharge, old → new |
| --- | ---: | ---: | ---: |
| Hoplite / fresh | 378.00 → 378.00 | 378.00 → 378.00 | 5.000s → 6.000s |
| Hoplite / intermediate | 482.63 → 438.48 | 579.16 → 461.16 | 1.750s → 3.500s |
| Hoplite / heavy | 789.81 → 516.16 | 1,287.39 → 587.60 | 1.000s → 3.500s |
| Hecate / fresh | 378.00 → 378.00 | 378.00 → 378.00 | 4.545s → 5.500s |
| Hecate / intermediate | 491.25 → 457.38 | 589.50 → 480.06 | 2.463s → 3.929s |
| Hecate / heavy | 757.13 → 533.17 | 1,234.12 → 604.61 | 1.000s → 3.500s |
| Atalanta / fresh | 414.00 → 414.00 | 414.00 → 414.00 | 5.000s → 6.000s |
| Atalanta / intermediate | 613.55 → 517.50 | 736.26 → 542.34 | 2.373s → 3.870s |
| Atalanta / heavy | 954.52 → 600.51 | 1,944.83 → 683.31 | 1.000s → 3.500s |
| Keiana / fresh | 396.00 → 396.00 | 396.00 → 396.00 | 5.000s → 6.000s |
| Keiana / intermediate | 532.70 → 483.12 | 639.24 → 506.88 | 1.224s → 3.500s |
| Keiana / heavy | 907.31 → 568.46 | 1,478.92 → 643.30 | 1.000s → 3.500s |

Every case previously stored two dodges and now stores one. Fully restoring the
old two-charge reserve took twice its one-charge time; the new reserve needs
one recharge. Tests exercise spending, repeated input, buff expiry, stat refresh,
paused recovery and per-run reset. Contact tests also cover 60/10/4fps walking,
a 0.3s dodge hitch and grace expiring partway through a movement segment.

### Completed editor checks

- Development Editor build succeeded (`Saved/Logs/Mobility-EditorBuild02.log`).
- `Saved/Validation/Mastery/MobilityNative02`: **183 passed, 0 failed, 0 skipped**
  in 103.06 seconds. This includes the movement matrix, contact/hitch/grace cases,
  moving/dodging Moon catches, pause, rebase, terrain, per-blade damage, projectile
  capacity rollback, owner/run cleanup, hunter timing, existing pursuit identity,
  six-scroll acquisition, ordinary level-up separation and weapon progression.
- Five copied save fixtures (versions 6, 8, 9, 10 and 11) passed with original
  inputs unchanged and inventory, talent ranks, reward receipts, balances and
  reload data retained exactly. Report: `MobilityNative02-CopiedProfiles.json`.
- `MobilityRender02`: **91 checks passed, 0 failed** at 1920×1080 and 1.35 text
  scale, with 14 screenshots. Real card clicks learn Twin Moons and Return Flight,
  the real cast produces two fixed-plane crescents, and both are caught while the
  owner moves. The three-choice cards and outbound/return images were inspected.
  The ordinary navigation and tooltip regression checks also remain included.

The initial native fixture used invalid equipment rolls/levels; the initial
visual fixture used a courtyard too narrow for Hecate's scaled volley. Those
fixture failures are retained as `MobilityNative01` and `MobilityRender01`, then
superseded by the corrected successful runs above. The editor build's pre-existing
art-preview `Top` warning is outside these changes. No approved artwork was edited.

These checks use isolated profiles and controlled scenes. They establish runtime
behavior and rendering, not normal-run difficulty or human-tested game feel.

### Standalone release

Shipping build/cook/stage/archive succeeded in 122.51 seconds:
`Saved/FriendBuild/Archive-Mobility-20260916-01/Windows`.
Build log: `Saved/Logs/Mobility-ShippingBuild01.log`.
The packaged executable passed **91 menu and Moon Scythe checks** at 1920×1080,
normal text scale (`MobilityShipping01`), including both real card selections,
two traveling crescents, their return, catch and unchanged slot count.

The extracted release also passed **68 Power Scroll flow checks, 0 failures**
(`MobilityShippingScroll01`): both exploration rewards and all four designated
timed-elite rewards were collected, six distinct powers were selected, consumed
markers disappeared, and ordinary level-ups retained separate weapon/owned-build
progression. This is an accelerated isolated fixture, not a full human run.

Release: `Releases/ChroniclesOfStyx-0.17.1-mobility-Windows-x64.zip`
(462,135,712 bytes), with an extracted playable folder beside it. Its 34 runtime
files include the runtime prerequisites and notices, and exclude saves, logs and
development files. ZIP CRC verification passed. The manifest is
`Saved/Validation/RunUpgrade/Mobility-Package.json`.

SHA-256: `45e9bbcb57da3cba71c1a403a1ad5fa2ffa882109dd5e075ba0f867ba4e51e17`.
Previous releases and the already-running 0.17.0 game were left intact.
