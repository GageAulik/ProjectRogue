# Main menu validation — 2026-10-08

Target version: **0.29.0-main-menu**. Scope: the new Drugstore Studios opening,
original volcanic pixel-art main menu, Settings access, and upward transition
into the existing lobby. The lobby itself is not redesigned by this release.

## Completed checks

- Unreal Engine 5.8 Development Editor compiled successfully. Final log:
  `Saved/Validation/LaunchMenu-20261008/Editor-Build-Final.log`.
- Native tests: **11 passed, 0 failed, 0 skipped** in `Native02/Report/index.json`.
  Three `ProjectRogue.LaunchMenu` tests cover lifecycle and consent gates, saved
  choices, monotonic timing, repeated activation, and existing automation
  routing. Eight `ProjectRogue.Telemetry` tests cover the existing sharing,
  persistence, queue, privacy and capture safeguards.
- Final rendered reviews: **271 checks passed, 0 failures**, with 24 snapshots
  and a separate contiguous 102-frame opening sequence.

| Final review | Viewport | Reading scale | Passed | Failed | Snapshots | Motion frames |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Standard04 | 1920 × 1080 | 100% | 187 | 0 | 12 | 102 |
| Ultrawide13502 | 3440 × 1440 | 135% | 84 | 0 | 12 | 0 |

Both rendered reviews force a fresh first-launch sharing choice, exercise an
explicit refusal, and then enter the new main menu. Unfocused Enter cannot
silently make that choice. The splash and consent screen expose no underlying
menu controls; direct expedition starts are blocked during the opening.

The audit checks real rendered menu hit regions and screen-coordinate clicks.
Simulated keyboard and controller input enters the production input handler:
Down focuses Settings, controller D-pad moves focus, controller A opens
Settings, and Escape returns to the new main menu. A mouse Sound effects
adjustment focuses that actual row; subsequent keyboard Right changes it by
exactly five percentage points while preserving master volume and camera zoom.
The title is transiently replaced with `YOUR GAME TITLE` and restored afterward.
Every final snapshot reports zero text overflow and its requested dimensions.

Play enters an observable rise, removes the menu controls, and keeps lobby
movement and expedition actions blocked through the reveal. Repeated Play and
stale expedition clicks cannot skip that transition. Completion returns
ordinary input to the established lobby. The audit preserves hero location,
camera settings, character identity, XP, currency, inventory IDs, equipment and
talents, and never starts an expedition.

Each review uses its own isolated user directory and transient profile.
Both final comparisons confirm that all twelve protected player files retain
their original SHA-256 hashes and lengths. These files include existing local
save, report, telemetry and relevant preference files. Unattended reviews do
not transmit playtest reports.

## Visual review and motion evidence

Actual renderer images were inspected for the studio splash, complete first
menu, pointer parallax, keyboard focus, Settings, replaceable title, intermediate
rise and existing lobby. The mirrored composition places Greek ruins and lava
on the left and a readable dark title/menu region on the right. Main-menu
choices remain open text with warm focus feedback. The native pixel artwork
retains crisp nearest filtering; the reviewed images show no missing layer,
alpha fringe, exposed foreground crop or title clipping at either aspect ratio.
The existing Settings screen retains its established framed controls.

Raw Standard04 frames were also inspected across studio fade, menu fade and
idle, upward movement, black handoff and lobby reveal. Nearer planes move
farther downward than distant planes, giving the rising-view effect without
moving the gameplay camera. The landscape is complete during the first menu
fade. Environmental smoke, lava light, ash and ember samples remain aligned
with the scene.

The flow movie is encoded directly from the 102 unretouched PNGs at 15
presentation frames per second. It shows the opening and Play handoff; the
first-launch choice and Settings interaction are captured separately as
snapshots. No frames are composited, painted over or replaced.

- Movie: `Saved/Validation/LaunchMenu-20261008/Standard04/ChroniclesOfStyx-Launch-Flow.mp4`
- SHA-256: `9246A0C9DCABECF67CEEB94564AA42BAE05E7BA9A7875CDE4F824A0084795BDE`
- Raw sequence: `Standard04/User/Saved/Validation/LaunchMenu/Standard04/Flow/frame-0000.png`
  through `frame-0101.png`, beneath the same evidence root.

## Evidence and reproduction

Evidence root: `Saved/Validation/LaunchMenu-20261008/`.

- Native report: `Native02/Report/index.json`.
- Standard report: `Standard04/User/Saved/Validation/LaunchMenu/Standard04/Report.json`.
- Ultrawide report: `Ultrawide13502/User/Saved/Validation/LaunchMenu/Ultrawide13502/Report.json`.
- Each capture's twelve numbered PNGs are beside its report. `Process.json`
  records the invocation and isolated directory. `ProtectedBefore.json` and
  `Summary.json` record the protected-file comparison; `Video.json` records
  encoding provenance and movie hash for Standard04.

`Scripts/run_launch_menu_review.ps1` reproduces the rendered checks. Use a fresh
label for every run so existing evidence is preserved. For example, from the
project directory after compiling Development Editor:

```powershell
./Scripts/run_launch_menu_review.ps1 -Action Start -EvidenceRoot Saved/Validation/LaunchMenu-Review -Label Standard -Motion -FreshConsent -SoftwareRender
```

After that process completes, use the same evidence root and label with
`-Action Collect`, then `-Action Encode`. Encoding requires a completed passing
review and a contiguous raw sequence. Run the ultrawide check separately using
`-Width 3440 -Height 1440 -TextScale 1.35 -FreshConsent -SoftwareRender` and a
fresh label; omit `-Motion` for the snapshot-only review.

## Limits and retained diagnostics

Final rendered reviews use offscreen D3D11 software rendering with the Microsoft
Basic Render Driver and a fixed presentation clock. Their movie establishes
visible ordering and sampled motion; it is not a hardware frame-rate benchmark,
real-time desktop recording, physical controller test or full human playthrough.
Audio-device behavior and the final Shipping executable were not tested by
these captures. Packaging and release-upload verification are recorded by the
separate Shipping pipeline.

Earlier attempts are retained as diagnostics and are superseded by the final
reviews above. Standard01 exposed a capture-readiness bug: world Tick waited
for a HUD Canvas that the engine clears after drawing. Standard02 exposed a
watchdog error after a slow but completed first software readback. Both audit
issues were corrected without changing gameplay. Standard03 passed its checks,
but visual inspection of Ultrawide13501 caught lazy texture readiness on the
first menu frame. Artwork now prewarms during the studio, and final Standard04
and Ultrawide13502 confirm the complete landscape at first menu presentation.
