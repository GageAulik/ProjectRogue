# Lobby, typography and classical blessing cards — 2026-09-11

The editor and Windows Development package build successfully with Unreal Engine 5.8.2. The playable package includes the original Greek bronze/laurel card artwork, Cinzel and Crimson Text faces, thinner interface borders, measured text margins, fixed sanctuary floor ordering and improved lobby text contrast.

## Verified runs

| Run | Actual viewport | Text scale | Result | Evidence |
| --- | --- | --- | --- | --- |
| Final native regression suite | NullRHI | n/a | 31 passed, 0 failed, 0 skipped | [Native report](../Saved/Validation/ClassicUINative/index.json) |
| Editor classical-card visual run | 1600×900 | 135% | 333 checks passed, 0 failed; 92 captures | [Report](../Saved/Validation/Refinement/ClassicUI1600/Report.json) |
| Packaged classical cards and typography | 1600×900 | 135% | 332 checks passed, 0 failed; 92 captures | [Report](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1600/Report.json) |
| Final packaged build | 1920×1080 | 100% | 332 checks passed, 0 failed; 92 captures | [Report](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1920/Report.json) |

The final packaged run took 92.159 seconds. Each rendered report records actual viewport and render-target dimensions, font-scale confirmation, fresh screenshots and individual checks. The editor/package check-count difference reflects their different protected-file sets. The enlarged-text package run includes final card rank labels and power categories; two later lobby-only contrast additions (title shadow and footer backing) are verified in the final 1080p run. They do not change text layout or card rendering.

These are isolated, unattended runs with explicit transient profiles, forced rarity/long-description fixtures and synthetic combat galleries. They verify presentation and covered behavior, not balance or extended human playtesting. No player save reset was performed.

## Visual and interaction coverage

- All eight schools and five rarities; distinct unselected, mouse-hover and keyboard-focus views; whole-card hitboxes and exactly-one acceptance; queued unseen offers reject repeated input.
- Three longest authoritative descriptions from all 52 powers (Grave Captain, Soul Harvest and Asphodel Legion), plus owned Hades current/next values. Every capture reports zero measured text overflow.
- All three character trees, full graph and keystone details, equipment variants/comparisons, collection controls, forge choice, embark/characters/settings, run overview, pause, world offerings and results.
- North/south approaches to all five lobby stations, full garbage collection and a camera round trip. Props retain materials/textures and remain above the whole-courtyard floor.
- Imported font ownership and responsive width/line-height measurements before and after garbage collection. Both font license notices are staged byte-for-byte beside the packaged executable.
- Existing ambient animation, spell-effect, terrain cleanup/rebase, overhead-bar and combat-transition checks remain passing.

The native `ProjectRogue.Refinement.SanctuaryFloorLayerAndSceneryLifetime` test passes on the final source, including courtyard rebuild and full garbage collection.

## Representative final captures

- [Cards with amber mouse hover](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1920/12a-0-ZeusMouseHover.png)
- [Longest current/next descriptions](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1920/14-LongestAuthoritativeDescriptions.png)
- [Armory from the north, with readable footer](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1920/35-2-LobbyArmoryNorth.png)
- [Shrine and title shadow over marble](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1920/35-4-LobbyShrineNorth.png)
- [Results margins](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/ClassicUIPackage1920/48-TypographyResults.png)

## Build and asset evidence

[Final editor build](../Saved/Logs/Build-ClassicUI-Complete.log), [native suite log](../Saved/Logs/Test-ClassicUINative.log), [full cook/package](../Saved/Logs/Package-ClassicUI.log), and [final code-only package refresh](../Saved/Logs/Package-ClassicUI-Final.log) all succeeded. The final refresh reused the successfully cooked, unchanged art/font content. Unreal recovered a temporary local Zen-store connection issue during staging; both package commands completed with exit code 0.

[Package integrity](../Saved/Validation/ClassicUIPackageIntegrity.json) records the final executable hash and confirms the three source PNGs remain identical to the image-generator originals and both shipped OFL notices match their sources. [Save preservation](../Saved/Validation/ClassicUISavePreservation.json) compares the five ordinary save files against the before-work baseline. Each driver also verifies protected preference/save bytes and absence of unintended new player files.

[ClassicUI provenance](../ArtSource/ClassicUI/Provenance.json) contains the exact final image-generation prompts and paths. [Font provenance](../ArtSource/Fonts/README.md) contains official sources, hashes and licenses. Earlier heavy god-card captures and earlier validation reports remain historical; they describe superseded presentation.
