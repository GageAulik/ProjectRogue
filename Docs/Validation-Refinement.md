# Refinement verification — 11 September 2026

The art, interface, environment, spell effects and overhead health-bar refinement was built and packaged with Unreal Engine 5.8.2, Win64 Development. This report describes the tested revision; earlier milestone reports remain historical.

| Check | Result |
| --- | --- |
| Editor C++ build | Passed |
| Import of 14 original whole PNGs and translucent animation material | Passed, no import errors or warnings |
| Native `ProjectRogue` automation suite | 30 passed, 0 failed |
| Rendered editor, 1600×900, 135% text | 159 passed, 0 failed; 58 fresh captures |
| Rendered editor, 1920×1080, 100% text | 159 passed, 0 failed; 58 fresh captures |
| Packaged game, 2560×1440, 135% text | 158 passed, 0 failed; 58 fresh captures |
| BuildCookRun package | Passed, exit code 0 |
| Current and previous ordinary player saves | Byte-for-byte unchanged through build and validation |

The rendered check totals differ by one because the editor and packaged executable encounter different existing settings files. Both verify their applicable player files and the source project's ordinary saves.

## Behavior checked

- Entire gift card bodies and corners resolve to the correct hitbox. A native click grants exactly one gift; repeated input cannot accept an unseen queued offer. All eight god themes, five rarities, pointer hover and independent keyboard focus are exercised.
- All three character trees expose the same sixty nodes through Fit Tree, retain legal purchases and keystone locks, and clip icons/hitboxes at the graph viewport. Subdivision buttons and the oversized navigation toolbar are absent. Normal and enlarged text are rendered.
- Fifteen ordinary item bases and six named weapons have distinct stable artwork regions. Each class has four weapon illustrations. Equipment filtering, item identity, affixes, currency and salvage protection remain intact.
- Ambient fire and portal frame indices advance, stop during pause and remain bounded through travel, rebasing and return to the sanctuary. Trial boundary markers are imported candles. Measured atlas regions keep flames and props separate without modifying original images.
- All fifty-two powers have mapped school animations. The eight school sheets are loaded; two-frame galleries show playback. Pool capacity, expiry, offscreen culling, pause, settings refresh, rebase and run cleanup are checked. Native tests confirm cosmetic playback does not apply damage or change cooldowns. Hostile warning coverage remains independent of optional effects.
- Red enemy and green player bars show actual damage. Temporary ally green bars use the lower of health fraction and remaining-duration fraction. In the packaged scene the ally bar decreases from 88.60% to 45.99% as time passes, then to 15% after native damage. Screenshots show all three bars above their characters.

Visual inspection prompted a final correction to long Hades card descriptions, navigation label sizing and the sanctuary's surrounding stone floor. The final enlarged-text captures keep text clear of decorative lower borders. Original artwork is imported whole; [asset provenance](../ArtSource/Refinement/provenance.json) records built-in image-generation prompts, source paths and workspace copies.

## Performance and limits

The packaged synthetic crowd run used an RTX 3090 and i9-10850K at 2560×1440 with VSync disabled. It reached 164 enemies and the bounded 160-sprite effects pool. Across 2,294 measured frames, mean frame time was 8.720 ms (114.68 mean FPS), and the 95th percentile was 8.334 ms. Occasional longer frames can put the mean above the 95th percentile. This is one local presentation stress sample, not a guaranteed minimum frame rate.

Fixtures use transient profiles, test-funded legal talent purchases, forced gift rarities and cosmetic galleries. Crowd tests replenish enemies and player health. They verify presentation and system behavior; they are not human balance testing. The two final editor runs overlapped, so their performance numbers are not used as a baseline. The packaged performance run was isolated from those runs.

## Evidence

- [Native report](../Saved/Validation/RefinementNativeFinal/index.json)
- [Editor 1600 / 135% report](../Saved/Validation/Refinement/Editor1600Text135Final/Report.json)
- [Editor 1920 / 100% report](../Saved/Validation/Refinement/Editor1920Text100/Report.json)
- [Packaged 2560 / 135% report and capture list](../Packaged/Windows/ProjectRogue/Saved/Validation/Refinement/Packaged2560Text135/Report.json)
- [Build log](../Saved/Logs/Build-Refinement.log), [import log](../Saved/Logs/Import-Refinement.log), [package log](../Saved/Logs/Package-Refinement.log)
- [Pre-work save hashes](../Saved/Backups/BeforeRefinement/profile-hashes.json); backup files are in the adjacent `SaveGames` folder.

Packaged executable: `Packaged/Windows/ProjectRogue/Binaries/Win64/ProjectRogue.exe`.

SHA-256: `E881F5F6CC9D31F3E84A3F68C7730C997ADD5AF63D31440B4EA5CAE71E308146`.

Ordinary save SHA-256 values preserved through verification:

- `ProjectRogue_Profile_02.sav`: `68D0FD985CE751C5BAB6825DB8C193B68743F33068DD65DD2B968DB65DF30F43`
- `ProjectRogue_Profile_01.sav`: `B4B49A3CA96270FA625DF185ABCC5A4D37F694A97B34973A54A18ACAD41F2EFE`

After validation, the packaged game was opened interactively. The existing Hecate character was visibly present in the updated sanctuary with a green overhead bar. The game was left open for the player.

See [Refinement.md](Refinement.md) for the implementation scope and reproduction commands. Quoting the complete `-RogueRefinementScale=1.35` argument is necessary in PowerShell. Validation must always include `-unattended` to keep ordinary profiles and preferences isolated.
