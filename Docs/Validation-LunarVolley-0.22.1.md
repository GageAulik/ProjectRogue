# Lunar Volley and cadence verification — 0.22.1

Date: 2026-09-30. Scope: repeatable Moon Scythe count, effective upgrade
previews and choice eligibility. Existing art, saved IDs, healing, movement,
weapon progression and the six Power Scroll acquisition rules are preserved.

## Native checks

All 32 distinct focused tests passed. The first run, `LunarNative01`, passed
31 of 32. The remaining test tried to acquire Stolen Time through an ordinary
level-up; production correctly rejected that new independent power. After
correcting the fixture to use a Power Scroll, `LunarNative02` passed both
cadence tests with no warnings or failures. This was a test-only correction.

Reports:

- `Saved/Validation/PowerRetrofit/LunarNative01/Report/index.json`
- `Saved/Validation/PowerRetrofit/LunarNative02/Report/index.json`
- Final editor compilation: `Saved/Logs/LunarVolley-EditorBuild03.log`.

Coverage includes 20 successive real Common Lunar Volley purchases; counts
1, 2, 3, 6, 11 and 21; lock/reroll/banish/exhaustion handling; ownership;
reset; the separate ordinary projectile budget; the 16-degree fan; damage;
moving-player returns; outbound/return hit bookkeeping and Echo lineage.
Legacy Moon Scythe collision and animation checks also passed.

Cadence checks compare proposed card values with actual runtime profiles,
including rarity, global cooldown, summons and Stolen Time's first grant.
They cover minimum-interval offers, stale locks, authoritative selection,
signed tradeoffs, unchanged damage-only parent timing and unchanged hero
state while building previews. Power Scroll, separate weapon, pause, healing,
run reset and whole-damage formatting regressions passed.

## Bounded projectile cost

The real projectile tick was measured with 24 stationary enemies, 300 steps
at 1/120 second (2.5 simulated seconds), one warm-up and six measured samples.

| Simultaneous blades | Median total tick time | Median per simulated step |
| --- | ---: | ---: |
| 1 | 2.5238 ms | 0.008413 ms |
| 21 | 50.8626 ms | 0.169542 ms |

The 21-blade case adds 0.161130 ms per simulated step in this fixture. This
measures projectile tick work only, excluding rendering, spawning, enemy AI
and full-run load. It is not a frame-rate guarantee or a claim about arbitrarily
large volleys. The raw results are in `LunarNative01/Native.log`.

## Visual verification

`LunarVolley01` completed with 120 passed checks and zero failures: four 3.4-second clips
at 15 fps, 208 motion frames and six upgrade cards, all 1920×1080. The normal
1500-unit gameplay camera and approved orientation were preserved. Existing
profile and preference files were verified unchanged.

The real projectile counts were 1, 3, 6 and 21 at Lunar Volley ranks 0, 2, 5
and 20. Each recording observed real collision damage and moving delivery
state. These fixed-target scenes isolate delivery; their damage totals are
not a full-run balance comparison. Native tests separately verify returning
volleys following a moving player.

The actual Lunar Volley cards show the next additional blade, including
rank 20 → 21 and 21 → 22 crescents, without a finite maximum-rank label.
Thunderbolt Swiftness shows 3s → 2.727s for its first Common rank. The separate
Thunderbolt damage card retains 3s while showing damage increasing from 317
to 443. The cadence and rank-20 cards were visually inspected for wrapping,
legibility and truncation; their full text fits within the existing card.

Raw report and untouched images:
`Saved/Validation/PowerMotionRuns/LunarVolley01User/Saved/Validation/PowerMotion/LunarVolley01`.
Retained review media: `Docs/Images/LunarVolley-20260930`.
All six cards and representative gameplay frames were visually inspected.
The four encoded videos also decoded fully without errors. At 21 blades,
the narrow fan reads as a dense purple band; individual blades cannot all be
distinguished visually. The exact count is verified from live projectile
state. The existing atlas orientation and 16-degree fan remain unchanged.

## Package verification

The fresh Windows x64 Shipping build, cook, stage and archive succeeded in
145.71 seconds with exit code 0. Unreal automatically recovered a transient
local Zen service connection failure during staging. The pre-existing C4701
warning in `RogueArtPreviewAudit.cpp` remains outside this change.

- Build log: `Saved/Validation/LunarVolley/ShippingBuildCookArchive.log`.
- Archive: `Saved/FriendBuild/Archive-LunarVolley-20260930/Windows`.
- Package manifest: `Saved/Validation/LunarVolley/ShippingPackage.json`.
- Release: `Releases/ChroniclesOfStyx-0.22.1-volley-Windows-x64.zip`.
- ZIP size: 493,065,783 bytes; 34 runtime files; 643,654,059 expanded bytes.
- SHA-256: `7a76cb61d01f7e1e25365e4ad21d9aa738641786996436bd409240b20a8cdc99`.

All ZIP entries passed CRC validation. Per-file hashes, runtime dependencies
and notices were checked. Four development metadata files were excluded;
the package contains no player saves or development source. The prior release
is retained, and the project launcher now prefers 0.22.1. The packaged game
was not launched, as requested. The editor-based checks above are not a human
playtest of the Shipping executable.
