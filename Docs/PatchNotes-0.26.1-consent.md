# Chronicles of Styx — 0.26.1-consent

- Added a first-launch **Playtest data & game analytics** screen before the menu, with **I accept** and **I decline** choices.
- Either choice lets you play. Both answers are remembered, and existing sharing preferences are preserved when updating.
- The screen explains the gameplay and computer information included in reports, their destination, and where to change your choice later.
- Sharing stays off until accepted. Reports are sent after defeat or victory for runs started with sharing enabled.
- Menu shortcuts cannot bypass the prompt or accidentally start an expedition while answering it. Neither answer is selected initially.

## Reporting and limitations

Reports include the game version, gear, talents, powers, upgrades, combat results
and timing, a random installation ID, operating system, CPU, graphics card and
memory. They go to the developer's Supabase database and Google balance
spreadsheet. Change your decision in **Settings > Playtest data**.

Turning sharing off removes unsent uploads; local reports and reports already
submitted remain. Retreats and unfinished runs are not automatically submitted.
The existing copyable end-of-run report remains available.

The hosted service retains the capacity and detailed-capture limits documented
in 0.26.0-reports. Offline reports retry while the game is open outside an
expedition; network or service limits may delay or prevent uploads. Full-run
human playtesting remains necessary. This patch does not change combat balance.
