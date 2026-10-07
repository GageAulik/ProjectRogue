# Playtest telemetry validation — October 6, 2026

This record covers the run recorder, completed Editor/native/interface checks,
backend contract checks and the balance workbook. Cloud collection has passed a
simulation smoke test, and authenticated private export returns a valid workbook.
The first live Google Sheets publication succeeded, one five-minute refresh
trigger is installed, and a subsequent time-driven execution completed and
published a newer timestamp. A Shipping game package was not built.

## Recorder implementation

`URogueRunReport` starts after the run identity, seed, difficulty and initial hero
state are established. It freezes after final rewards. `BuildTelemetryJson()` is
unavailable before completion and returns a fresh, detached JSON tree afterward.
Later report calls and duplicate finish calls cannot alter the frozen report.
Starting another run clears the recorder.

Recorded data includes:

- Lowercase UUID run identity, map and character IDs, seed, outcome, elapsed time,
  completion UTC, run level, kills, actual damage, incoming damage, healing,
  permanent character levels and initial difficulty selections.
- Initial and final gear, full numeric affix rolls, allocated talents and
  keystones, acquired powers/upgrades, ranks, rarities, selected Evolutions and
  effective combat stats. Item instance IDs remain separate from base, named-item
  and special-effect IDs. Legacy items may have an empty base ID.
- Actual offered cards and committed rank/rarity transitions, successful
  rerolls/locks/banishes, Scroll opening versus consumption, Divine Spark
  unsealing/collection, Evolutions, world choices, objective start/outcome,
  shrine expiry, acquired run levels, collected equipment and boss timing.
- Actual Life damage, shield absorption and overkill as distinct measurements,
  with damage type, delivery tags, critical contacts and ordinary/elite/boss
  targets in 15-second per-source windows. Build changes close active windows.
- Effective-stat samples on the first damage contribution in a 15-second bucket
  and after committed build changes. Sample timestamps are explicit.
- The stable fatal source in `run.fatal_source_id`, independently of timeline
  truncation. Shield-first and later Life hits use the same stable boss ID.

The shared enemy damage-pool path records measurements after existing combat
resolution. It does not consume random draws, create damage, change hit timing or
modify saved gameplay identities. Existing actual-Life totals and bleed source
splits remain the authoritative local chronicle totals. Build capture and damage
recording do not send network requests.

`victory` and `defeat` identify the automatic-submission outcomes. A living
voluntary exit is retained locally as `retreated`; recorder export alone does not
authorize submission. Delivery owns consent, machine metadata, the schema/build
wrapper and endpoint behavior.

## Bounds and interpretation

The new recorder retains at most 1,024 timeline events, 128 KiB of serialized event
data, 128 active sources and 2,048 closed combat windows. An individual event data
object is limited to 4,096 characters. Incoming/stat samples reserve capacity for
128 important events and 32 KiB of event data. Boss engagements are capped at 128
and exported recovered equipment at 256. Capture metadata reports dropped detail
and truncation; run totals remain independent of event/window truncation.

Hits count attributed damage contributions, not casts. A split-source bleed hit
can count once for each contributing source. Delivery tags overlap. Life overkill
excludes shield-breaking overflow and damage merely held by a boss phase floor.
Source damage after a purchase includes attacks already in flight and therefore
does not isolate the upgrade's causal damage contribution.

Cast counts, active seconds, target uptime, status uptime and continuous positions
are explicitly unavailable. Unknown measurements remain null. Periodic stat
samples describe state at their timestamps and do not establish buff uptime.
Missing or truncated windows must not be interpreted as zero damage.

Detailed semantics are maintained in [RunReport.md](RunReport.md).

## Native automation coverage

The recorder tests cover the following behavior. All passed in the final native
run documented below:

- `ProjectRogue.Telemetry.WindowsAndCaptureBounds`: window boundaries, build
  changes, shield-only contributions, null measurements, storage caps, reserved
  event capacity and detached event data.
- `ProjectRogue.Telemetry.DetachedStructuredSnapshot`: incomplete-export guard,
  initial/final builds, numeric affix precision, stable IDs, committed rank
  changes, frozen JSON and unchanged gameplay random-stream state.
- `ProjectRogue.Telemetry.DenseCounterBenchmark`: 200,000 contributions across
  64 sources, exact aggregated counts/damage, bounded storage and elapsed CPU
  time without rendering or network work. It reports timing without a
  machine-dependent pass threshold.

## Workbook verification

Native workbook: [Chronicles of Styx — Playtest Balance](https://docs.google.com/spreadsheets/d/1Ck0ZUSA6Ds1-MrSr3LHpeqmFlwXFVWgdBE2sDbcFmJA/edit).
The integrating agent confirmed the owner as `aulikgage@gmail.com` and visually
confirmed all seven native tabs. This is the workbook intended for the pipeline.
The earlier import, ID `1S0dKzeWh72Np2rPhfy3W8Z8rl8n-n9Bc1cv3ItBY8bM`, belongs to
the wrong account and remains unused.

The local workbook was authored from `Telemetry/fixtures/workbook-empty.json`
using the bundled spreadsheet library, then imported as a native Google Sheet.
It contained no example player runs. The initial `Data Health` mode was
`setup_pending`, identifying the unconnected template. The current native
workbook has since received its first live publication, as verified below.

Every local tab was rendered and visually inspected, including three detail
renders of the wide Run Explorer. The displayed UTC date and numeric/text spacing
were corrected before final export. Saved XLSX inspection confirmed exactly seven
tabs, a frozen first row on each, and zero formulas. Analytical values are intended
to come from the server-generated export.

The local export has the following tab order and header ranges. The first row is
frozen on every tab:

| Order | Tab | Header range | Frozen rows |
| --- | --- | --- | --- |
| 1 | Overview | A1:O1 | 1 |
| 2 | Weapons & Powers | A1:R1 | 1 |
| 3 | Upgrades & Evolutions | A1:O1 | 1 |
| 4 | Gear & Talents | A1:N1 | 1 |
| 5 | Run Explorer | A1:AC1 | 1 |
| 6 | Patch Comparison | A1:N1 | 1 |
| 7 | Data Health | A1:C1 | 1 |

The earlier import's connector readback at `2026-10-06T23:05:44.501Z` verified
native conversion of exact tab order, headers, frozen first rows, hidden gridlines
and Arial 10-point black/light-gray headers. Its row-2 sentinels on the six run-data
tabs were blank, and `Data Health!A1:C19` retained the setup definitions and counts.
`Data Health!B3` displayed `2026-10-06 23:01:02 UTC`, matching source timestamp
`2026-10-06T23:01:02.363Z` with native format `yyyy-mm-dd hh:mm:ss "UTC"`.
That connector evidence describes the unused earlier import; its tab IDs and
cell-level checks must not be represented as a readback of the current workbook.
The current workbook's seven-tab visual check is the integrating agent's separate
authenticated browser verification.

After successful live publication, the integrating agent downloaded an official
XLSX export of the current workbook. Its saved validation copy passed all 54
local checks: exactly seven tabs in the required order, exact headers, frozen
first rows, hidden gridlines, Arial 10-point black/bold/light-gray headers, no
formulas or error cells, and no run rows in the six analysis tabs. All 11 numeric
Data Health metrics are native numeric cells. In this first-publication export,
`Data Health!B2` is `live`, `B3` is the ISO UTC text
`2026-10-07T01:29:18.997Z`, `B4` is `human`, and `B6` is numeric zero. This is an
empty human cohort, not example player data. The live timestamp is text from the
server export, distinct from the initial template's numeric date. A subsequent
scheduled publication advanced the native workbook timestamp as recorded below;
the saved XLSX remains evidence of the first successful publication.

`Data Health!A1:C19` was rendered from the downloaded live workbook and visually
inspected. The values, complete timestamp and explanatory text are readable and
unclipped. This saved local render shows the actual live export; it is not a
Google browser screenshot.

Evidence is saved under `Saved/Validation/Telemetry-20261006/`:

- `ChroniclesOfStyx-Playtest-Balance.xlsx`
- `workbook-verification.json`
- `native-workbook-verification.json` (historical conversion check of the unused
  earlier import)
- `ChroniclesOfStyx-Playtest-Balance-Live.xlsx` and
  `LiveWorkbookVerification.json` (current native workbook export and readback)
- `live-data-health-preview.png` and `live-data-health-inspection.json`
- `LiveSheetRefreshVerification.json` (manual setup, trigger and scheduled
  execution evidence)
- Seven `*-preview.png` files and `run-explorer-detail-1.png` through
  `run-explorer-detail-3.png`.

## Integrated runtime and delivery tests

`Build04.log` records a successful `ProjectRogueEditor Win64 Development` build
in 34.35 seconds. The final native automation report records six successes, zero
failures, zero warnings and no unrun tests, with 1.173 seconds total test duration:

| Test under `ProjectRogue.Telemetry` | Result |
| --- | --- |
| `DenseCounterBenchmark` | Passed |
| `DetachedStructuredSnapshot` | Passed |
| `EndpointPrivacyPolicy` | Passed |
| `QueueBoundsAndDeduplication` | Passed |
| `RetryAndAcknowledgementPolicy` | Passed |
| `WindowsAndCaptureBounds` | Passed |

The dense recorder benchmark aggregated 200,000 impacts across 64 sources in
23.587 ms, or 0.118 microseconds per impact. It excludes rendering, report
serialization and networking, and does not establish full-game frame performance.

The final options interface audits each passed all 26 checks with zero failures:
`Scale100Final` at 100% reading scale and `Scale135Final` at 135%. Both exercised
the visible sharing controls, default off state, opt-in, opt-out, preservation of
the explicit choice through audio/display reset, screenshot presence and absence
of text overflow. They confirmed automated sessions suppress report transmission
even after opt-in. Both isolated preference files end with `enabled: false`.
Their telemetry directories contain only preferences and installation identity;
there are no pending or report payload files and no gameplay uploads from these
audits. The runs used separate test user directories, preserving player profiles.

The final structured snapshot emitted by Unreal was then checked against the
existing backend validator and local collector reference adapter. All nine checks
passed: the report remained unchanged inside a synthetic simulation envelope,
the encoded payload was 6,581 bytes against the 4 MiB limit, the first request
returned 201, the identical retry returned 200, and changed content for the same
run returned 409. Only the original report and its numeric damage remained in the
local adapter. The simulation produced one explorer row when included and was
excluded from the default human workbook. This cross-language contract check made
zero cloud requests; live collector results are recorded separately below.

Evidence under `Saved/Validation/Telemetry-20261006/`:

- `Build04.log` and `ValidationSummary.json`.
- `NativeFinal/Report/index.json` and
  `NativeFinal/User/Saved/Validation/Telemetry/StructuredSnapshot.json`.
- `NativeFinal/BackendContractValidation.json` and
  `NativeFinal/StructuredSnapshot.envelope.json`.
- `Scale100Final/User/Saved/Validation/MenuOverhaul/Scale100Final/Report.json`
  and the corresponding three PNGs; equivalent files under `Scale135Final`.
- Each scale's `User/Saved/Telemetry/Development/Automation/preferences.json`.

A Shipping package was not built. These records were inspected for this update;
the build and test suites were not rerun. `ValidationSummary.json` contains an
older account-setup status; that field is superseded by the current workbook and
cloud status in this document.

## Cloud ingestion and scheduled refresh

The Supabase project `rbvheftzuwvfojtgrzyv` has the PostgreSQL migration applied
with row-level security. The compact SQL transaction smoke test passed and its
fixture changes were rolled back. `HostingProgress.json` records the current
correct Google owner, enabled collector and remaining private-refresh setup.

The enabled `collect-run` endpoint passed all six checks in
`NativeFinal/CloudCollectorValidation.json` at `2026-10-06T23:34:03.638Z`. The
synthetic simulation fixture received 201 on first upload, 200 on exact retry,
409 for changed content under the same run ID, and 200 when the original was
resent after the conflict. A read request returned 405 and an invalid schema
returned 422. The fixture contains no real personal data. This verifies live
collection and preservation of the original immutable report through retries;
it is separate from the game audits, which did not upload reports.

Read-only SQL inspection confirmed the stored simulation has 15 damage in both
the run and summary, five events, one combat window and one loot entry. The
default human dashboard selects zero runs, excluding this simulation. The game
configuration now points to the verified HTTPS collector; sharing stays off by
default. Neither export credentials nor Google credentials are included in it.

The integrating agent verified `dashboard-data` deployed and enabled token-only
authentication after explicit user approval. Missing and bogus tokens return
401, and GET returns 405, with no report data disclosed; see
`PrivateExportRejectionValidation.json`. The token's presence in Supabase was
verified without reading its value. The bound Apps Script project
`1Tv4ivDOBLpKXDvbw59DFG12GqAlgCYDRZj_BHDjc8amo8tB2g3OdT1L7` contains the prepared
refresh code and explicit OAuth scopes. Google now allows script execution.
The first authorized setup run at 18:52:12 America/Chicago stopped with
`Missing Script Property: TELEMETRY_EXPORT_TOKEN`. That issue is resolved: the
user saved the Google token, and the retry at 19:27:27–19:27:34 America/Chicago
received HTTP 200 from Supabase, validated the live workbook response and opened
the intended spreadsheet. This confirms the saved tokens match without exposing
their values. The final Sheets API `batchUpdate` returned HTTP 403, so workbook
publication did not complete and no scheduled trigger was installed in that run.

After Google Sheets API v4 was enabled, `installStyxRefresh` completed successfully
at 20:29:17–20:29:22 America/Chicago on October 6. The workbook now shows live mode,
generated UTC `2026-10-07T01:29:18.997Z`, the human cohort and zero selected runs.
Readback of only the relevant Script Properties confirmed `TELEMETRY_LAST_SUCCESS`
matches that timestamp and `TELEMETRY_LAST_ERROR` is absent. No token value was
read. The completed retry resolves the earlier publication blocker.

The trigger interface shows exactly one `refreshStyxWorkbook` trigger using the
`Head` deployment, `Time-driven`, `Minutes timer`, `Every 5 minutes`.

The integrating agent then observed an actual `refreshStyxWorkbook` execution
with type `Time-Driven`, started October 6 at 20:31:36 America/Chicago, duration
7.449 seconds, and status `Completed`. Native Data Health advanced its Generated
UTC to `2026-10-07T01:31:38.159Z`, retaining mode `live`, run kind `human` and zero
selected runs. This verifies scheduled publication as well as setup. Cloud
collection, private authenticated export, manual publication and one scheduled
publication are verified. The saved local XLSX/render remain the earlier manual
publication snapshot. No Shipping game package or human playtest run is claimed
by these deployment checks.
