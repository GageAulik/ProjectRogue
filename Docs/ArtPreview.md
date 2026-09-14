# Playable art preview

The user approved the final aligned **50-degree view** on September 12, 2026,
after playing the foreground preview. It is the visual reference for the
production environment overhaul. See `Docs/ArtDirection.md` for that recorded
decision and `Docs/EnvironmentValidation.md` for the normal-game migration.
This document describes the retained isolated study and its temporary controls.

This opt-in study is separate from the normal sanctuary and expedition. It uses a temporary Keiana profile, the real sword attack and dodge logic, actual Common Bird Swarm acquisitions, and one ordinary directional defender that respawns two seconds after death. Enemy health and damage use the normal runtime values. Death resets the temporary scene; kills grant no XP, gear or obols. The director, pursuit, world-site presentation and run-result persistence do not run here.

Interactive launch from the project directory:

```powershell
& .\Scripts\launch_art_preview.ps1
```

The launcher uses the current UE 5.8 editor build and opens a visible 1600x900 window with `-game -RogueArtPreview`. It does not build, package, copy saves or change settings. The preview stays open until the player closes it. Controls are WASD or arrows to move, Space to dodge, B to switch aiming, 1/2/3 for Bird Swarm rank, C for camera comparison, mouse wheel or +/- to zoom, R to reset, and Escape to pause. These controls never call the normal settings setters or open progression menus. Both the startup profile and viewing-preference subsystems have explicit preview guards.

The approved default camera is orthographic, pitch -50 and yaw -45, at horizontal width 1500. Zoom ranges from 1200 to 2100. C compares a steeper pitch -60 at the same yaw -45; keeping the azimuth fixed avoids rolling the painted architecture. The preview explicitly maintains horizontal viewport width instead of inheriting vertical-axis framing. Movement follows the chosen screen basis, while targeting, dodging, terrain tests and attack warnings remain in world XY coordinates. Character study components follow the camera while the hidden production sprites continue to supply the actual animation clock.

The room uses original painted paving and a transparent oblique arch. Ground remains aligned with world XY, so the camera projects its edges diagonally. Mirrored sampling preserves believable slab scale across a dim surrounding backdrop; the earlier plain gray slab, curb and base blocks were removed after visual review. The user corrected the first arch's overly frontal perspective. Its replacement has upright pillars and strongly diagonal base/lintel edges that follow the ground grid. Measured arch feet have bounded collision footprints shared by player/enemy movement and melee obstruction checks; the opening remains traversable. Architecture and characters sort from their ground anchors, and foreground masonry softens when it covers the player. Character contact shadows use a soft translucent radial shader.

Spirit Wings is the selected presentation of the existing Bird Swarm power. Ten individually animated birds read the real aura radius and pulse clock. Rank growth widens flight paths without inflating the birds. The old single ground flock is released after each preview Divinity tick. The production environment migration also uses this approved flock presentation while preserving the power's identity and gameplay values.

Automated launch: `-game -RogueArtPreview -RogueArtPreviewAudit -unattended -RogueArtPreviewLabel=Standard-01`. Output is `Saved/Validation/ArtPreview/<label>/Report.json` plus six screenshots: rank 1 and rank 3 in both cameras, a genuine defender warning, and the moving arch passage. The audit also checks actual input, radius/size behavior, paused effects visibility, grounded collision, no pickup/progression rewards, one-enemy respawn, and byte-preserved player files. It exits only in audit mode. It is a presentation and integration check, not a balance playthrough.

```powershell
& .\Scripts\launch_art_preview.ps1 -Audit -Label Standard-01
& .\Scripts\launch_art_preview.ps1 -Audit -Label Large-01 -ResX 1920 -ResY 1080
```

The audit has a 45-second simulation-time / 120-second wall-time limit. Use a fresh label for each run. The first full native run had 80 passes and one pre-import missing-texture failure; after import, both ArtPreview native tests passed. Standard-02 then passed all 68 live checks, including actual projected camera width and byte-preserved saves. Its screenshots exposed the architecture alignment issue subsequently corrected at the user's request. Final replacement-arch validation is recorded below after the next rendered check. These are presentation/integration checks, not a balance playthrough or approval to replace all production art.

## Final aligned-arch validation

- `Saved/Validation/ArtPreview-Native-Final/index.json`: all 81 native tests passed, no warnings.
- `Saved/Validation/ArtPreview/Aligned-01/Report.json`: all 110 rendered integration checks passed, six live screenshots inspected at 1600x900. Includes actual material parameters, fixed ground contacts, upright pillar edges, viewport framing, both camera pitches, flock ranks, warning readability, movement, pause, reset, enemy death/respawn and save protection.
- `Saved/Logs/Build-ArtPreview-04.log`: final editor compile succeeded. `Saved/Logs/Import-ArtPreview-04.log`: all textures, measured character profiles, soft shadows and arch material imported successfully.
- The arch uses a camera-facing plane with a material shear that changes with pitch. Its two foot colliders remain fixed; painted verticals stay vertical and both rendered feet coincide with the same ground contacts at 50/60 degrees. It remains illustrated geometry; the painted side faces are not a full 3D model.
- The real player profile SHA256 remains `7C9083EDCC9E7FF1F07E6CE38C74E265F6877F90AD4903063E4919029D91EFD2`, matching `Saved/BeforeArtPreviewSaveHashes.json`.
- Desktop check: the final interactive scene opened in the foreground, the actual `3` key enlarged the flock's orbit, and `+` zoomed the view without editing player settings. Animated wing poses, Keiana attacks and enemy warnings were visible in the live window. Control was left with the user when their input was detected.

Source scope: `RogueArtPreviewSubsystem`, `RogueArtPreviewScene`, `RogueArtPreviewAudit`, the independent character-study and SpiritFlock helpers, and narrow opt-in hooks in GameMode, Arena, Hero, Controller and HUD. There are no saved map additions or changes to item, character, power or talent identities.
