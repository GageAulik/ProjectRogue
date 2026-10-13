# Approved playable characters — October 12, 2026

The user approved the final four-character browser preview and requested
integration. The approved artwork is imported and connected to gameplay,
Campfire selection and character portraits in the working project. Launch
`Play-Working.bat` to use the current compiled project. Existing packaged
releases have not been rebuilt by this revision.

The authoritative sources are the current manifest, unchanged original PNGs,
measured ownership masks and registration in
`ArtSource/CharacterPreview-20261012`. Final preparation freezes those inputs
under `ArtSource/Characters-20261012` and packs their exact native samples into
four isolated atlases. Earlier rejected sources remain historical evidence.

Each character has 24 authored poses: four each for idle, movement, attack,
dodge, hit and death. The original camera and gameplay identities remain.
World rendering uses three world units per native pixel, independent of atlas
padding, crouches and extended weapons. Campfire uses the same native images
with a shared display scale. Opposing horizontal facing mirrors the approved
poses using the existing runtime convention.

Attack still releases on frame 2 of 4 at half of the gameplay duration.
Attack, hit, death and dodge durations retain their previous contracts.
Visual idle timing may reflect the new four-pose animation; no weapon rules,
stats, collision, attack cadence or saved character identity changes.

## Validation

The Development Editor build succeeded. The importer created four textures
and four animation profiles under `/Game/Art/Characters20261012`; all 96 poses
passed validation, all nine approved source PNGs stayed unchanged, and 413
unrelated Content packages stayed byte-identical. Shared materials and maps
were not changed by the import.

All eight focused native tests passed, with zero warnings or failures. They
cover animation profile aliases, all poses, mirrored anchors, native pixel
scale, combat release/recovery timing, weapon and caster behavior, and
character identity isolation.

Two production renderer reviews each captured four Campfire views and all
96 poses in both facings at 1920 × 1080 with the normal 1500-unit camera width.
The final run passed 505 automated checks. Visual review used both runs:
Render02 exposes Hoplite's complete spear/grip silhouettes, while Render01
exposes Keiana's full sword and body. Terrain collision clearance does not
guarantee that tall scenery is clear in screen space; scenery partly overlaps
Hoplite in Render01 and Keiana in Render02. The original Render02 report's
"full silhouettes" check label means ground collision clearance; its source
label has been corrected. No asset defect was found in the combined review.

The review uses isolated transient player profiles, four real hero owners on
expedition terrain, and the production Campfire menu. It samples authored
poses manually and is not a complete human playthrough. All 16 protected
player save, settings and telemetry files remained unchanged after both runs.

Evidence:

- `ArtSource/Characters-20261012/Preparation-Validation.json`: exact sampling,
  ownership, transparency, registration and source preservation checks.
- `Saved/Validation/Characters-20261012/Import.json`: successful engine import.
- `Saved/Logs/Build-ApprovedCharacters-03.log`: tested build.
- `Saved/Logs/Build-ApprovedCharacters-04.log`: final build after clarifying
  only the terrain-clearance diagnostic text and its comment.
- `Saved/Validation/ApprovedCharacters/Native02/Report/index.json`: 8 passed.
- `Saved/Validation/ApprovedCharacters/Render01/Renders/Report.json` and
  `Render02/Renders/Report.json`: 52 captures per run and automated results.
- `Saved/Validation/ApprovedCharacters/Render01/ProtectedAfter.json` and
  `Render02/ProtectedAfter.json`: before/after player-file hashes.

The earlier Native01 run retained a stale assertion naming Hecate's old
texture; that assertion now names the approved texture and passes in Native02.
Historical preparation and earlier run reports remain intact.
