# Power delivery motion — September 30, 2026

The retained review contains **20 clips covering seventeen powers**, at
1920×1080 and 15 fps: seventeen dense scenes plus sparse Tidal Wave, Pestilent
Bloom and Searing Brand scenes. The videos represent 1,103 unretouched gameplay
frames, with the final Bloom recordings replacing their earlier versions.
Normal camera width remained 1500. Save/preference checks confirmed player
files were unchanged and absent files were not created.
The separate `0.22.1-volley` follow-up below adds four Moon Scythe clips and six
upgrade-card screenshots; it does not replace this original twenty-clip review.

| Capture | Automated result | Retained contribution |
| --- | --- | --- |
| `PowerMotion01` | 253 passed, zero failures; 1,051 frames | Seventeen unchanged clips; its two earlier Bloom clips are superseded |
| `Bloom02` | 65 passed, zero failures; 158 frames | Two updated Bloom clips after the opacity adjustment |
| `Tempest03` | 52 passed, **one identity-filter failure**; 52 frames | One Tempest clip accepted through the specific visual/timing review below |

Representative frames from the initial sixteen powers were visually inspected. This identified
one follow-up: mature Bloom flowers obscured enemy torsos in the dense scene.
The production change caps only the mature flower opacity at 45%, preserving
the seed, outline, authored facing, growth and collision. `Bloom02` passed
**65 checks, zero failures**, with 158 new frames after `EditorBuild06`.
Both mature scenes were visually inspected: enemy torsos remain visible through
the flowers. Damage totals and first-hit timing match the initial capture exactly.
The two updated videos replace the initial Bloom videos in the retained review
folder. Olympian Tempest was added after the initial sixteen-power review to
cover its staggered strikes.

`Tempest03` reported "Actual gameplay art is present in captured frames" as
failed. This is a verifier false positive: the production `Strike` method passes
the correct `OlympianTempest` identity to `PlayPower`, whose generic Bolt branch
emits the Zeus sprites without setting `FEffect.VisualId`. The audit's identity
filter therefore leaves `rendered[]` empty. Its global sprite observations are
nonzero, and inspected frames 0002, 0007 and 0014 show blue sky lances at
successive targets. A second reviewer independently inspected frame 0007.

The collision record contains eight separate damage increases at the 15 fps
samples 0.1333, 0.2000, 0.3333, 0.4667, 0.6000, 0.7333, 0.8000 and 0.9333 seconds.
The first impact measured at 60 Hz is 0.0833 seconds. These observations agree
with the authored 0.08-second first delay and 0.12-second stagger, within the
capture intervals. Eight targets receive 2,533.3125 total direct damage.

The [raw report](Images/PowerMotion-20260930/Tempest03-Report.json) still records
**one failure**. The [supplemental review](Images/PowerMotion-20260930/Tempest03-SupplementalReview.json)
records the exact exception, source locations, damage steps and raw-report hash.
The [frame observations](Images/PowerMotion-20260930/OlympianTempest-Dense-Frames.json)
and [visible lances in frame 0007](Images/PowerMotion-20260930/OlympianTempest-Dense-0007.png)
are retained alongside it. Encoding used a one-off invocation with the usual
FFmpeg settings only after this specific manual acceptance. The production
code, original report and normal encoder's failure refusal were not changed.

Latest videos (dense means 25 targets; sparse means three):

| Power | Dense | Sparse |
| --- | --- | --- |
| Tidal Wave | [Play](Images/PowerMotion-20260930/TidalWave-Dense.mp4) | [Play](Images/PowerMotion-20260930/TidalWave-Sparse.mp4) |
| Pestilent Bloom — updated | [Play](Images/PowerMotion-20260930/PestilentBloom-Dense.mp4) | [Play](Images/PowerMotion-20260930/PestilentBloom-Sparse.mp4) |
| Searing Brand | [Play](Images/PowerMotion-20260930/SearingBrand-Dense.mp4) | [Play](Images/PowerMotion-20260930/SearingBrand-Sparse.mp4) |
| Static Field | [Play](Images/PowerMotion-20260930/StaticField-Dense.mp4) | — |
| Eternal Winter | [Play](Images/PowerMotion-20260930/EternalWinter-Dense.mp4) | — |
| Frozen Spikes | [Play](Images/PowerMotion-20260930/FrozenSpikes-Dense.mp4) | — |
| Ember Fan | [Play](Images/PowerMotion-20260930/EmberFan-Dense.mp4) | — |
| Riptide | [Play](Images/PowerMotion-20260930/Riptide-Dense.mp4) | — |
| Divine Reprisal | [Play](Images/PowerMotion-20260930/DivineReprisal-Dense.mp4) | — |
| Wild Hunt | [Play](Images/PowerMotion-20260930/WildHunt-Dense.mp4) | — |
| Ion Sparks | [Play](Images/PowerMotion-20260930/IonSparks-Dense.mp4) | — |
| Deluge | [Play](Images/PowerMotion-20260930/Deluge-Dense.mp4) | — |
| Stolen Time | [Play](Images/PowerMotion-20260930/StolenTime-Dense.mp4) | — |
| Retaliation | [Play](Images/PowerMotion-20260930/Retaliation-Dense.mp4) | — |
| Sacred Ground | [Play](Images/PowerMotion-20260930/SacredGround-Dense.mp4) | — |
| Blood Nova | [Play](Images/PowerMotion-20260930/BloodNova-Dense.mp4) | — |
| Olympian Tempest — manual acceptance above | [Play](Images/PowerMotion-20260930/OlympianTempest-Dense.mp4) | — |

The [review manifest](Images/PowerMotion-20260930/ReviewManifest.json) identifies
each clip's source run and SHA-256 hash. The initial and Bloom reports are also
retained in that folder. All twenty final MP4s were decoded with FFmpeg's error
checks enabled; no decoding errors occurred, and all gallery links resolve.

Initial report and unretouched frames:
`Saved/Validation/PowerMotionRuns/PowerMotion01User/Saved/Validation/PowerMotion/PowerMotion01`.
Initial MP4s: `Saved/Validation/PowerMotionVideos/PowerMotion01`.
Focused capture folders use the same directory pattern with `Bloom02` and
`Tempest03` replacing both occurrences of `PowerMotion01` (including the
`User` directory prefix). Their original PNGs and reports remain unchanged.

`RoguePowerMotionAudit` records actual game-rendered casts of Tidal Wave,
Pestilent Bloom, Searing Brand, Static Field, Eternal Winter, Frozen Spikes,
Ember Fan, Riptide, Divine Reprisal, Wild Hunt, Ion Sparks, Deluge, Stolen Time,
Retaliation, Sacred Ground, Blood Nova and Olympian Tempest. Every power receives a dense scene
with twenty-five stationary enemies at 100,000 Life. Tidal Wave, Pestilent Bloom
and Searing Brand also receive separate sparse scenes with three enemies.
The camera keeps the normal preference-derived gameplay zoom and rotation.
The harness uses existing production artwork and collision; it supplies no art.

Each scene isolates a transient Common rank-one power, including powers whose
normal acquisition is Legendary-only. This is a consistent numerical fixture,
not an acquisition test. Scripted critical-hit, volley and damage hooks trigger
the applicable powers. Timer-driven powers receive one natural initial cast.
Enemy AI and status ticking are frozen; direct impact damage is observed, but
these recordings do not measure full damage-over-time output or balance.

Combat advances in four 60 Hz steps per 15 fps screenshot. Bloom records 5.2
seconds, Eternal Winter four seconds, and other powers 3.4 seconds. The moving
Eternal Winter scene exercises its release timeout; the time-rift scene uses
player contact after arming. Stationary ice release and timed rift expiry remain
covered by native collision tests rather than additional recordings.
The report checks real enemy damage, active delivery state, visible effect
snapshots, relevant travel/growth/release events, frame count and 1920×1080 PNG
dimensions. Every captured frame has matching collision and state observations.
Existing player saves and preferences are compared byte for byte afterward.

After the editor build completes and other game processes exit:

```powershell
Scripts/run_power_motion_review.ps1 -Label <unique-label>
```

Use `-Power PestilentBloom` to repeat only that power's dense and sparse scenes
after a focused visual change. Other supported powers can likewise be selected;
only Tidal Wave, Pestilent Bloom and Searing Brand have sparse companions.

The separate bounded `0.22.1-volley` Lunar Volley review is opt-in:

```powershell
Scripts/run_power_motion_review.ps1 -Label LunarVolley01 -Power MoonScythe
```

It records four 3.4-second normal-zoom clips at Lunar Volley ranks 0, 2, 5 and 20,
corresponding to 1, 3, 6 and 21 actual Moon Scythe projectiles. The independent
power stays Common rank one; the repeatable upgrade retains saved identity
`PowerEvolution.MoonScythe.TwinMoons`. The fixtures check spawned projectile
counts, real damage, travel and visible art. Each clip is followed by one actual
current/next upgrade-card screenshot. Two final cards isolate Common Thunderbolt
Swiftness (3s → 2.727s) and Thunderbolt's damage-only rank 1 → 2 (unchanged 3s).
`cards` in the report retains the current and next ranks, complete choice
description, owned tooltip text for Lunar Volley and actual cadence values for
Thunderbolt. This totals 208 motion frames plus six cards and does not repeat
the other powers or quests.
The unfocused motion run keeps its existing twenty-clip coverage.

`LunarVolley01` completed **120 checks with zero failures**: 208 motion frames
and six actual upgrade cards, all 1920×1080, at the unchanged normal camera
width of 1500. All four encoded MP4s decode without errors. The six cards were
visually inspected; titles, rank lines, current/next descriptions and the appended
seconds comparison fit inside the original card artwork. In particular, the
rank-20 card shows **Rank 20 → 21**, **Now: 21 crescents** and **Next: 22 crescents**,
with no maximum-rank claim.

| Current blades | Lunar Volley rank | Actual motion clip | Current/next card |
| --- | --- | --- | --- |
| 1 | 0 | [Play](Images/LunarVolley-20260930/MoonScythe-01Blades.mp4) | [1 → 2 blades](Images/LunarVolley-20260930/MoonScythe-01Blades-UpgradeCard.png) |
| 3 | 2 | [Play](Images/LunarVolley-20260930/MoonScythe-03Blades.mp4) | [3 → 4 blades](Images/LunarVolley-20260930/MoonScythe-03Blades-UpgradeCard.png) |
| 6 | 5 | [Play](Images/LunarVolley-20260930/MoonScythe-06Blades.mp4) | [6 → 7 blades](Images/LunarVolley-20260930/MoonScythe-06Blades-UpgradeCard.png) |
| 21 | 20 | [Play](Images/LunarVolley-20260930/MoonScythe-21Blades.mp4) | [21 → 22 blades](Images/LunarVolley-20260930/MoonScythe-21Blades-UpgradeCard.png) |

The [Swiftness card](Images/LunarVolley-20260930/Thunderbolt-Swiftness-UpgradeCard.png)
visibly shows **Time between casts: 3s → 2.727s**. The separate
[Thunderbolt rank card](Images/LunarVolley-20260930/Thunderbolt-DamageRank-UpgradeCard.png)
shows **317 → 443 damage**, retaining **every 3s** in both descriptions.

Sampled gameplay frames show the crescents advancing through the controlled
enemy pack. At 21 blades, the narrow spread becomes a dense purple band of
overlapping crescents. The existing atlas advances animation phase while keeping
its established orientation; neither the art nor the 16-degree fan was changed.
The [late-flight frame](Images/LunarVolley-20260930/MoonScythe-21Blades-0018.png)
shows that overlap clearly. The exact 21 independent projectiles are established
by the recorded game state, not by trying to count overlapping sprite silhouettes.
All four clips record actual target damage. These dense stationary fixtures
remain direct collision and presentation evidence, not a DPS balance benchmark.

The [unchanged report](Images/LunarVolley-20260930/Report.json), four per-frame
observation files, six untouched cards and representative gameplay frames are
retained with the videos in `Docs/Images/LunarVolley-20260930`.
The [review manifest](Images/LunarVolley-20260930/ReviewManifest.json) records
the inspected frames, findings, source directory and artifact SHA-256 hashes;
copied evidence matches its source byte for byte. Original frames remain at
`Saved/Validation/PowerMotionRuns/LunarVolley01User/Saved/Validation/PowerMotion/LunarVolley01`.

Wait for its `Report.json` and zero failures. Then encode the untouched images:

```powershell
Scripts/encode_power_motion_review.ps1 -CaptureDirectory <capture-folder> -OutputDirectory <new-video-folder>
```

The encoder verifies every requested complete frame sequence before producing
individual MP4 previews with the project-local FFmpeg. It refuses a failed
audit and preserves existing videos. Output metadata identifies the source
capture folder. Actual frame/video inspection remains required; state checks
alone do not establish visual quality, and these fixtures are not human playtests.
The Tempest identity-filter limitation above remains in the audit and will
recur until its visual matching receives a separately reviewed correction.
