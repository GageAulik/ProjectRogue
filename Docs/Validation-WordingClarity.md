# Wording clarity pass — September 12, 2026

Talents, equipment and divine gifts now use shorter descriptions and a shared vocabulary. The 240 talent nodes retain their effects and prerequisites; ordinary stat bonuses use the same formatter as the 20 equipment modifiers. All 61 divine power summaries were reviewed against their effects. Values, triggers, drawbacks, meaningful caps and damage types remain visible. Keiana's display name and stable saved identities are preserved.

`PlayerFacingLanguage.md` defines the naming and wording conventions. `B:/Rogue/AGENTS.md` instructs future work to read it before changing player-facing copy. The guide covers basic attacks, power cooldowns, dodge recharge, summon limits/lifetime, rank versus rarity, signed bonuses and requirements.

## Verification

- Final Development Editor compilation succeeded: `Saved/Logs/Build-WordingClarity-Ready.log`.
- Existing native suite: **65 passed, zero warnings or failures**. Report: `Saved/Validation/WordingClarity-Native-Ready/index.json`.
- Gear audit at 1600 × 900 and 135% text: **169 passed, zero failures**, 22 captures. Report: `Saved/Validation/GearAudit/Wording135-Final/Report.json`. Inspected ring comparisons and named weapon/forge tooltips.
- Full acquired-power and talent overview audit at 1920 × 1080 and 135% text: **627 passed, zero failures**, 77 captures. Report: `Saved/Validation/Wayfarer/Wording135/Report.json`. Inspected the longest Keiana keystone and Hades descriptions.
- Normal-size overview audit at 1600 × 900: **447 passed, zero failures**, 47 captures. Report: `Saved/Validation/Wayfarer/Wording100-Final/Report.json`. Includes the final basic attack range and summon lifetime labels. A subsequent small grammar cleanup changed count phrases to labels (for example, `Chain jumps +1`); the final gift-card captures show that cleanup.
- Final Silver Volley gift-card audit at 135% text: **127 passed, one screenshot timestamp failure**. Report: `Saved/Validation/Pan/Wording-Silver135/Report.json`. All acquisition/count and rendered-description checks passed. The six captures include melee/ranged offers, rank changes and a maximum-rank rarity upgrade.

The Silver Volley timestamp failure is the known whole-second precision mismatch in the audit's screenshot-age check, not a missing or stale image. The new output directory was created at `2026-09-12T15:14:06.0298178Z`; `01-Wolf-Unowned-Common.png` was created and written at `2026-09-12T15:14:06.9730014Z`, is 846,731 bytes, and was opened for visual inspection. Unreal's timestamp accessor truncates the fractional second before comparing it with the fractional audit start time. The report is preserved as written; it was not rerun to hide the failure.

The first gear audit exposed an outdated fixture: stopping after 27 distinct ordinary item bases no longer guaranteed the Signet of Valor required by the ring tests. The fixture now explicitly requires each tested base within the existing generation bound. Invalid item IDs can no longer pass by comparing equal to empty slots, and drag assertions require successful input routing. The corrected run passes without changing gameplay or inventory behavior.

The editor profile remained byte-for-byte unchanged through the automated checks: SHA-256 `ACF630D2E596F141C5E4E18AD08D1E6812E19FF4835CAAE8DEBABFF8F618711E`. These automated runs use isolated transient profiles; they are not claims of human playtesting. The existing friend ZIP was not repackaged in this wording pass.
