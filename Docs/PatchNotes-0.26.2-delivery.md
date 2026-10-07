# Chronicles of Styx — 0.26.2-delivery

- Fixed the invalid report collector address that kept accepted playtest reports local in earlier builds.
- Uploads now start as soon as a finished report is saved, after defeat, victory or **End Descent**.
- Pending reports retry when the game starts. Previously accepted reports are recognized without adding duplicates.
- The results screen now shows whether reports are being sent, are waiting to retry or have been accepted.
- Retreats appear separately in the balance spreadsheet and do not count as defeats in victory rates.
- Sharing remains optional. Your existing choice is preserved; both **I accept** and **I decline** allow play.

## Reporting and limitations

Sharing must be enabled before a run starts and remain enabled when it ends.
Reports include the game version, progression, combat and timing, a random
installation ID and basic computer specifications. Reports go to the developer's
Supabase database and Google balance spreadsheet.

Uploads begin immediately after the report is safely written, but network
availability and service limits still affect delivery. Offline reports retry
while the game is open outside an expedition. The spreadsheet refreshes every
five minutes, separately from the upload acknowledgement.

Turning sharing off removes unsent uploads. Local reports and previously sent
reports remain. Closing or forcibly stopping an unfinished run does not submit
it. This patch does not change combat balance.
