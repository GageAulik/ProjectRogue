# Chronicles of Styx — 0.26.0-reports

## Optional playtest reports

- Added **Playtest data** in Settings. **Share reports** is off by default. Turn it on before starting an expedition to share its results after defeat or victory.
- Reports record the game version, character, map, difficulty, gear, talents, powers, upgrades, Evolutions, combat results and their timing to help compare builds and improve balance.
- Reports include a random installation ID and operating system, CPU, graphics card and memory. They go to the developer's Supabase database and Google balance spreadsheet. Players do not need an account with either service.
- Offline reports are saved locally and retry while the game is open outside an expedition. The settings page distinguishes queued, accepted and unavailable reporting states.
- Turning sharing off removes unsent uploads. Local reports and reports already submitted remain. Enabling sharing during an expedition applies to the next run.
- The existing copyable end-of-run report remains available. Retreats, unfinished runs and automated tests are not submitted as player results.

## Balance reporting

- Records starting and final builds, numeric gear bonuses, upgrade choices, rerolls, locks, banishes, collected equipment and important discoveries.
- Separates actual Life damage, shield damage and overkill, with source, damage type, target category and timing where measured.
- Records Evolution acquisition and upgrade transitions, healing, boss engagement timing and the source of fatal damage.

## Validation and known limitations

- Six native reporting checks passed, and the reporting interface passed all 26 checks at both normal and enlarged text sizes. The live collector passed acceptance, duplicate and conflict checks. Private spreadsheet publication and a scheduled refresh succeeded.
- These checks do not establish a completed human run from this packaged build. Full-run playtesting remains necessary.
- Detailed capture is bounded. Reports disclose omitted detail; unavailable cast counts and active-time measurements remain blank instead of being reported as zero.
- Spreadsheet comparisons are observational. Damage after an upgrade can include attacks already in flight and overlapping effects.
- Hosting uses conservative playtest quotas. Full storage, network outages or service limits can delay or prevent uploads; the game retains local reports. Automatic archiving is not yet configured.
- The spreadsheet refreshes approximately every five minutes and normally covers the latest 500 matching player runs from the preceding 90 days. This view does not delete older stored reports.

This release retains the combat balance, maps and Evolution behavior from 0.25.3-fractional.
