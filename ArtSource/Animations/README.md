# Character animation sources

Fifteen original transparent PNG sheets were generated with the built-in image generation tool: three Fallen Hoplite weapon sheets, three Hecate weapon sheets, six paired enemy sheets, one Atalanta bow sheet, and two paired ally sheets. The exact prompts are in [prompts.json](prompts.json), [hecate-prompts.json](hecate-prompts.json), and [armies-prompts.json](armies-prompts.json). All prior art remains intact. These files are copied originals with no raster splitting, cropping, alpha keying, resizing or other image processing. PNG headers identify all fifteen as RGBA. [alpha-validation.json](alpha-validation.json) records the earlier read-only alpha inspection; [frame-measurements.json](frame-measurements.json) covers the current fifteen sources; [armies-alpha-validation.json](armies-alpha-validation.json) records untouched-source hashes and alpha coverage for Atalanta and the four allies.

Run [Scripts/analyze_animation_layouts.py](../../Scripts/analyze_animation_layouts.py) to measure source alpha without changing the images. It writes JSON and native `RogueAnimationFrames.inl` metadata. Then run [Scripts/build_animation_assets.py](../../Scripts/build_animation_assets.py) through the compiled Unreal editor's Python commandlet. The maintained script imports fifteen nearest-filtered, uncompressed, nonmipped whole textures, maintains masked unlit `M_RogueAnimated`, and creates or updates twenty-three standard `DA_*` profiles under `/Game/Art/Animations`. Seven hero profiles cover spear/bow/staff for Hoplite and Hecate plus Atalanta bow; twelve enemy profiles share the six paired enemy textures, while SkeletonWarrior, SkeletonArcher, Ghost and GraveCaptain share two original ally textures. A changed PNG requires explicit texture reimport because existing imported textures are reused.

The seven hero sheets have a nominal four-column, five-row pose order, with actual dimensions **1122 × 1402**. Paired enemy and ally sheets use four columns and eight rows at **887 × 1774**; the first character's frame offset is 0 and the second's is 16. These grids specify pose order, not mandatory equal-cell clipping. Generated silhouettes sometimes cross a nominal boundary.

`FRogueAnimationFrame` provides measured `UVMin`, `UVMax`, `Anchor` and `ClipPlanes`. The rectangle includes the intended pose, the foot anchor keeps it aligned through playback, and a 16-plane convex alpha envelope rejects neighboring fragments where rectangles cross nominal cells. The renderer changes UVs and transforms rather than rewriting image pixels. Imported profiles and native fallback profiles use the same measured metadata. Unspecified frame layouts retain a regular-grid fallback for separately authored profiles.

| Local frames | Clip | Playback |
|---|---|---|
| 0–1 | Idle | Loop, 3 fps |
| 2–3 | Hit | Once, 14 fps |
| 4–7 | Move | Loop, 10 fps |
| 8–11 | Attack | Once, release at local clip frame 2 |
| 12–15 | Death | Once, 7 fps, hold last frame |
| 16–19 | Hero dodge / Hecate blink / Atalanta swift step | Once, fitted to actual dodge duration |

Hero attack duration is fitted to weapon cadence. Spear uses a throw, bow a draw/release, and staff a casting thrust. Hecate has distinct weapon and blink poses. Atalanta has her own bow and swift-step poses. Allied melee strikes and arrows also release from the attack clip timing. Combat projectiles release when the attack reaches its release frame. Moving remains possible during attacks; dodging cancels unreleased attacks. Enemy attack duration aligns the release frame with the end of the ground warning. Dead enemies become untargetable immediately and retain only their brief collapse visual. Right-facing artwork is mirrored for opposite horizontal facing; these are not complete eight-direction sets.

New characters select an `AnimationProfileId` from their character definition. A matching `/Game/Art/Animations/DA_<Id>` data asset can supply another texture, grid and clip map without changing the combat classes. Optional `[/Script/ProjectRogue.RogueAnimationConfiguration]` profile overrides can redirect IDs to assets at other paths. Native built-in profiles provide the initial catalog and fallback.

Source inspection checks the intended character, pose sequence, style and transparency. Import, frame-release automation and rendered inspection are separate checks; consult [the current verification record](../../Docs/Validation.md) for executed results. The [historical living-world checkpoint](../../Docs/Validation-LivingWorld.md) explicitly retains its then-known Warden effect clipping limitation. Having measured metadata does not by itself certify that every frame or disconnected effect is complete.
