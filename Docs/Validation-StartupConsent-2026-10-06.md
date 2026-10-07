# Startup sharing consent validation — 2026-10-06

Target version: **0.26.1-consent**. Scope: first-launch choice, input blocking,
preference persistence, and existing report-sharing safeguards. No combat or
balance changes, broad game audit, or cloud deployment was required.

## Results

- Development Editor compiled successfully with Unreal Engine 5.8.
- `ProjectRogue.Telemetry`: **7 passed, 0 failed, 0 skipped**. The new
  `StartupConsentPersistence` test uses the production preference decoder and
  atomic disk writer. It covers acceptance, refusal, valid legacy choices,
  missing/corrupt preferences, invalid fields, unknown versions, and the
  asynchronous loading gate.
- Four offscreen rendered UI runs: **138 checks passed, 0 failures**.

| Scenario | Text scale | Passed | Failed |
| --- | --- | ---: | ---: |
| Fresh acceptance | 100% | 43 | 0 |
| Restart after acceptance | 100% | 26 | 0 |
| Fresh refusal | 135% | 43 | 0 |
| Restart after refusal | 135% | 26 | 0 |

The UI checks cover equally sized clickable choices, no underlying menu
controls, no implicit choice from Enter or Escape, ignored background/stale
menu clicks, direct run-start protection, held-click and release draining,
persisted decisions, normal menu/settings access afterward, and no repeated
prompt after either decision. All screenshots had zero reported text overflow.
The first-launch images at 100% and 135% were also visually inspected.

Every run used an isolated user directory and transient progression profile.
Character, experience, currency, inventory IDs, equipment, and talents remained
unchanged. No expedition started and no queued/exported run report was created.
Automated sessions suppress report transmission even after accepting.

## Evidence

Root: `Saved/Validation/StartupConsent-20261006/`.

- Editor build: `Build01.log`.
- Native tests: `Native01/Report/index.json`.
- Fresh acceptance: `Accept100Software/User/Saved/Validation/MenuOverhaul/Accept100Software/Report.json`.
- Accepted restart: `Accept100Software/User/Saved/Validation/MenuOverhaul/AcceptRestart100/Report.json`.
- Fresh refusal: `Decline135Software/User/Saved/Validation/MenuOverhaul/Decline135Software/Report.json`.
- Refused restart: `Decline135Software/User/Saved/Validation/MenuOverhaul/DeclineRestart135/Report.json`.

Screenshots are beside each UI report. `Process.json` records each invocation
and isolated directory. The local `run-validation.ps1` reproduces the checks.

## Rendering limitation

Two hardware D3D12 offscreen attempts stalled before map/audit startup; a
hardware D3D11 attempt reached the first prompt but stalled during screenshot
capture. Those isolated test processes were stopped and their logs retained
(`FreshAccept100`, `FreshAccept100Retry`, `Accept100DX11`). No cause was proven.
All four completed UI runs used D3D11 software rendering with the Microsoft
Basic Render Driver. The game's normal rendering configuration was unchanged.
These results validate this UI and its behavior, not hardware rendering or a
full human playthrough. The packaged Shipping game was not launched.

## Shipping handoff

The separate Shipping pipeline must record its source revision and verify the
fresh archive before packaging. Its build and package evidence belongs under
`Saved/Validation/Shipping-Consent-0.26.1-20261006-01/`. This document records
the completed pre-package checks; package success and checksums are reported
by that pipeline's build record and package verification report.
