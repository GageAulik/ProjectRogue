# Spell motion — 0.16.2-spellmotion

September 16, 2026. Completed and packaged. This update animates the approved Ember Fan and turns the user's Moon Scythe crescent into a launched projectile with changing drawn arc poses that sweep counterclockwise while staying flat.

## Ember Fan

The six authored flame frames play once per cast, preserving the existing damage, cooldown, and 0.42-second visual duration. Details, original sources, and full built-in image-generation prompts are in [EmberAnimation.md](EmberAnimation.md).

## Moon Scythe

The user's exact attachment is [MoonScythe.png](../ArtSource/SpellEffects/MoonScythe.png), SHA-256 `dea7241d8b67ad033b3d20d1d71b367d5a4834aa06f2b02b410e9678037fec24`. It remains unchanged as the reference and static fallback. Its measured region is (224,232), size1112x560 in the 1536x1024 RGBA image.

The final animation uses [MoonScythe-Animation.png](../ArtSource/SpellEffects/MoonScythe-Animation.png), source SHA-256 `928b84ff778b3fc8fe9ecd79a2feb380c91f4e51dbcb35f32ddfba4ca89273aa`. The built-in image-generation tool authored eight changing arc poses plus a loop-alignment refinement. Both complete prompts and the preserved first revision are documented in [MoonScythe-Animation-Prompt.md](../ArtSource/SpellEffects/MoonScythe-Animation-Prompt.md). The supplied stock water-arc reference is motion inspiration only and is not imported as game artwork.

The [Death Must Die Blades reference](https://dmd.fandom.com/wiki/Blades) establishes the moving, rotating blade inspiration. The user's explicit request is to shoot outward. This adaptation retains Moon Scythe's identity and magic damage rather than importing the reference game's damage/status rules.

The crescent fires along the captured aim, plays its eight counterclockwise arc poses at 16 frames per second (two loops per second), and pierces enemies along the path. Baseline travel is 520 world units at 420 units/second with a 55-unit hit radius. Area and Breadth scale the radius, artwork, and travel range together. The existing 2.8-second base cooldown and `(22 + 17 * rank * rarity multiplier)` base damage calculation are retained, including their existing damage and cooldown modifiers.

It stops at solid obstacles, may fly over water, and expires at its range or lifetime. An enemy can be damaged only once by each cast, even across overlapping frames or unusually long frames. The existing power ID, six-power slot rule, mastery ranks, and attribution remain stable. Current/next descriptions share the same effect calculations as combat. The projectile does not trigger basic-weapon critical, split, or hit-proc rules. The common 384-projectile world budget still applies.

The user rejected both early rotating-image implementations and clarified: “spin like a saw blade and stay flat, not spin the same image.” The final quad has a fixed pose and displays changing drawn frames. Its opening and luminous edge advance around a stable horizontal oval, with perspective baked into the art. Common 360x308 crops use localX12; the upper row begins atY134, the lower atY102, compensating for the atlas's measured row centers. There is no procedural rotation of the sprite. The projectile center translates outward; animation pauses with gameplay.

## Verification and release

- Final runtime editor compilation succeeded (`Saved/Logs/SpellMotion-EditorBuild07.log`); the subsequent capture-fixture correction compiled successfully in `SpellMotion-EditorBuild08.log`.
- `EmberAnimationEditor02`: 97 checks passed, zero failures; 25 actual-game frames at 30 fps cover the complete six-frame cast and expiry. The corrected audit isolates the real cooldown cast from the separate acquisition flourish. That fixture correction supersedes the first capture's anchor assertions.
- The user rejected `MoonAnimationEditor01` and `MoonAnimationEditor02`, which rotated the same picture on different planes. They are historical iteration records, not final visual evidence. The approved direction instead uses changing drawn arc poses on a fixed quad.
- Independent review of all eight authored poses in `MoonAnimationEditor04` confirmed a horizontal oval, counterclockwise opening progression, and outward travel without visible atlas bleed, matte or clipping. Its single audit failure was a float-timestep boundary mismatch in the test clock; the runtime was correct. The corrected fixture uses the actual supplied timestep accumulation, verifies it stays within 0.00001 seconds of the requested timeline, and captures through natural expiry.
- The fresh Hecate fixture retains her actual 1.288 area multiplier, including starting equipment: 669.76-unit range and 1.59467-second flight. The final capture dynamically includes a blank tail after expiry instead of freezing the last moving frame. The preview encoder reads the report's frame count and actual cooldown.
- `MoonAnimationEditor05`: 544 checks passed, zero failures; 55 actual-game frames at 30 fps cover the eight drawn poses, stable display plane, outward travel, pause and natural expiry. The preview plays the captured sequence and holds the empty scene to the measured 2.8-second cooldown. The final frame was also visually inspected to confirm complete disappearance.
- Both original PNG sources retain their recorded hashes after import. Runtime material sampling does not rewrite them.

`SpellMotionNative04` passed all 160 native tests with zero failures, warnings or skipped tests in 54.15 seconds. Five copied-profile migration fixtures also passed with their source saves unchanged. Only the capture fixture changed afterward; gameplay and its native checks remain unchanged.

The final Shipping build succeeded (`Saved/Logs/SpellMotion-ShippingBuild02.log`, 67.78 seconds), using the fresh archive `Saved/FriendBuild/Archive-SpellMotionFrames-20260916/Windows`. Both captures then passed in the actual packaged executable: `MoonAnimationShipping01` has 544 checks and 55 frames; `EmberAnimationShipping01` has 97 checks and 25 frames. Zero failures. Packaged screenshots were also visually inspected. Their complete reports are under `Saved/Validation/SpellEffects/<label>User/Saved/Validation/SpellEffects/<label>/Report.json`.

The earlier `Archive-SpellMotion-20260916` candidate contains a rejected visual revision and is not the release. Earlier unsuccessful checks remain on disk as iteration records, not final acceptance evidence.

The release is [ChroniclesOfStyx-0.16.2-spellmotion-Windows-x64.zip](../Releases/ChroniclesOfStyx-0.16.2-spellmotion-Windows-x64.zip), 461,453,810 bytes. SHA-256: `5d646f912ce027ca70536ec6c94b4fcb09034396fe18a0aecdf785439e7abff1`. The package report is `Saved/Validation/SpellMotion-Package.json`: 34 runtime files, ZIP CRC verified, no player saves or development files. Previous releases remain intact.

## Actual packaged-game previews

- [Moon Scythe GIF](Images/SpellMotion/MoonScythe.gif) / [full-resolution video](Images/SpellMotion/MoonScythe.mp4).
- [Ember Fan GIF](Images/SpellMotion/EmberFan.gif) / [full-resolution video](Images/SpellMotion/EmberFan.mp4).

These previews use captured game frames, with a blank hold through the cast cooldown. The original generated art, source hashes, complete built-in generation prompts, runtime sampling details, native checks and packaged evidence are preserved above.
