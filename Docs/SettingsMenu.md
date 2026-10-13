# Settings menu

The October 12, 2026 Settings revision follows the supplied Death Must Die
recording's narrow category menu and broad settings panels, with the existing
Chronicles of Styx volcanic title palette, original Greek ornament, Cinzel
headings and Crimson Text labels. It reuses existing imported artwork.

The composition uses a 1920×1080 reference canvas. The category frame is
470×760 at (730,180); category pages use a 1400×900 frame at (270,90).
The canvas fits the viewport uniformly and is centered on wider displays.
The title entry retains its live volcanic scene. Lobby and paused-descent
entries dim their own scene. Closing the latter returns to the pause menu.

`Play-Working.bat` launches the current compiled project, including this menu.
`Play.bat` still selects its existing packaged release.

## Pages and effects

- Gameplay: independent ordinary damage, critical-hit and healing numbers;
  expedition camera zoom with a truthful Farther/Closer scale and default mark.
- Loot Filter: hide ground labels for Common, Magic, Rare, Unique or Legendary
  equipment. Nearby labels show at most eight non-overlapping items. Filtering
  never removes pickups, beams, rewards, inventory or collection eligibility.
- Controls: real keyboard binding capture for movement, dodge, interaction,
  manual aim and existing menu shortcuts. Conflicts and reserved keys are
  explained before changing anything. Escape or controller B cancels capture.
  Arrow keys, Enter, Escape and the established controller navigation remain
  available. Controls reset restores the keyboard bindings only.
- Accessibility: cursor size (75–200%), cursor highlight and camera shake.
- Display: supported resolutions, fullscreen/borderless/windowed, VSync and
  cursor confinement. Borderless uses the desktop resolution. Confinement
  releases normally when another application gains focus.
- Graphics: existing Impact flashes control, whose help describes its broader
  decorative-effect coverage. Essential attacks and warnings remain visible.
- Audio: Master volume and Sound effects, using the actual existing routing.
  Master zero mutes all audio. Sound effects includes interface feedback.
- Text: existing 100–135% reading scale and a live preview.
- Playtest data: existing consent, recipients, report scope and delivery status.

Music, voice, dialogue auto-advance and reference-game rendering-pass controls
are omitted because the corresponding independently controlled systems do not
exist in this project. Controller gameplay bindings are not presented as
editable keyboard bindings.

## Interaction and persistence

Mouse hover and keyboard/controller focus share warm amber feedback and a
bottom description strip. Diamond switches have distinct filled/inset states
and an explicit On/Off description. Slider tracks support click/drag; labels
only focus their row. Arrows and D-pad adjust focused sliders with hold repeat.
Back returns one level and restores category focus. Opening/closing/capture
inputs are drained before gameplay can receive them.

Ordinary preferences apply and save immediately. Reset affects the current
category only; it never alters reporting consent or progression.
Resolution, window mode and VSync changes require explicit Keep within fifteen
seconds of real time, including while the game is paused. Revert/timeout
restores the prior configuration. A saved rollback record also restores an
unconfirmed preview after interruption or incidental engine config writes.
Automated/offscreen sessions refuse actual display changes.

## Implementation and validation

`RogueOptionsCanvas.cpp` owns shared layout and navigation;
`RogueSettings.cpp` preserves and extends the existing preference storage;
`RogueDisplaySettings.cpp` owns display confirmation and recovery;
`RogueInputBindings.cpp` and `RoguePlayerController.cpp` apply real bindings;
`RogueGroundLootLabels.cpp` supplies presentation-only filtered labels.

`Scripts/run_settings_menu_review.ps1` captures the actual renderer through an
isolated user directory and compares protected player files before/after. The
review covers the title, all nine pages, binding capture/conflicts, lobby,
paused descent and production click/navigation routes. Native tests cover
preference persistence and category isolation, binding validation, confirmation
deadlines and interrupted-preview recovery. Completed evidence belongs under
`Saved/Validation/SettingsMenu-20261012`; source implementation alone is not
evidence of successful runtime or visual acceptance.

### Completed review — October 12, 2026

The Development Editor build succeeded. `Native01/Report/index.json` records
eight passing Settings, Audio and LaunchMenu tests with no failures or warnings.

| Renderer review | Viewport | Reading scale | Checks | Captures |
| --- | --- | --- | --- | --- |
| Standard02 | 1920×1080 | 100% | 170 passed, 0 failed | 17 |
| Small01 | 1280×720 | 100% | 170 passed, 0 failed | 17 |
| LargeText01 | 1920×1080 | 135% | 170 passed, 0 failed | 17 |
| Ultrawide02 | 3440×1440 | 100% | 170 passed, 0 failed | 17 |

Each review's `Summary.json` records that all sixteen protected player files
remained unchanged. The unretouched captures were visually inspected for
spacing, readability and modal fit. The final Display page opens on the page
containing the current resolution; LargeText01 and Ultrawide02 exercise this.
Earlier Standard01 and Ultrawide01 evidence is retained: those runs exposed
review-harness timing and letterbox-coordinate errors, corrected before the
successful runs above.

Display confirmation deadlines and interrupted-preview config recovery passed
native tests; offscreen reviews do not change physical display modes. Keyboard
capture, conflict rejection, reset and actual Interact binding changes passed
runtime review; a fresh normal-launch binding reload was not exercised by the
unattended review. These results establish automated and visual review, not
the user's final visual approval.
