# Normal-rule simulation

Launch the compiled game with `-RogueBalance -unattended -benchmark -fps=60 -nullrhi` and without `-RogueSmoke`. The opt-in `URogueBalanceSubsystem` supports game worlds only and refuses to activate without unattended mode.

UE 5.8 `LaunchEngineLoop.cpp` reads `-FPS` into the fixed delta and `-BENCHMARK` into benchmark mode. `UnrealEngine.cpp` uses benchmark mode as its fixed-step condition. Every game tick therefore represents 1/60 second while the process can run faster than wall-clock time. This is engine simulation, not skipped encounter time.

The driver copies the actual fresh starter inventory into a new transient progression object for each spear, bow, and staff attempt. The subsystem is deliberately not initialized, leaving its save slot empty; unattended initialization also prevents the game's original progression subsystem from loading a personal save. Each baseline has zero talents and zero currency, and awards are isolated between baselines.

The bot steers through ordinary movement input, avoids nearby bodies and telegraphs, uses stamina-limited dodge, and approaches XP, hearts, magnets, and dropped equipment. It selects only the actual boons offered at earned levels. It does not override health, damage, stats, enemy populations, elapsed run time, or the 900-second Warden threshold. Player-controller ticking is disabled only in the unattended bot world so keyboard polling cannot replace the bot's movement input.

If all three starter attempts end before the Warden appears, a fourth staff attempt uses only the equipment and currency legitimately earned across those attempts, buying available talents through the normal sanctuary methods. Its scenario is explicitly labeled `earned_after_three_starter_runs` in the report. A boss encounter gets up to ten further minutes before a timeout result.

Each attempt writes `Saved/Validation/Balance/<attempt>-<weapon>.json`; the combined `Report.json` includes outcome, elapsed game/wall time, level, kills, recovered gear, currency, dodges, chosen boon count, largest crowd, minimum health, sampled health lost, Warden encounter timing and minimum boss health, and largest simulation delta. Sampled health lost is a lower bound when damage and healing coincide in one frame. These reports are unattended simulations and do not claim human playtesting or prove general balance from one attempt per weapon.
