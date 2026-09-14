# Project Rogue — Ascension verification

Recorded 11 September 2026 in `B:/Rogue/ProjectRogue`, Windows 11, Unreal Engine 5.8.2. This milestone introduces three dedicated weapon families, 180 permanent talents, 52 divine powers with independent rank and rarity, maintained allied armies, ordinary bow chaining and an illustrated interface.

This record separates native regression tests, synthetic rendered feature checks, normal-rule bot attempts and an ordinary launch/save-reload check. It makes no human gameplay or balance-playtest claim.

## Final results

| Check | Result | Evidence |
| --- | --- | --- |
| Final editor build | Succeeded | `Saved/Logs/Build-AscensionFinal.log` |
| Native automation | **26 passed, 0 failed, 0 warnings** | `Saved/Validation/AscensionNativeFinal/index.json` |
| Editor rendered, 1600 × 900 / 100% text | **94 passed, 0 failed**; 31 captures | `Saved/Validation/Ascension/Editor1600/Report.json` |
| Editor rendered, 1920 × 1080 / 100% text | **94 passed, 0 failed**; 31 captures | `Saved/Validation/Ascension/Editor1920LargeText/Report.json` |
| Editor rendered, 1920 × 1080 / 135% text | **94 passed, 0 failed**; 31 captures | `Saved/Validation/Ascension/Editor1920Text135/Report.json` |
| Windows Development package | **Succeeded, exit 0; cook 0 errors / 0 warnings** | `Saved/Logs/Package-Ascension.log` |
| Packaged rendered, 2560 × 1440 / 135% text | **94 passed, 0 failed**; 31 captures | `Packaged/Windows/ProjectRogue/Saved/Validation/Ascension/Packaged1440Text135/Report.json` |
| Normal-rule combat | Four completed starter attempts: three victories and one boss timeout | `Saved/Validation/AscensionBalance` |
| Save isolation | All completed rendered reports preserve existing player bytes and create no ordinary profile | Checks in each rendered report |
| Ordinary packaged launch and restart | Fresh profile created only through ordinary character selection; Atalanta and her Common bow loadout persisted | Native UI inspection and profile hashes below |

Native automation completed at **06:29:00 UTC**. The 1600 render completed at **06:27:28.528 UTC**, and the 1920 render at **06:31:55.921 UTC**. The second folder name includes `LargeText`, but its actual launch argument split `1.35` into `1 .35`; its JSON correctly records **1.00**. It is not evidence for 135% text.

The corrected **1920 × 1080 / 135%** run completed at **06:36:52.486 UTC**, with JSON confirming both dimensions and the 1.35 interface scale. Windows packaging completed around **06:35:53 UTC**, with BuildCookRun taking 75.64 seconds. Only talent-tree presentation and the capture driver changed after the final native suite; the final editor build and corrected rendered run include those changes.

The final **packaged 2560 × 1440 / 135%** run completed at **06:39:09.956 UTC**, with all 94 checks passing and both viewport and render target matching the requested dimensions.

The old [relics checkpoint](Validation-Relics.md) is preserved byte-for-byte from the previous `Validation.md`. Its test counts, migration behavior and balance measurements are historical.

## Native coverage

The 26 tests comprise two audio, six combat, two divinity, nine progression and seven world tests. Coverage includes:

- Three connected 60-node trees, unique stable identities, character ownership, prerequisites and mutually exclusive route keystones; 30-node and two-keystone allocation limits; paid-cost respec and character isolation.
- Dedicated spear, staff and bow equipment families; named weapons; 19 affix types including chain and summon modifiers; deterministic stat aggregation and 16,000 generated-item rolls with rarity and compatibility checks.
- Version 5 persistence, duplicate reward receipts, unsupported or corrupt data rejection, invalid character/family/tree/transaction data and rollback when saving fails. Forge tests cover exact payment, increasing prices, one permanent modifier slot, pending-choice reload, keep/accept decisions and exactly-once confirmation. Equipped, favorite and locked items remain protected from salvage.
- Swept projectile collision, animation release and measured frame geometry, Hecate's blink/hex, Atalanta chains, conditional class keystones, named weapon effects and enemy warnings.
- Divine choice eligibility, separate rank/rarity progression, live power damage, army composition/replacement/capacity, upgrades to active allies, pause behavior and cleanup after a run.
- XP conservation, hearts and magnets, authored trial costs/rewards, missing guardians, abandonment, world rebasing and sanctuary transitions. One hundred stream jumps reached at most **25 terrain chunks** and **777 active/registered terrain pieces**.

A deterministic drop fixture observed **108 gear drops, 45 hearts and 5 magnets in 10,000 regular kills**, plus 49 gear drops in 100 elite kills. These are fixture outcomes, not a player-facing promise for every sample.

The initial native failures were resolved before the final export. They included test-fixture timing/target assumptions and a floating-point comparison of 432.00003 versus 432. The final report is authoritative; the earlier `AscensionNative` export is superseded.

## Rendered feature checks

The opt-in `-RogueAscension -unattended` driver creates an explicitly transient progression profile. It grants test currency, legally purchases prerequisite paths, equips legal starter families, injects powers for deterministic coverage, restores health during crowd stress and advances the boss deadline. Those interventions make this a functional/visual check, not normal-rule balance evidence.

The 94 checks and 31 images cover all three character selections and talent trees; two learned keystones per test character; a Common bow completing real chain jumps; all five blessing rarities; rank and quality upgrades; live skeleton warriors, ghosts, archers and a captain; Hades details; world interactions; Warden completion; favorite-item crafting; exactly-once reward and forge resolution; and save isolation.

Tab overview is exercised over active combat, an existing pause, a pending boon choice and a pending world interaction. Closing it restores the original state and offer. Run time, player position and allied positions remain frozen while inspected. In-run talent inspection cannot spend permanent points.

Reviewed 1600-pixel captures show complete long Hades card descriptions, readable current army statistics, focused keystone details and contained forge options. The corrected 1920 / 135% run also shows all 60 nodes fitting together at 18% graph zoom while the selected-node detail remains readable, and the longest Hades cards fit above their accept buttons. Graph labels simplify at overview scale; focus restores readable node labels.

The initial whole-tree screenshots retained the automatic 95% root focus because character selection was still unset when the driver requested Fit. Selecting a valid root first and allowing the graph's full fit range corrected the captures. The final packaged 1440p captures also verify the complete tree and contained 135% Hades cards.

## Synthetic workload limits

Hardware reported by the run: Intel Core i9-10850K, NVIDIA RTX 3090, 64 GB RAM. Viewport and render target dimensions match in all completed reports.

| Synthetic rendered sample | Frames | Enemies | Peak summons | Peak projectiles | Mean frame | p95 frame |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Editor 1600 × 900 | 6,440 | 162–180 | 24 | 30 | 5.260 ms | 7.585 ms |
| Editor 1920 × 1080 / 100% text | 5,292 | 158–180 | 24 | 26 | 6.380 ms | 8.335 ms |
| Editor 1920 × 1080 / 135% text | 6,306 | 166–180 | 24 | 25 | 5.356 ms | 7.544 ms |
| Packaged 2560 × 1440 / 135% text | 3,889 | 167–180 | 24 | 25 | 8.693 ms | 9.570 ms |

The three editor samples observed up to five completed primary-projectile chain jumps; the packaged sample observed six. The driver checks bounded projectile/summon counts and verifies that armies survive world rebasing. Other validation work overlapped portions of testing. These samples do not establish a stable frame-rate target, performance on other hardware or the cost of every possible power combination.

## Normal-rule bot method and results

`-RogueBalance` uses fixed seed **131071** and a **1/60-second simulation step**, with real damage, healing, stamina, loot, boon choices and the normal **900-second Warden deadline**. It does not grant health, currency, equipment or powers, modify combat statistics, shorten the deadline or force boss damage. Baseline attempts begin with **zero purchased talents** and the legal Common starter for the chosen character: Hoplite spear, Hecate staff or Atalanta bow.

Hoplite and Atalanta each receive one baseline attempt. Hecate receives two fresh baseline attempts with different boon priorities: skeleton army and ghost army. These labels describe selection priorities, not exclusive loadouts; other naturally offered powers can also be selected. If a character's baseline attempt(s) never reach the Warden, one retry may equip only their earned drops and spend only their earned obols through normal sanctuary APIs. Reaching the boss deadline ends the retry requirement even if the character later dies. A ten-minute limit after the ordinary boss deadline produces an honest timeout outcome.

| Character / priority | Starter | Outcome | Run seconds | Level | Kills | Gear collected | Obols awarded | First priority power | First Legendary power |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Hecate / skeleton army | Staff | Victory | 933.216 | 59 | 3,761 | 48 | 913 | 87.24 s | None |
| Hecate / ghost army | Staff | Victory | 911.072 | 56 | 3,708 | 48 | 900 | 23.62 s | 586.87 s |
| Atalanta / chaining archer | Bow | Victory | 969.857 | 37 | 1,629 | 12 | 462 | 166.39 s | None |
| Fallen Hoplite / spear warrior | Spear | Boss timeout | 1,500.016 | 33 | 1,300 | 10 | 357 | 996.35 s | None |

All four attempts first observed the Warden at **900.008 seconds**, so none triggered an earned retry. Hecate's skeleton-priority attempt reached 11 concurrent allies, with separate observed peaks of eight skeletons and eleven ghosts; these peaks need not occur together. Her ghost-priority attempt peaked at nine allies, including separate peaks of five skeletons and four ghosts. Atalanta reached six allied ghosts from naturally chosen powers. Only the ghost-priority attempt selected a Legendary divine power; `first_legendary_seconds = -1` means none was selected and does not count loot rarity.

Minimum sampled health was **66.685 / 55.919** for Hecate's two attempts, **8.476** for Atalanta and **77.543** for Hoplite. Hoplite survived ten minutes after the deadline but did not finish the boss; the minimum observed Warden health was **4,568.732**. His first-priority power arrived only at 996.35 seconds. That timeout and the different completion times merit further playtesting; the evidence does not justify claiming equally strong starter builds.

Observed health loss is a lower bound because damage and healing may occur between samples. A single fixed seed and one movement policy establish executable full-run paths, not fair class balance, reliable win rates or human difficulty. Older relics runs used different talent, weapon and power rules and are not a controlled comparison. Final balance exports completed by **06:32:57.735 UTC**.

## Fresh save boundary

This milestone intentionally starts a fresh **version 5** account in **`ProjectRogue_Profile_02`**. All three characters are immediately available. Their equipment, stable-ID talent purchases and paid investments remain separate, with shared account currency and run-reward receipts. The ordinary runtime does **not** load or migrate the old `ProjectRogue_Profile_01`; that file remains available as historical data.

Native save tests use unique isolated slots. Unattended rendered and balance sessions bypass ordinary profile/preferences persistence. The rendered driver reads existing profile bytes only to compare them at completion; all completed reports confirm that the old packaged profile is byte-identical and neither an editor nor packaged Profile_02 was created. A malformed or unsupported file in the new slot blocks replacement rather than silently resetting it.

The packaged rendered report confirms that its existing Profile_01 remained byte-identical and no Profile_02 was written during the automated test. The ordinary visible launch afterward began as Fallen Hoplite with **0 obols and two Common spears**. Selecting Atalanta through the native Characters menu created the new **9,200-byte Profile_02 at 06:41:49.819 UTC**. No currency, talents or gear were granted.

After closing normally with Alt+F4 and restarting, the native UI showed Atalanta's sprite/header, **0 obols**, an equipped **Arcadian Hunting Bow** and **two Common bows**. Profile_02's bytes were identical across that restart. The game was left open for the user. This verifies ordinary character/loadout persistence; it is not a human combat playtest. Automated drivers did not create or write this player profile.

The packaged files were independently read and hashed after the restart:

| File under `Packaged/Windows/ProjectRogue/Saved/SaveGames` | Bytes | SHA-256 |
| --- | ---: | --- |
| Historical `ProjectRogue_Profile_01.sav` | 149,964 | `B4B49A3CA96270FA625DF185ABCC5A4D37F694A97B34973A54A18ACAD41F2EFE` |
| Fresh `ProjectRogue_Profile_02.sav` | 9,200 | `19738FD694A0DE3B53242378A5B44E78F7D5948AA53D23177EC21CDF3BBF09A1` |

The historical profile hash still matches the pre-validation value, and its last-write timestamp remains **05:40:49.488 UTC**. The old save was not migrated or modified. Save regressions used isolated copies and slots; the only new ordinary profile write came from the explicit native character-selection check.

## Reproduction and evidence paths

`Play.bat` targets the newly built `Packaged/Windows/ProjectRogue.exe`; distribution requires the complete Windows folder. The build is a Windows Development package.

Use `B:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe` with the project and `-ExecCmds="Automation RunTests ProjectRogue" -TestExit="Automation Test Queue Empty" -ReportExportPath=<isolated report folder> -unattended -NullRHI` for native automation.

The rendered game driver accepts `-RogueAscension -unattended -windowed -ForceRes -ResX=2560 -ResY=1440 '-RogueAscensionScale=1.35' -RogueAscensionLabel=Packaged1440Text135`. Quote the entire scale argument. It runs approximately 142 seconds and writes `Saved/Validation/Ascension/<label>/Report.json` plus numbered PNGs under that executable's Saved directory. Keep `-RogueSmoke` absent; that older driver belongs to a historical checkpoint.

Normal-rule reproduction uses `-RogueBalance -RogueBalanceCharacter=FallenHoplite` (or `Hecate` / `Atalanta`) with `-unattended -benchmark -fps=60 -NullRHI`. Per-attempt and final JSON reports are written to `Saved/Validation/AscensionBalance/<character>`. Omit validation flags for ordinary play.

Earlier checkpoints: [Expansion](Validation-Expansion.md), [Living World](Validation-LivingWorld.md), [Relics](Validation-Relics.md) and [Relics balance](Validation-RelicsBalance.md).
