# End-of-run report delivery — 2026-10-07

Target: **0.26.2-delivery**. Scope: the invalid collector address, immediate
end-of-run dispatch, retreat reports, delivery diagnostics and backend outcome
compatibility. Combat, progression and saved identities are unchanged.

## Cause and correction

Unreal Engine 5.8 treats unquoted `//` in configuration values as a comment.
The previous unquoted HTTPS endpoint therefore became `https:` and failed the
client's endpoint policy before even recording a first attempt. Quoting the
endpoint fixes the runtime value. Earlier validation checked the configuration
as text and tested literal URLs; it did not exercise the engine parser.

The new `ProjectRogue.Telemetry.CollectorConfiguration` regression reads the
actual project configuration through `FConfigFile`, checks the complete endpoint
and applies the production endpoint policy. An optional extracted-package path
allows the same check after packaging without launching Shipping.

Dispatch now starts directly after the completed report and attempt metadata
are durably saved, and after pending reports are restored on startup. Ticking
remains the scheduler for bounded retries. Consent, the single-request limit,
duplicate acknowledgement and gameplay isolation remain enforced. Manual
**End Descent** submits the existing canonical `retreated` outcome.

## Focused results

- Development Editor build succeeded.
- Native `ProjectRogue.Telemetry` suite: **8 passed, 0 failed, 0 skipped**.
- Backend contract, collector, bundle, analytics and Sheets tests: **17 passed**.
- Real game-loop/disk/HTTP audits against an isolated loopback receiver:

| Scenario | Passed | Failed | Observed result |
| --- | ---: | ---: | --- |
| Defeat, victory, manual End Descent | 30 | 0 | One HTTP request per run; first requests at 44, 46 and 33 ms after finish |
| Temporary server failure and retry | 15 | 0 | HTTP 503 then 201; two byte-identical bodies; first request at 38 ms |
| Persisted unavailable-server report | 14 | 0 | HTTP 503; attempt and immutable payload retained on disk |
| Restart recovery | 11 | 0 | Saved report acknowledged and pending file removed without starting another run |

All **70 transport checks passed**. These tests use actual GameMode end routes,
the real subsystem and asynchronous storage, and verify transmitted bytes against
the saved report. Duplicate finish callbacks do not create extra reports.
Tests use transient profiles, isolated user directories, synthetic hardware and
simulation identities. The development override only permits explicit loopback
HTTP; malformed audit arguments cannot fall back to the live collector.

## Live service verification

The additive outcome migration and both generated server functions were deployed.
Copied-back source text matched the local generated bundles. Six metadata-only
database checks passed: all three outcomes, validated constraint, private schema
and table protections, blocked client RPCs, and retained server execution access.
No synthetic report was inserted into production.

The user's already-consented 0.26.1 death report received HTTP 201, then HTTP 200
with `duplicate` on an identical retry after deployment. Its original pending
file was left untouched for the fixed client to acknowledge normally. The live
sheet's scheduled refresh displayed the real Keiana/Shores defeat, 119.86 seconds,
with one ended run, one defeat and zero retreats. Retreats remain distinct and
are excluded from victory-rate denominators.

## Evidence and limits

Evidence root: `Saved/Validation/TelemetryDelivery-20261007/`.
Native results are under `Native01/Report/`; the four transport cases have
`Summary.json` and receiver ledgers. `BackendRetreatedValidation.json`,
`LiveDeploymentVerification.json`, `LiveDatabaseVerification.txt`,
`LiveSheetOverview.tsv`, and the two `ConsentedDeath*Check.json` records cover the
backend and live report. No private export token is present in these artifacts.

Milliseconds above measure local receiver arrival, not internet delivery or
spreadsheet refresh. The unavailable-server test simulates HTTP 503; it does not
unplug the network. Sheets refreshes every five minutes. Existing queue limits
(32 reports / 32 MiB, 4 MiB per report, eight attempts) remain; local exports
remain after delivery rejection or exhausted retries. Forced shutdown before a
report is saved cannot guarantee delivery. The new results status line was
source-reviewed; this pass did not repeat the broader rendered UI suite.

Fresh Shipping source/archive/package evidence belongs under
`Saved/Validation/Shipping-Delivery-0.26.2-20261007-01/`. Completion is established
by those pipeline records, not by this pre-packaging document. The Shipping game
must not be launched automatically.

## Reproducing the local delivery audit

Build the Development Editor target first. The tracked runner uses
`Telemetry/tests/loopback-receiver.mjs`, Node.js, and the supplied Unreal Engine
installation. From the project directory, choose a new evidence folder:

```powershell
$audit = @{
    EvidenceRoot = 'Saved/Validation/TelemetryDelivery-Repro-' + (Get-Date -Format 'yyyyMMdd-HHmmss')
    EngineRoot = $env:UE_ENGINE_ROOT
    NodePath = 'node'
}
./Scripts/run_telemetry_delivery_audit.ps1 @audit -Action Start -Case Outcomes
./Scripts/run_telemetry_delivery_audit.ps1 @audit -Action Collect -Case Outcomes
```

Set `UE_ENGINE_ROOT` to the engine installation, or supply `EngineRoot` directly;
`NodePath` also accepts an executable path. Repeat `Collect` until `running` is
false, then repeat the Start/Collect pair for `Retry`, `Offline`, and `Restart`,
in that order with the same arguments. Optional `PortBase` changes the three
loopback ports. Each case refuses to overwrite an existing case folder.
Restart reuses only the isolated Offline profile and receipt ledger. Collect
stops only the recorded receiver after checking its process identity. Reports,
logs, immutable request bodies, and summaries stay under the chosen checkout's
`Saved/Validation` folder. The audit sends synthetic reports to localhost only
and runs the Development Editor, never a Shipping executable.
