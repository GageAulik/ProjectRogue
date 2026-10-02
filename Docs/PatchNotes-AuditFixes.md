# Audit fixes — 0.25.1 Refinement

- Fast bow, staff, thrown-spear and ordinary summon attacks retain each earned Echo. Later attacks no longer replace a repeat waiting to fire. Echoes keep their captured damage and cannot create further Echoes or secondary effects.
- Power Scrolls honor paid locks when revisited. Browsing or cancelling a scroll does not expire a reservation; choosing a Power advances its lifetime. Renewed locks retain their exact offer and rarity.
- Funeral Processions steer around Causeway gaps at normal frame rates while preserving their formation slots and the openings left by defeated enemies.
- Idle Mourning Idols far outside the player's view can leave the world so they do not eventually prevent ordinary reinforcements. This grants no kills, XP, coins or equipment. Nearby enemies, committed attacks and scheduled encounters retain their normal rules.
- Lightning networks reuse target searches during a cast and stop searching the crowd for endpoints they have already hit. Their damage, target ordering and chain limits are unchanged.
- Power Scroll lock messages correctly refer to the next Power Scroll. Artemis' Last Light now describes its delayed Echo and its actual damage bonus.

These changes are included in the 0.25.1 Refinement release source; they are not in the published 0.25.0 Causeway ZIP. Complete release notes are in `PatchNotes-0.25.1-refinement.md`. Validation is recorded in `Validation-AuditFixes-2026-10-01.md`.
