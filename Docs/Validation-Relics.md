# Project Rogue — relics, characters and encounters verification

Recorded 11 September 2026 in `B:/Rogue/ProjectRogue`, Windows 11, Unreal Engine 5.8.2. This checkpoint covers the compact Greek interface, Hecate, six named weapons, paid modifier crafting, authored map trials and sprite clipping fixes.

## Final results

| Check | Result | Evidence |
| --- | --- | --- |
| Editor build | Succeeded, exit 0 | `Saved/Logs/Build-RelicsFinal.log` |
| Native automation | 25 passed, 0 failed, 0 warnings | `Saved/Validation/AutomationRelicsFinal/index.json` |
| Editor rendered smoke | 66 passed, 0 failed | `Saved/Validation/SmokeReport.txt`; `Saved/Logs/SmokeRelicsFinal.log` |
| Windows Development package | Succeeded, exit 0; cook 0 errors / 0 warnings | `Saved/Logs/Package-RelicsFinal.log` |
| Packaged rendered smoke | 66 passed, 0 failed | `Packaged/Windows/ProjectRogue/Saved/Validation/SmokeReport.txt`; `Saved/Logs/PackagedRelicsSmoke.log` |
| Normal-rule combat | Seven completed bot attempts; two victories | `Saved/Validation/RelicsBalance` |
| Existing save | Packaged profile and pre-milestone backup are byte-identical | SHA-256 below |

The native report was created at **05:15:13 UTC**, the final editor smoke at **05:20:07 UTC**, and the packaged smoke at **05:21:23 UTC**. Read the exported reports, not only process exit codes.

## Native coverage

The 25 tests comprise two audio, five combat, eleven progression and seven world tests:

- Animation timing, attack release, measured frame bounds and foot anchors; Hecate's blink and hex pulse; all six named weapon powers; swept projectile collision, warnings and existing talent effects.
- Orange Unique and red Legendary generation and identities, affix compatibility, inventory ordering, favorite/lock/equipped salvage protection, separate character equipment/talents and shared currency.
- Forge payment, one permanently selected ordinary modifier slot, repeat price increases, eligible weighted roll ranges, distinct proposals, keep/accept decisions, pending transaction persistence, exactly-once resolution, save-failure rollback and rejection during a run. Identity, rarity and named powers remain immutable.
- Version 1/2/3 migration, historical omitted-version cases, duplicate reward prevention, corrupt/unsupported saves, exact backup bytes and preservation of existing item/talent identities and paid investment.
- Temple, survival, burial and relic-vault encounters: disclosed costs, nonlethal burial admission, real guardian objectives, enemy-budget waits, pause/choice gating, abandonment and unexpected guardian destruction. Rewards survive presentation unloading/rebasing and cannot pay twice. Same-frame final guardian/Warden deaths retain a completed trial reward.
- Existing XP, hearts, magnets, pickup-note polyphony, rare-drop distribution, sanctuary transitions and run reset. One hundred streaming jumps retained at most **25 chunks** and **777 active/registered terrain pieces**, within the 1,200-piece test limit.

The initial native pass exposed a splash-test target outside its intended radius; the fixture was corrected. Initial rendered testing also found a real forge selection gap after resolving an offer: the modifier was restored only when the next frame drew. Selection now initializes immediately from item data. Both final rendered reports verify repeated crafting and retaining the old roll.

## Rendered and visual checks

Both drivers use **1600 × 900** viewport and render target and produce fifty numbered captures. They cover sanctuary/combat, menus at normal and **135% interface scale**, larger pickups and 400 distant magnet shards, character selection, named inventory, forge options and paid decisions, a relic vault and reward, and unobstructed movement/casting/blink poses.

Reviewed complete original spear and named weapon icons, the Warden's full circular release, all four Hoplite spear movement frames, Hecate's movement/casting and two blink poses. Frame measurements preserve full artwork, stable foot anchors and isolation from neighboring poses. Inventory descriptions, forge ranges/prices and old/new choices remain contained and legible at 135%.

The packaged cold-start sanctuary has clean transparency. Black rectangles seen during the first editor shader warm-up were absent from subsequent editor frames and the cooked first-launch image. Pale square markers around trial grounds are intentional floor inlays.

All six tabs are reachable through real mouse controls. I/T/O open equipment/talents/settings; WASD/E reaches sanctuary stations; Escape/Tab closes menus. Character selection and detailed forging require mouse clicks; full keyboard-only menu focus navigation is not implemented.

## Workload and performance limits

The rendered smoke deliberately replenishes health, injects test equipment/currency, forces upgrades/boss coverage and kills encounter guardians to verify rewards. It is functional and visual evidence, not normal-run balance. The separate balance driver follows normal rules.

Hardware: Intel Core i9-10850K, NVIDIA RTX 3090, 64 GB RAM.

| Synthetic rendered sample | Frames | Enemies | Mean frame | p95 frame |
| --- | ---: | ---: | ---: | ---: |
| Editor hosted | 2,293 | 156–180 | 7.861 ms | 12.251 ms |
| Packaged | 2,084 | 147–180 | 8.631 ms | 11.113 ms |

Packaging and another validation process overlapped parts of these samples. These observations do not establish a stable performance target, a naturally played victory or performance on other hardware.

## Normal-rule runs

`-RogueBalance` uses a movement/boon-selection bot, fixed seed **131071**, a 1/60-second simulation step, real damage/healing/stamina and the normal 900-second Warden deadline. There are no health, damage, stat, run-time or duration overrides. Each character tries the three starter weapon types. If none reaches the Warden, a fourth attempt uses only the gear and currency those attempts earned.

| Character | Loadout | Outcome | Run seconds |
| --- | --- | --- | ---: |
| Fallen Hoplite | Starter spear | Defeat | 392.948 |
| Fallen Hoplite | Starter bow | Defeat | 443.053 |
| Fallen Hoplite | Starter staff | Defeat | 641.654 |
| Fallen Hoplite | Earned staff build | Victory | 945.797 |
| Hecate | Starter spear | Defeat | 419.858 |
| Hecate | Starter bow | Victory | 954.444 |
| Hecate | Starter staff | Defeat after Warden arrival | 918.920 |

Both characters reached the real boss deadline. These seven attempts establish functioning complete-run paths and useful tuning observations. One seed and one bot policy do not establish fair class/weapon balance, human difficulty, or all encounter strategies. See [the detailed balance record](Validation-RelicsBalance.md) and individual JSON reports.

## Save preservation

The actually played version 3 profile was backed up to `Saved/Backups/BeforeRelicsMilestone/ProjectRogue_Profile_01.sav`. That backup and `Packaged/Windows/ProjectRogue/Saved/SaveGames/ProjectRogue_Profile_01.sav` are each **102,119 bytes**, with SHA-256:

`CDABF6675A56ADCF16BDD4D8872AC61EC19843D4CD8AD836C9AACD77A9796105`

The native regression read the backup and migrated a copy in an isolated temporary slot to version 4. It retained **112 items, 39 obols and 1,015 paid talent investment**, item content, equipped references, character identities and rewarded-run IDs. It verified exact backup bytes. The original file was not a writable test fixture.

Automation, unattended, balance and smoke sessions bypass normal profile/preferences persistence; save tests use unique temporary slots. An ordinary launch will migrate the real v3 profile to v4 and create a byte-exact version-specific backup before rewriting. Failed or unsupported loads cannot silently replace the original. New character and pending crafting state persist per character with a shared obol bank.

## Launch and reproduction

`Play.bat` launches `Packaged/Windows/ProjectRogue.exe`. Keep the complete Windows folder together. This is a Windows Development package.

Use engine `B:/Unreal Engine/UE_5.8`; close editor instances before rebuilding its module. The build command and controls are also in [README](../README.md).

```powershell
$RogueEngine = 'B:/Unreal Engine/UE_5.8'
$RogueProject = 'B:/Rogue/ProjectRogue/ProjectRogue.uproject'
& "$RogueEngine/Engine/Build/BatchFiles/Build.bat" ProjectRogueEditor Win64 Development "-Project=$RogueProject" -WaitMutex -NoHotReloadFromIDE
& "$RogueEngine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $RogueProject '-ExecCmds=Automation RunTests ProjectRogue' '-TestExit=Automation Test Queue Empty' '-ReportExportPath=B:/Rogue/ProjectRogue/Saved/Validation/AutomationLatest' -unattended -NullRHI
& "$RogueEngine/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun "-project=$RogueProject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive '-archivedirectory=B:/Rogue/ProjectRogue/Packaged' -utf8output -unattended -nocompileeditor
& 'B:/Rogue/ProjectRogue/Packaged/Windows/ProjectRogue/Binaries/Win64/ProjectRogue.exe' -RogueSmoke -unattended -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -NoVSync
```

For normal-rule bot reports, launch the editor-hosted game with `-RogueBalance -RogueBalanceCharacter=FallenHoplite` or `Hecate`, plus `-unattended -benchmark -fps=60 -NullRHI`. Omit validation flags for ordinary play. Rendered smoke takes about four minutes and exits after writing its report/captures.

Prior checkpoints remain in [Validation-Expansion.md](Validation-Expansion.md) and [Validation-LivingWorld.md](Validation-LivingWorld.md). Their earlier measurements and save versions are historical.

