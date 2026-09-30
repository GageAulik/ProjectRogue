# 0.18.2 — Character menu hotfix

- All four character cards now correctly show **1 Dodge Charge**.
- The displayed capacity comes from the same hero definition used by gameplay.

This fixes the stale menu text. Dodge capacity, recharge, balance, equipment and
saved progression are unchanged from 0.18.1.

## Verification

The Windows Shipping build succeeded. The existing Crossroads visual review was
restricted to the Characters screen, using a disposable profile: 47 checks
passed, with no failures. Captures cover 1600×900 and 1920×1080 at normal text
size, plus 1920×1080 at 120% text size. All four corrected labels were visually
reviewed at normal and enlarged text size. No combat behavior changed, so this
hotfix did not repeat the full combat or performance suites.

Evidence: `Saved/Validation/DodgeCard/DodgeCardShip01User/Saved/Validation/Crossroads/DodgeCardShip01/Report.json`.
The check exits automatically and never loads or writes the player's profile.
