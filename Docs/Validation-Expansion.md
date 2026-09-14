# Project Rogue verification

Recorded for `B:\Rogue\ProjectRogue` on Windows with Unreal Engine **5.8.2**, on 10 September 2026 locally (11 September UTC for the final checks). This record covers the sanctuary, weapons/progression expansion and streamed world.

## Final expansion verification

| Check | Recorded status |
| --- | --- |
| Editor target | Build succeeded; `Saved/Logs/Build-ExpansionFinal.log` |
| Native automation | 11 passed, 0 failed, 0 warnings |
| Rendered editor-hosted smoke | 44 passed checks, 0 failures |
| World streaming test | 100 chunk changes; at most 540 active/registered terrain pieces |
| Windows Development package | BuildCookRun succeeded; cook had 0 errors and 0 warnings |
| Packaged smoke | 44 passed checks, 0 failures; executable exited 0 |
| Visual review | Final elite sprites/textured paths; inventory, talents, settings and pause at 135% interface scale |
| Ordinary settings persistence | Zoom and interface size survived a packaged-game restart in an isolated user directory |
| Ordinary profile migration | Copied and original v1 profiles loaded successfully; 14 items, 74 obols, original spear retained |

The native report at `Saved/Validation/AutomationExpansion/index.json`, created **2026-09-11 00:18:28 UTC**, records **11 successes, 0 failures and 0 warnings**:

- `ProjectRogue.Combat.RunChoicesRewardsAndReset`
- `ProjectRogue.Combat.SweptProjectileCollision`
- `ProjectRogue.Combat.WeaponsEnemyWarningsAndTalents`
- `ProjectRogue.Progression.LegacyMigrationAndBackup`
- `ProjectRogue.Progression.LootDistributionAndCompatibility`
- `ProjectRogue.Progression.OmittedSaveVersionCompatibility`
- `ProjectRogue.Progression.PersistenceAndDuplicateRewards`
- `ProjectRogue.Progression.StatStackingAndTalents`
- `ProjectRogue.Progression.WeaponBasesRespecAndSalvage`
- `ProjectRogue.World.SanctuaryInteractionsAndRunTransitions`
- `ProjectRogue.World.StreamingDeterminismBoundsAndRebasing`

The earlier fixture cleanup warnings were corrected and are absent from this final run.

Coverage includes swept collision, boon prerequisites, pause/run reset, weapon profiles, warned enemy attacks, special talent effects, 16,000 generated drops, all 15 bases and three weapons, affix compatibility, additive stat stacking, loadout comparisons, talent prerequisites, respec refund/fee, equipped-item salvage protection, save/reload and duplicate reward prevention. Migration tests cover version 1 preservation, backup verification, added starter weapons and one-time migration. Unsupported/corrupt saves and failed save retries are checked without using the real player profile.

The world tests cover a real authority world, sanctuary stations and run transitions; repeated travel through 100 chunk changes; bounded active chunks and owned geometry; deterministic geometry/collision on return; and rebasing with preserved logical location. The streaming test logged maximum active terrain pieces **540** and maximum registered meshes **540**, within its 25-chunk and 1,200-piece limits.

### Historical save compatibility regression

An ordinary launch with the existing player profile exposed a case absent from the original migration fixture: Unreal had omitted the Version property because it matched the old class default. Changing that default made an otherwise valid v1 save appear to have the new version. The original file was protected from overwriting throughout diagnosis.

`ProjectRogue.Progression.OmittedSaveVersionCompatibility` reproduces real historical serialization by temporarily restoring the v1 or interim-v2 class default while writing isolated fixtures, and verifies that their Version tag is actually absent. It checks strict schema detection, exact legacy backup bytes, explicit version tags on new saves, and interim-v2 loading without recreating salvaged starter weapons. Malformed explicit v2, unsupported future versions and invalid unversioned legacy contents remain rejected without overwriting their source.

The regression also read the approved original-profile backup without modifying it and migrated a copy in a unique temporary test slot. It preserved **12 existing items and 74 obols**, adding only the two new starter weapons for **14 total items**, and preserved equipped IDs. The original backup remained byte-for-byte unchanged. This regression passed in the final native report listed above.

The rebuilt packaged game then loaded a copy of the actual old save through an ordinary session. Its interface showed **14 items and 74 obols**, with the original weathered spear retained. A subsequent ordinary launch also migrated the player's original profile successfully, without a profile-load error. `ProjectRogue_Profile_01_v1_backup.sav` had the original SHA-256 hash `7C0EB5DBFCA7FA62E5B8B2720C1AFEE2667C2C5FA1DA00DF36552F9DEBF4E045`. The active profile is now version 2; the backup preserves the pre-migration file exactly.

## Rendered expansion smoke

`Saved/Validation/SmokeReport.txt`, written **2026-09-11 00:08:19 UTC**, contains **44 PASS entries and 0 failures**. Both viewport and render target were **1600 × 900**. Screenshots are written beside the report.

The driver checks safe sanctuary arrival, the closer default camera, three starter weapons, movement, damage, stamina dodge, experience choices, pause/resume, every regular/elite enemy kind, automatic kills and gear collection. It forces boss arrival and victory, checks rewards and duplicate end-run handling, returns to the sanctuary, equips gear, buys a talent, resets temporary progress and triggers defeat. Expansion checks equip bow/staff and inspect their profiles; travel far enough to check the 25-chunk bound and rebasing/logical position; adjust zoom; reject equipped-staff salvage; and return from menus to walking.

Hardware was an **Intel Core i9-10850K** and **NVIDIA RTX 3090**. The uncapped editor-hosted sample covered **3,899 frames** with **144–180 enemies**:

| Measurement | Recorded result |
| --- | ---: |
| Mean frame time | 4.556 ms |
| Mean frame rate | 219.5 FPS |
| 95th percentile frame time | 6.340 ms |

These are synthetic workload measurements: automated movement, replenished health, forced boon coverage and an accelerated boss transition. Packaging also ran concurrently with this sample. These figures establish the checked paths under that workload; they do not validate a naturally played 15-minute victory, final balance, clean-machine performance or performance on other hardware.

## Visual review

The final dedicated Minotaur and Oracle sprites and textured paths were inspected in rendered gameplay; the elite artwork no longer sampled neighboring atlas cells. Inventory, talents, viewing settings and pause were rendered at the maximum **135% interface scale** and reviewed for fit. These visual checks supplement automated behavior checks.

## Windows expansion package

The final Windows Development `BuildCookRun`, including the save-compatibility fix, completed successfully with exit **0** at approximately **2026-09-11 00:17:15 UTC**, in **53.59 seconds**. Cooking reported **0 errors and 0 warnings**. The launcher is `Packaged/Windows/ProjectRogue.exe`; `Play.bat` opens it. Keep the complete `Windows` folder together.

The player's existing packaged profile was preserved byte-for-byte during packaging. Its pre-package backup is under `Saved/Backups/BeforeExpansionPackage/SaveGames`; this backup is distinct from the version 1 migration backup.

The final packaged executable completed **44 smoke checks with 0 failures**, wrote its report at approximately **2026-09-11 00:19:57 UTC**, and requested exit status **0**. Its log is `Saved/Logs/PackagedExpansionSmoke.log`; its report and screenshots are in `Packaged/Windows/ProjectRogue/Saved/Validation`. It covers the same expanded functional paths described for the editor-hosted smoke, including all enemy types, three weapons, run rewards/reset, long-distance streaming/rebasing, zoom and equipped-item salvage protection.

Both packaged viewport and render target were **1600 × 900**. On the same i9-10850K / RTX 3090, the sample covered **2,091 frames** with **135–180 enemies**:

| Measurement | Recorded result |
| --- | ---: |
| Mean frame time | 8.420 ms |
| Mean frame rate | 118.8 FPS |
| 95th percentile frame time | 9.091 ms |

These are synthetic packaged-play measurements, subject to the same automated movement, replenished health and forced progression limitations. A separate interactive game also ran concurrently. This is a separate sample from editor-hosted play and does not establish final balance or a stable performance target.

## Ordinary preference save/reload

An ordinary packaged session was launched with the isolated directory `-UserDir=B:/Rogue/ProjectRogue/Saved/InteractiveValidation`, without the smoke driver or unattended mode. Through the real settings interface, camera width changed from **1,030 to 960** (displayed zoom **1.88×**) and interface size from **100% to 105%**. The executable was closed and restarted; opening settings with **O** showed both preferences retained.

The corresponding file is `Saved/InteractiveValidation/Saved/Config/Windows/GameUserSettings.ini`, with `CameraWidth=960` and `InterfaceScale=1.04999995` under `ProjectRogue.ViewingPreferences`. This exercises ordinary preference persistence without touching the player's normal settings. At the end of this isolated preference check, the original character profile and pre-package backup still had identical SHA-256 hashes. The later ordinary migration intentionally wrote the version 2 profile while preserving the original bytes in its migration backup, as recorded above.

## Earlier build evidence

The first implementation's native report, `Saved/Validation/Automation/index.json` at **2026-09-10 23:19:28 UTC**, recorded five passes with no warnings. An ordinary interactive session also verified equipment/talent navigation, starting and dodging, a naturally reached boon choice and defeat, retaining earned obols, and ending a run from pause. Those observations predate the walkable sanctuary and expanded inventory/settings interfaces.

Windows Development packaging for that earlier implementation completed with Unreal AutomationTool exit **0** at approximately **23:24 UTC**. Its packaged smoke completed **24 checks, 0 failures** at **23:25 UTC**. The historical log is `Saved/Logs/PackagedSmoke.log`; the reusable packaged report path is overwritten by new runs. The expansion results above supersede this earlier build evidence.

## Reproduction

Close Unreal before compiling. Run in PowerShell, adjusting the installation path if needed:

```powershell
$RogueEngine = 'B:\Unreal Engine\UE_5.8'
$RogueProject = 'B:\Rogue\ProjectRogue\ProjectRogue.uproject'
& "$RogueEngine\Engine\Build\BatchFiles\Build.bat" ProjectRogueEditor Win64 Development "-Project=$RogueProject" -WaitMutex -NoHotReloadFromIDE
& "$RogueEngine\Engine\Build\BatchFiles\Build.bat" ProjectRogue Win64 Development "-Project=$RogueProject" -WaitMutex -NoHotReloadFromIDE
```

Run all native tests, including the two world tests, and write a fresh report without replacing the recorded expansion checkpoint:

```powershell
& "$RogueEngine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $RogueProject -unattended -NullRHI -nosound '-ExecCmds=Automation RunTests ProjectRogue' '-TestExit=Automation Test Queue Empty' '-ReportExportPath=B:\Rogue\ProjectRogue\Saved\Validation\AutomationLatest' -stdout -FullStdOutLogOutput
```

Run the rendered smoke driver. It writes its report and screenshots, then exits:

```powershell
& "$RogueEngine\Engine\Binaries\Win64\UnrealEditor.exe" $RogueProject /Game/Maps/ShoresOfStyx -game -RogueSmoke -windowed -ResX=1600 -ResY=900 -ForceRes -NoSplash '-ExecCmds=r.VSync 0,t.MaxFPS 0'
```

For an ordinary interactive session, omit `-RogueSmoke`. Walk to the north gate and press **E**, then **Enter** to embark. **I/T/O** open equipment/talents/settings in the sanctuary; **Escape/Tab** closes panels. **WASD** moves, **Space** dodges during combat, **1/2/3** selects a boon and **Escape** pauses. **Mouse wheel/+/-** adjusts zoom; **F8** saves a UI screenshot under `Saved/Screenshots`.

Automation, smoke, commandlet and unattended sessions bypass normal character and viewing-preference persistence. Save tests explicitly create unique temporary slots. Ordinary sessions use the real local profile. Do not use a player's profile as an automation fixture.

Rebuild the Windows Development package after changing gameplay or content:

```powershell
& "$RogueEngine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$RogueProject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive '-archivedirectory=B:\Rogue\ProjectRogue\Packaged' -utf8output -unattended -nocompileeditor
```

Then test the newly packaged executable itself:

```powershell
& 'B:\Rogue\ProjectRogue\Packaged\Windows\ProjectRogue\Binaries\Win64\ProjectRogue.exe' -RogueSmoke -unattended -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -nosplash -NoVSync '-abslog=B:\Rogue\ProjectRogue\Saved\Logs\PackagedExpansionSmoke.log'
```

After subsequent gameplay or art changes, rerun both packaging and the packaged smoke check. Keep the complete `Packaged/Windows` folder together when distributing it.
