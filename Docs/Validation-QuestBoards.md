# Quest board cleanup — September 29, 2026

## September 30 navigation extension — verified

The character-first metadata navigation and chapter overflow are implemented in
source. Three new `ProjectRogue.Quests.Navigation` tests cover unchanged category
identities and presentation order, strict multi-digit actions, and readable
chapter overflow with stable character positions at 100%, 135% and 160% text.
The existing native board/persistence tests remain intact.

The focused render harness now has fifteen scenes across 1920×1080 at 100%
text, 1280×720 at 135%, and 1280×960 at 135%. The four additional scenes inject
temporary Chapter III–VI metadata with sparse two-digit category keys. They
exercise chapter overflow, an empty future chapter and returning to character
navigation. No future quest, board, unlock or save data is added. Actual
screen-coordinate category/overflow clicks, the shared keyboard/controller
navigation route and unchanged serialized quest state are checked alongside
the previous tile/privacy checks. All 45 screenshots were captured.

The editor build passed, and all **16 `ProjectRogue.Quests` tests passed** with
zero errors or warnings in the combined native run. This includes the three new
navigation tests and all thirteen existing board, persistence, migration and
reward tests. Results: `Saved/Validation/PowerRetrofit/Native01/Report/index.json`.
The final editor build (`Retrofit-EditorBuild05`) passed. The offscreen
`Navigation01` render review passed **4,954 checks, zero failures**, including
all expected PNG dimensions, actual category/overflow/tile clicks, text fit,
selected-category visibility, and unchanged saved quest state and player files.
Representative progression, enlarged text, 4:3, keyboard-focus and temporary
chapter overflow images were visually inspected. The fixture chapters remain
test-only; no Chapter III–VI content ships with this navigation change.

Full captures:
`Saved/Validation/QuestBoardRuns/Navigation01User/Saved/Validation/QuestBoards/Navigation01`.
Retained [render report](Images/QuestNavigation-20260930/Report.json) and examples:

- [Fresh board](Images/QuestNavigation-20260930/1920x1080-Text100-01-Fresh.png)
- [First completion](Images/QuestNavigation-20260930/1920x1080-Text100-02-First-Completion.png)
- [Partial progress at 135% text](Images/QuestNavigation-20260930/1280x720-Text135-03-Partial-Progress.png)
- [Complete board at 135% text](Images/QuestNavigation-20260930/1280x720-Text135-04-Complete.png)
- [Characters after chapter overflow, 4:3 at 135% text](Images/QuestNavigation-20260930/1280x960-Text135-15-Characters-After-Overflow.png)

The remainder records the preceding September 29 board implementation.

Implemented 15 persistent connected boards for all 235 existing achievements:
two chapter boards, four character stories and nine mastery themes. Every fresh
board has one centered starter selected once from attainable candidates. Layout
positions, reveal neighbors, hitboxes and keyboard focus share the same board
data. Hidden progress and completion remain independent of discovery.

The original Greek stone/bronze board and existing icons are reused. No camera,
achievement target, stable ID, currency reward, mastery unlock or XP calculation
was changed. Quest bonus text now preserves quarter-percent precision.

## Verification

- `ProjectRogueEditor Win64 Development` built successfully. The final incremental
  invocation confirmed the target was up to date.
- All **13 `ProjectRogue.Quests` automation tests passed**, with zero failures,
  warnings or skipped tests. Results:
  `Saved/Validation/Mastery/QuestBoards01/index.json`.
- Five focused board tests cover centered eligible starters, unique connected
  shapes and catalog coverage; persistent serialization and corrupt-state
  rejection; hidden partial progress and simultaneous completion; both legacy
  discovery layouts and retained receipts; and exact quarter-percent XP text.
  Existing quest tests continue covering atomic rewards, delivery retries,
  character/map/run isolation, mastery conditions and run-XP application.
- The production UI render review passed **748 checks**, zero failures, and
  produced **22 screenshots**: eleven scenes at 1920×1080 with normal text and
  1280×720 with 135% text. It checks requested/actual PNG dimensions, text
  overflow, current-board hitboxes at saved positions, real screen-coordinate
  tile clicks, centered starters, concealed metadata, selection/focus state,
  completion-derived XP, and unchanged player-save/preference files.
- The images were visually inspected for the progression sequence, distinct
  story/mastery/desert layouts, selected hidden details and keyboard focus.
  The existing player saves and preferences were byte-for-byte unchanged.

The screenshots use deliberately staged completion receipts in isolated
transient profiles. They demonstrate the actual game UI at different progression
states; they are not human playtest results or balance simulations. No packaged
build was opened. The larger historical mastery/equipment render suite was
updated for logical boards but was not rerun; this pass used the focused review.

The editor build also required placing `RogueShieldPincerSchedule.h` before the
other includes in its `.cpp`. That compile-only adjustment changes no encounter
behavior. An existing unrelated uninitialized-local warning in
`RogueArtPreviewAudit.cpp` was observed in the full compile.

## Reproduce

Build the editor, then run the focused quest group using
`Scripts/run_mastery_native.ps1 -Label <new-label> -Tests ProjectRogue.Quests`.
After it exits, use `Scripts/run_quest_board_review.ps1 -Label <new-label>`.
The latter starts an offscreen engine process, never a playable packaged build.
Unique labels preserve earlier results.

Full captured review:
`Saved/Validation/QuestBoardRuns/Review01User/Saved/Validation/QuestBoards/Review01`.
A copy of its [check report](Images/QuestBoards-20260929/Report.json) and selected
screenshots is retained beside this document.

## Progression screenshots

### Fresh board — one centered starter

![Fresh board](Images/QuestBoards-20260929/1920x1080-Text100-01-Fresh.png)

### First completion — four neighboring objectives revealed

![First completion](Images/QuestBoards-20260929/1920x1080-Text100-02-First-Completion.png)

### Partial progress — completed, revealed and hidden states

![Partial progress](Images/QuestBoards-20260929/1920x1080-Text100-03-Partial-Progress.png)

### Completed chapter board

![Complete chapter](Images/QuestBoards-20260929/1920x1080-Text100-04-Complete.png)

### Additional layouts and states

- [Hidden completion away from the starter](Images/QuestBoards-20260929/1920x1080-Text100-05-Hidden-Completion.png)
- [Hecate's branching story](Images/QuestBoards-20260929/1920x1080-Text100-06-Hecate-Branches.png)
- [Completed Keiana story](Images/QuestBoards-20260929/1920x1080-Text100-07-Keiana-Complete.png)
- [Zeus mastery board](Images/QuestBoards-20260929/1920x1080-Text100-08-Mastery-Branches.png)
- [Ashen Dunes board](Images/QuestBoards-20260929/1920x1080-Text100-09-Dunes-Branches.png)
- [720p with enlarged text](Images/QuestBoards-20260929/1280x720-Text135-06-Hecate-Branches.png)
- [Undiscovered detail remains private](Images/QuestBoards-20260929/1280x720-Text135-10-Undiscovered-Detail.png)
- [Keyboard focus and selected detail](Images/QuestBoards-20260929/1920x1080-Text100-11-Keyboard-Focus.png)
