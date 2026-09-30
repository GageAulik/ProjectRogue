# Crossroads 0.15.0 validation

September 13, 2026. This milestone implements Rime Ward presentation, illustrated
menus, the Quest Pedestal, Fruit Tree, and Shady Dealer. The user's follow-up
corrects world-prop perspective and introduces signed, colored Life offerings.

This is the historical 0.15.0 validation record. The September 16 power-upgrade
revision reduces each Fruit Tree reward to one run level; the earlier two-level
checks recorded below do not describe the current reward.

## Current native result

`Saved/Logs/CrossroadsBuild04.log`: Editor Development build succeeded.
`Saved/Logs/CrossroadsImport02.log`: corrected art and world lighting imported
with zero errors or warnings. Imported source image hashes are recorded in
`Saved/CrossroadsImport.json`; original pixels and transparent alpha are retained.

`Saved/Validation/Crossroads/NativeFinal04/index.json`: **139 successful, 0 failed,
0 skipped** (138 clean, one with an unrelated engine connectivity-timeout warning),
40.79 seconds of test execution. Coverage includes persistent ward
readiness/shatter, Fruit Tree costs and queued levels, run-only maximum Life,
signed text spans, quest discovery and scoping, terminal save-failure recovery,
one-time rewards, dealer stock persistence, exact shared-gear purchases and
transaction rollback, and the previous gameplay/progression regression suites.

After removing the redundant candle flame and preserving observed summon peaks
during blocked quest saves, `CrossroadsBuild05.log` compiled successfully.
`Saved/Validation/Crossroads/QuestFinal05/index.json`: **4/4 quest suites passed**,
zero warnings/failures, including the real summon-pool retry regression. This
focused run follows the earlier complete regression run; it is not a second
complete run of the 139-test suite.

The same run migrated read-only copies of four actual profile versions (6, 8,
9, 10). All retained data, exact backups and reload checks passed; source files
remained unchanged. The current profile fixture retained all 267 shared items,
four characters, 17 talent purchases, 3,386 obols and 18 reward receipts.
See `Saved/Validation/Crossroads/NativeFinal04-CopiedProfiles.json`.

## Visual and package verification

The coordinated rendered audit uses isolated transient profiles and real game
menus at 1600x900, 1920x1080, and 1920x1080 with 120% text. It seeds actual gear
and eight equipped Hecate slots, uses the production forge selection and dealer
purchase click paths, and opens all Life-cost interactions through actual sites.
It also checks world prop prompts, ward readiness at zero cosmetic effects,
shatter on an absorbed hit, Fruit Tree pane-edge clicks and both run-level choices.

The corrected art's measured source rectangles, physical ground anchors and
base-edge angles are preserved in
`ArtSource/Crossroads/WorldAtlas-Revision02-Measurements.json`.
The camera remains pitch -50 / yaw -45; props retain their source aspect ratios.
The world material receives the same ambient/local lighting as the environment.

`Saved/Validation/Crossroads/Rendered02User/Saved/Validation/Crossroads/Rendered02/Report.json`:
**643 passed, 0 failed**, with 78 captured views. Visual review confirmed the
Life-cost colors, readable enlarged text, populated equipment and forge screens,
quest badges, and corrected world-prop perspective/lighting. A redundant center
flame over the painted candles was removed after this review. The later
observed-summon-peak retry fix passed the focused QuestFinal05 tests above.

`Saved/Logs/CrossroadsShipping.log`: Windows Shipping build, cook, stage and archive
succeeded in 2m 2s. The actual packaged executable then passed **643/643 checks**
with **78 screenshots** in
`Saved/Validation/Crossroads/Shipping01User/Saved/Validation/Crossroads/Shipping01/Report.json`.
Visual review of those packaged captures confirms the duplicate flames are gone,
corrected perspective and lighting remain intact, and Life costs/gains render in
red/green. Representative unmodified captures are in `ArtSource/Crossroads/Review`.

`Saved/Validation/Crossroads/OriginalProfilesUnchanged.json` verifies all four
original player save files still match their pre-work SHA-256 hashes.

## Tester deliverable

`Releases/ChroniclesOfStyx-Windows-Playtest-Crossroads-2026-09-13.zip`
contains 34 runtime files, 449,106,233 compressed bytes / 598,869,826 expanded
bytes. ZIP CRC checks passed, required runtime and license files are present,
and the bundle contains no saves, logs, source, or development metadata.
Manifest: `Saved/FriendBuild/Manifest-Crossroads-20260913.json`.

SHA-256: `878e2117b76ca10f686f1a5697ba05410cc0af75fbd6b8e000763024aef23435`.
Extract the entire ZIP and run `Play.bat`. Engine installation is not required.

## Human playtest and balance evidence

### Hecate Windows victory — September 14, 2026 UTC

The user supplied a clipboard export from the ordinary `0.15.0-crossroads`
Windows build: run ID `78D009F049C6DDCC37C4BA8F3177E7B6`, seed
`2026899952`, completed `2026-09-14T01:40:41.004Z`. The report's embedded
**What happened** and **What I expected** fields were blank. The separate
combat-number observation below is the only qualitative feedback attached to
this run; the remaining record is telemetry.

| Outcome | Time | Run level / kills | Equipment / obols | Damage dealt / taken | Character XP / level |
| --- | ---: | ---: | ---: | ---: | ---: |
| Victory | 15:16 | 66 / 3,967 | 60 / 1,229 | 1,093,687.8 / 200.0 | 4,708 / 32→37 |

The printed contribution rows group as follows. Their displayed values total
1,093,687.7 rather than 1,093,687.8 because the export rounds each row.

| Source group | Actual enemy health lost | Share |
| --- | ---: | ---: |
| Staff | 514,984.1 | 47.1% |
| Divine powers | 305,407.4 | 27.9% |
| Summons | 263,052.8 | 24.1% |
| Hex Pulse | 10,243.4 | 0.9% |

Thornlash was the largest nonweapon source at 141,298.4 damage (12.9%). Passive
bonuses remain attributed to the attacks they modify, so these rows do not
isolate each talent, item or support power's counterfactual value. The empty
recent-damage list means that no incoming hit was recorded during the final ten
seconds, not that the complete late encounter contained no danger.

### Balance signals and limits

This is useful mature-profile, mixed-build evidence: Hecate began at character
level 32 with 17 allocated talent nodes totaling 32 ranks, finished with eight
equipped items, and acquired 27 powers totaling 64 ranks across seven gods. Five
summon sources were active. It is not directly comparable with the zero-talent
starter-bot runs.

The combination of victory, 200 damage taken and high total output makes threat
and survivability worth checking across more seeds, characters and less mature
builds. Completion was 16 seconds beyond the nominal fifteen-minute Warden
threshold, but the export does not record first sighting or a boss-health
timeline, so 16 seconds is not logged as a measured boss-fight duration.

Progression and reward pacing also merit a matched sample: run level 66, 27
acquired powers and 60 equipment drops are dense for a 916-second run. The final
loadout's average item level was 4.25 despite recovered level-8 items, suggesting
that discrete affixes and named effects could outweigh later numerical rolls for
this build. That may be desirable build expression; this run alone does not
establish reward saturation or weak item-level scaling.

One run and one seed cannot establish a win rate, isolate a source's strength or
justify numerical tuning. No gameplay balance values were changed from this
report.

### Resolved issue — fractional shield-number flood

The tester first reported a very large number of damage popups around `0.2`; a
follow-up screenshot isolated dense white `0.05` labels around intact Shield
Skeletons. Investigation found legitimate damage-over-time being applied as
small per-frame shield losses. Each loss created its own floating shield number
because tiny health ticks could combine but shield events were kept separate.
Projectile and contact-hit paths did not account for the repeated labels.

The adopted presentation rule makes all shield absorption silent. Damage and
damage-over-time still remove the same exact shield durability, the visible shield
still advances through its wear and break states, and a breaking hit still does
not spill into health. Once the shield is gone, actual health loss uses the normal
combat-number rules. Run reports remain health-only, so absorbed shield damage is
still excluded. The resolution changes presentation only; it does not change
damage, shield durability, source attribution, or saved identities.

The editor Development build succeeded. Focused native reports record **4/4**
combat-text tests and **1/1** shield-pool tests passing with no warnings or
failures in `Saved/Validation/ShieldNumbersNative02/index.json` and
`Saved/Validation/ShieldFormationNative01/index.json`. The complete regression
run at `Saved/Validation/Crossroads/ShieldNumbersFull02/index.json` passed
**139/139**, with zero warnings, failures, skips, or tests left in process in
43.77 seconds. Its copied-profile report passed all four version 6/8/9/10
migrations and confirmed every input remained unchanged.

### Deferred follow-up — dense health-bleed number cadence

Shield suppression removes the screenshot's per-frame shield-number flood, but
ordinary health bleeding remains intentionally visible. Sub-one health ticks from
one enemy combine for 0.12 seconds, producing about eight labels per second per
bleeding enemy at both 60 and 120 FPS. Because normal labels remain for 1.05
seconds, roughly 11–13 synchronized bleeding enemies can still fill the 96-event
display budget.

This is a separate presentation-density follow-up, not evidence of extra damage.
Any later change should accumulate damage-over-time display per recipient at a
slower fixed cadence while preserving frame-continuous damage, exact totals,
source attribution, direct and critical hit feedback, and frame-rate independence.
It should be checked with one target and a 16–20-target area bleed at both 60 and
120 FPS. No broader health-bleed display change was made in this revision.

## Earlier findings resolved before the current run

The initial Fruit Tree fixture attempted to return to preparation during an
active run. It now follows the public end-run lifecycle. Rendered01 caught five
quest-badge text-height failures at 1600x900; their label boxes now fit the minimum
font. The first prop atlas was rejected for shallow perspective and replaced,
with measured regions preventing neighboring foliage from leaking into props.

Quest Steam integration is an adapter contract and stable ID manifest, tested
with a local sink. This build does not claim live Steam achievement delivery.
Quests track prospectively; historical run statistics are not reconstructed.
