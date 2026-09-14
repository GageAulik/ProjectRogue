# Summon attack crash fix — September 12, 2026

Version: `0.11.1-echoes`.

## Evidence and correction

The reported crash is `UECC-Windows-77355221483D0345DB46DCAE9C03FCD7_0000`, at 17:52 UTC. Its recorded stack enters `ARogueSummon::ReleaseAttack()` through `Tick()`, with an access violation reading address `0x1f0`. The new contact-effect code unconditionally called `Enemy->GetActorLocation()` after resolving a weak target. Only archers validated that target; melee summons could finish a committed windup after it had disappeared.

Melee release now starts with no contact position and derives feedback from the first enemy actually damaged by the committed cone. The hit position is captured before damage callbacks, and post-hit feedback validates the victim. A missing original target does not cancel a valid swing against other enemies within reach. Archer target checks, attack timing, damage, ranges, summon limits and saved identifiers are unchanged.

## Verification

- Development Editor compile succeeded: `Saved/Logs/Build-SummonCrashFix-01.log`.
- Full native suite: **79 passed, zero failures or warnings**. Report: `Saved/Validation/SummonCrashFix-Native-01/index.json`.
- New regression `ProjectRogue.Combat.SummonReleaseSurvivesTargetDeathAndPoolReuse` exercises real attack windups, lethal bite/death/reward callbacks, corpse cleanup invalidating a second wolf's target, a valid secondary victim, retained impact position, warrior/captain/ghost attacks, explicit target clearing, archer cancellation and pooled actor reuse. It uses a transient profile.
- The player's restarted game was observed in the sanctuary and closed normally before compilation. Save checks compare against `Saved/BeforeSummonCrashFixSaveHashes.json`; the current profile hash is `95690AAF922CD058E876917B5AE36990F05C6B4D7693BBA75F218AEE6D147433`.

This fixes the recorded target-lifetime crash. The automated regression is a controlled reproduction, not a claim that every possible future crash has been eliminated.
