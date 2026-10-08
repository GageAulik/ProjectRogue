# The opening passage

The opening is a new presentation before the existing lobby. It runs once per
game instance: Drugstore Studios fades in and out, the optional first-launch
playtest data choice appears when needed, and the title menu fades in. Play
rises through the volcanic painting, fades to black, and reveals the current
lobby. Returning from a descent continues using the existing lobby flow.

The studio lasts 1.9 seconds. The title menu enters over 0.65 seconds. Play's
rise lasts 1.1 seconds, followed by a 0.5-second lobby reveal. Lobby movement,
interactions and expedition starts become available after that reveal.
The studio prewarms the menu artwork, and visible timing caps slow frame
advances so loading cannot consume the opening fade before it is displayed.
Keyboard arrows/W/S, Tab, the controller D-pad or left stick move between Play,
Settings and Quit. Enter, Space or controller A activates the focused choice.
Escape/controller B returns from Settings. Mouse targets follow the displayed
text and the existing Settings controls.

## Replace the title

Edit the `[/Script/ProjectRogue.RogueHUD]` section in `Config/DefaultGame.ini`:

- `MainMenuTitle`: default `Chronicles of Styx`; title lettering is never baked
  into the painting.
- `MainMenuTitleFont`: a FontFace asset; the supplied font is Cinzel.
- `MainMenuTitleSize` and `MainMenuTitleColor`: title appearance.
- `MainMenuTitleCenter`: the title anchor in the existing 1440 by 900 safe UI
  canvas. The default `(1090,145)` places it at the upper right.
- `StudioText`: default `Drugstore Studios`.

These properties are also exposed on the native HUD under Launch Menu. Long
replacement titles wrap and fit the title's reading region. Preferences still
control reading size. The main-menu choices use open serif text and warm color
feedback rather than the framed buttons of the game's internal menus.

## Original artwork and motion

`ArtSource/MainMenu` retains generated originals, their individual prompts,
eight native RGBA production plates, a sampling/hash manifest and composition
previews. All runtime plates share a 768 by 432 native canvas, nearest
filtering, no mipmaps, clamped edges and no texture streaming.

| Plate | Parallax depth | Role |
| --- | ---: | --- |
| Atmosphere | 0.025 | Opaque crimson sky and distant atmosphere |
| FarRuins | 0.16 | Receding Greek ruins |
| MidCliffs | 0.36 | Temple cliffs and distant falls |
| NearTerrain | 0.64 | Lava channels and nearer banks |
| Foreground | 1.0 | Dark framing columns and masonry |
| Smoke | 0.48 | Stepped transparent atmospheric smoke |
| MidLavaGlow | 0.36 | Exact hot pixels of the middle cliffs |
| LavaGlow | 0.64 | Exact hot pixels of the nearer lava |

Smooth pointer interpolation and slow independent drift move the depth layers.
Play shifts nearby planes downward farther than distant planes, suggesting a
rising view without moving the gameplay camera. The top-connected foreground
column uses its clamped nearest edge above the source canvas so the rise does
not reveal a flat crop boundary. Moving light bands stay masked to the actual
lava artwork, and the Impact flashes preference reduces their light variation.
Small pixel ash and ember clusters follow independently seeded trajectories.

`Scripts/prepare_main_menu_art.py` reproduces the documented native sampling,
palette, alpha and emission derivatives. `Scripts/import_main_menu_art.py`
imports and verifies `/Game/Art/MainMenu` assets while checking that generated
originals remain unchanged.

## Verification

The dedicated `ProjectRogue.LaunchMenu` tests cover lifecycle gates, saved
consent, clock monotonicity, repeated activation and existing audit routing.
`Scripts/run_launch_menu_review.ps1` runs an isolated visual review, verifies
that player files remain unchanged, and encodes only the raw renderer frames.
See `Docs/Validation-MainMenu-2026-10-08.md` for the actual results and limits.
