# Lighting and perceived shadows validation

The opt-in `-RogueLightingAudit` rendered review runs only with `-unattended`.
It verifies that both the profile and settings are transient before proceeding.
`Saved/Validation/Lighting/RunLightingReview.ps1` supplies a fresh isolated
UserDir, fixed seed 699783456, and a 1920 by 1080 viewport. It refuses to launch
while another game or editor is running, keeping comparisons free of a second
Unreal workload. The normal player's save and preferences are not loaded or
changed.

## Paired scenes

The review captures before/after images of the actual sanctuary, a small group
of ground/flying enemies and allied summons, a dense enemy group, and a final
Warden attack with overlapping ring/fan projectiles and a filled warning.
The approved camera pitch -50, yaw -45 and normal 1500 view width are retained.
The production spawner, terrain, actor sprites, shadows and renderer are used.
Gameplay actors, sprite frame advancement and environmental animation are held
at fixed poses while each scene is compared. Fingerprints verify that enemy,
ally and projectile positions, character frames, and camera framing remain
identical across the pair. The lighting subsystem and shadow components continue
to run. The comparison switch `rogue.Lighting.Enabled=0` restores the earlier
lighting/shadow presentation; normal play defaults to 1.

Each capture also records the actual world's material collection enable value
and all twelve position/radius and color/intensity vectors. It checks that the
actual hero and textured ground materials expose an enabled `LightingReceive`
parameter, so subsystem bookkeeping alone cannot pass disconnected receivers.
The dense fixture creates four allies before surrounding them with enemies,
respecting the production summoning requirement for clear ground formation
positions and reserving the allies' immediate footprints.

## Frame timings

Each scene is sampled four times in disabled/enabled/enabled/disabled order.
VSync and the frame-rate limit are disabled only inside this isolated process.
Each sample follows 60 warmup frames and measures 240 consecutive platform-clock
frame intervals by default. Screenshots happen after the sample, with a wait
before the next warmup. Reports include mean, median, and 95th percentile frame
times together with actual enemy/projectile populations. This balanced order
reduces one-way warmup effects but is not a substitute for repeated hardware
benchmarks.

These measurements cover a fixed production scene's rendered presentation cost,
including lighting and shadow updates. They do not measure complete moving-run
AI, human readability, or boss difficulty. Screenshot review and normal moving
gameplay remain necessary. The audit exits after completing four scenes and is
bounded to four minutes.

## Current results

The final native regression run (`Saved/Validation/Lighting/Native02/index.json`)
passed 129 tests with zero failures in 39.19 seconds. It includes shadow
grounding/lifecycle, bounded light selection and rebasing, all eight projectile
headings, actual movement, unchanged projectile combat values, and the existing
combat, terrain, progression and shared-inventory tests. Editor build 04 succeeds.

Rendered review **03 passed all 160 checks**, produced eight matched captures,
and completed all sixteen timing samples on September 13, 2026. Its report is
`Saved/Validation/Lighting/03User/Saved/Validation/Lighting/03/Report.json`.
All four scene baselines report the actual material collection enable value 0;
enabled captures report 1. The sanctuary renderer receives eight populated
persistent slots, including the golden ray, cyan portal, purple shrine, and warm
torches/candles. The hero's actual receiver value is 1; all four textured ground
components in the sanctuary and all 127 in the arena have enabled receivers.

The review includes eight enemies and four allies in the small scene; 144 enemies
(29 flying) and four allies in the dense scene; and eighteen actual Warden
projectiles in the boss scene. Essential Warden soul-bolt art remains visible at
zero optional effect strength, with unchanged hit-center projection and actor
positions. Optional combat light pulses stop at zero strength and resume when
the setting is restored. This presentation test does not alter player health.

Mean frame intervals, averaged over two equal 240-frame samples per state:

| Fixed production scene | Lighting off | Lighting on | Added frame time |
| --- | ---: | ---: | ---: |
| Sanctuary | 2.4589 ms | 2.3802 ms | -0.0787 ms |
| Eight enemies and four allies | 2.5849 ms | 2.7590 ms | 0.1741 ms |
| 144 enemies and four allies | 2.8302 ms | 3.0567 ms | 0.2265 ms |
| Warden and eighteen projectiles | 2.7473 ms | 2.9259 ms | 0.1786 ms |

The sanctuary's small negative difference is ordinary measurement variation,
not evidence of a lighting optimization. The dense scene costs about 8% more
frame time in this fixed-pose comparison. These are measurements on the local
test machine, without a frame cap or VSync, and do not predict complete moving
gameplay performance on a tester's computer.

`Saved/Validation/Lighting/CheckLightingPixels.py <report-folder>` performs a
read-only pixel comparison and writes `PixelComparison.json`. Review 03 passed
all five region checks. Mean absolute RGB differences are 18.94/255 in the
sanctuary's central playfield and 2.20/255 in stable torch-side paving outside
the animated golden ray. All other scene regions also differ. The script never
edits captures. These checks establish that the rendering changes reach actual
pixels; final visual quality is assessed by viewing the captures and playing.

Earlier reviews identified and resolved two issues. Review 01 filled ground
summoning positions with enemies before spawning allies; the fixture now creates
its four allies first and reserves their footprints without changing production
summoning rules. Review 02 exposed an early cached material collection instance
that Unreal replaced later in world initialization. The lighting subsystem now
reacquires the world's current instance before writing its parameters. Actual
material-value checks prevent this disconnected-instance failure from passing.

## Packaged release

Windows x64 Shipping version `0.14.0-lighting` built and cooked successfully.
The shareable archive is
`Releases/ChroniclesOfStyx-Windows-Playtest-Lighting-2026-09-13.zip`
(443,043,615 bytes). Its manifest and SHA-256 are recorded in
`Saved/FriendBuild/Manifest-Lighting-20260913.json`. ZIP CRC validation passed;
the 34 runtime files exclude player saves and development files. The packaging
script now hashes files in streamed chunks, supporting the installed Python 3.10.

Launching that release through its included `ProjectRogue.exe` with an isolated
test profile passed all 160 lighting/rendering checks again, including eight
screenshots and the actual cooked Warden soul-bolt material. Results are in
`Saved/Validation/Lighting/ShippingUser/Saved/Validation/Lighting/Shipping`.
The final boss capture was visually reviewed. This packaged smoke test used
120-frame samples; the comparison table above remains the editor's 240-frame
review and should not be mixed with these timings.

All four existing player profile/save-backup files retain their original SHA-256
hashes; see `Saved/Validation/Lighting/ProfilePreservation.json`.
