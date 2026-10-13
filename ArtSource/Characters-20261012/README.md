# Approved playable character revision — October 12, 2026

The user approved the final four-character animation preview and requested game
integration. This directory prepares those exact approved drawings for the
existing Unreal sprite renderer. It contains no new generated artwork.

## Frozen inputs

`Approved/manifest.json` is the final review manifest, including source crops,
exact pose ownership spans, logical sampling scales and registered foot pivots.
`Approved/Preview-Registration.json` preserves the registration decisions.
Nine PNGs are copied byte for byte from
`ArtSource/CharacterPreview-20261012`:

- Atalanta's main source and final four-pose idle revision with a slim braid and
  visible quiver. The existing attack pose 3 horizontal registration correction
  remains in the main-sheet metadata.
- Hecate's corrected main source, including the floaty silhouette and staff.
- Hoplite's main source for idle/death and the four accepted replacement strips
  for move, attack, dodge and hit.
- Keiana's final wild-wolf sheet with the larger greatsword, source hash
  `29a4f69eea18a94fb6d1f6b72fcfb334d99e3ac854c0a175af8b51248c13b181`.

`Production-Manifest.json` records every frozen PNG hash and the review manifest
hash. The preparation script refuses to replace a different frozen input;
another approved art revision should use another versioned directory.
Original prompts and earlier candidates remain in the preview directory.

## Native pixels and packing

Run `Scripts/prepare_character_revision.py` with Pillow available. It uses only
pixels admitted by the approved ownership spans, samples each approved crop to
its preview logical size with nearest filtering, and applies the approved
alpha threshold: source alpha above 160 becomes opaque, otherwise transparent.
Logical dimensions and foot pivots use JavaScript-compatible rounding.

Each character has one atlas with four poses in each of six rows. The row order
is **idle, move, attack, dodge, hit, death**. Every cell for a character has the
same dimensions and foot pivot, with at least two transparent pixels of outer
padding. Frame metadata contains the exact logical crop rectangle inside that
cell, so padding does not become visible geometry. The original right-facing
art is mirrored around its foot anchor by the existing runtime contract.

| Character | Stable identity | Native atlas | Cell | Cell foot pivot |
|---|---|---|---|---|
| Atalanta | `Atalanta` | 188 × 288 | 47 × 48 | 24, 45 |
| Hecate | `Hecate` | 236 × 324 | 59 × 54 | 25, 52 |
| Hoplite | `FallenHoplite` | 240 × 354 | 60 × 59 | 27, 56 |
| Keiana | `StyxWolf` | 412 × 234 | 103 × 39 | 32, 37 |

Profiles set `AtlasWorldSize` to three times the native atlas dimensions,
preserving three world units per logical pixel even when a large weapon needs
more padding. Camera, collision and character/save identities are unchanged.
No palette filter, interpolated frame, or creative repaint is part of packing.
The existing shared masked character material remains authoritative for lighting.

## Import and timing

Build `ProjectRogueEditor` with the `AtlasWorldSize` runtime support first.
Then run `Scripts/import_character_revision.py` using Unreal's Python commandlet:

```powershell
& 'B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' `
  'B:/Rogue/ProjectRogue/ProjectRogue.uproject' `
  -run=pythonscript `
  '-script=B:/Rogue/ProjectRogue/Scripts/import_character_revision.py' `
  -unattended -nop4 -nosound -RenderOffscreen
```

The importer creates or replaces only `T_` and `DA_` packages for Atalanta,
Hecate, Hoplite and Keiana under `/Game/Art/Characters20261012`. It preserves
the existing `/Game/Art/Animations/M_RogueAnimated` material. Texture settings
are nearest filtering, no mipmaps, uncompressed vector-displacement storage,
sRGB, clamped edges and no streaming. The dimension check runs after a forced
texture save, whose UE 5.8 `PreSave` completes asynchronous texture compilation.
The Blueprint dimension getters also fall back to source dimensions when an
editor commandlet has no platform texture data; native headless checks use the
texture source directly.

Four-frame attack clips retain 10 FPS and release frame 2, keeping the 0.4-second
default attack and halfway release. Hit uses four frames at 28 FPS to retain the
previous 2/14-second duration. Death remains four frames at 7 FPS; dodge remains
four at 20 FPS and still obeys the gameplay duration override. Idle and move use
the review sequence's average visual rate. The variable preview hold times are
preserved as provenance in each frame, but the current runtime plays uniform
frame intervals. Combat and saved IDs are not renamed.

Before replacing an existing destination package, the importer copies it and
any sidecars into `Saved/CharacterRevisionBackup-20261012/<UTC timestamp>`.
It verifies every other Content package remains byte-identical. It never loads
or saves a map and never edits a shared material.

## Verification status and evidence

`Preparation-Validation.json` records completed local checks: 96 nonempty poses,
binary alpha, no neighboring pixels, frames contained inside padded cells,
constant pivots, unchanged nine source PNGs and preserved combat durations.
All four prepared native atlases were visually inspected.

Engine integration is complete in the working project. The separate engine
reports now exist and pass:

- `Saved/Validation/Characters-20261012/Import.json`: imported profiles, source
  hashes, preserved legacy clocks, backups and unrelated-package comparison.
- `Saved/Validation/ApprovedCharacters/Native02/Report/index.json`: eight
  focused native tests passed, zero warnings or failures.
- `Saved/Validation/ApprovedCharacters/Render01/Renders` and `Render02/Renders`:
  52 production captures each, covering Campfire and every pose in both
  facings. Final run: 505 automatic checks, zero failures. Complementary
  visual review uses unobstructed Hoplite in Render02 and Keiana in Render01;
  ground collision clearance alone does not prevent tall scenery overlap.
- Both render runs' `ProtectedAfter.json`: all 16 protected player files
  unchanged.

`Preparation-Validation.json` remains the historical pre-import record; its
`unreal_imported` field is not the current engine status. See
`Docs/ApprovedCharacters-20261012.md` for the integration and build record.
Use `Play-Working.bat` for the updated working game. Existing packaged releases
were not rebuilt.
