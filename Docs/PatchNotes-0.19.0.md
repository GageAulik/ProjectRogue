# 0.19.0 — Scarcity

Equipment is much rarer, and damage is harder to recover from. The new Ambrosial
Spring offers a reason to explore, while sixteen named items add conditional
build options without granting free powers or restoring Life.

## Loot and artwork

- Random gear rates reduced by 85%, with additional compensation for increased
  enemy-spawn difficulty. Fixed Warden and disclosed costly exploration rewards
  remain. The four designated timed champions continue to drop Power Scrolls.
- Ground equipment, halos and named-item badges are half their former size.
  Pickup range, inventory icon size and other collectible sizes are unchanged.
- Sixteen original item icons use the same 32-pixel presentation as the existing
  helm icons, including their ground drops. The art guide now requires same-size
  comparisons, complete padded silhouettes and actual gameplay review.

## Healing and survival

- Removed healing from all run level-ups, bonus levels and exhausted choice pools.
- Increasing Maximum Life no longer restores the added amount as current Life.
- Hearts appear less often but retain their existing 15%-Maximum-Life restoration
  and heart-specific talent modifiers.
- Other healing is small and decimal-based, generally 0.1–0.5 Life, with limits
  that prevent large crowds, rapid attacks or cooldown stacking from multiplying
  recovery. Full source values are in [the healing table](ScarcityHealing.md).
- Life displays support decimals. Playtest reports now show actual Life restored
  by each source; overhealing and initial Life are excluded.
- Starting Life remains full. Existing movement limits and one dodge charge remain.

## Ambrosial Spring

One spring is available from the start at a separate reachable map destination.
Follow its bowl marker and choose one gift for the remainder of the run:

- **A Lasting Drop:** +0.1 Life regeneration per second.
- **A Deeper Vessel:** +20 Maximum Life, with current Life unchanged.

Neither choice heals immediately. The gift can be claimed once, survives terrain
streaming and rebasing, pauses with gameplay, and resets for the next descent.
It uses no power slot and does not change the six Power Scroll opportunities.

## New named equipment

Each hero has two new Unique and two new Legendary items. Weapons retain their
normal family restrictions; accessories state their activation requirements.

| Hero | Unique items | Legendary items |
| --- | --- | --- |
| Fallen Hoplite | Gatebreaker: stronger spear damage to shields. Ashen Heel: slows wounded spear targets. | Last Rank: rewards bleeding targets at spear's reach. Oathplate: curses a target after losing Life. |
| Hecate | Threefold Wick: periodic staff burn. Mourning Thread: Decay against cursed targets. | Veil of Echoes: spreads weaker burns. Choirmaster's Seal: bounded summon echoes against cursed enemies. |
| Atalanta | Farshore String: slows distant arrow targets. Briar Knuckles: critical arrows branch against slowed targets. | Pursuer's Knot: acquired powers hit your quarry harder. Duskquiver Belt: a bounded post-dodge ricochet. |
| Keiana | Gravetide Fang: delayed third-attack sword cut. Huntscar: bounded retaliation after losing Life. | Moonpack Loop: wolf marks empower a sword hit. Red Wake: bleeding sword kills send delayed nearby strikes. |

See [all sixteen exact effects and cooldowns](ScarcityItems.md). These items do
not heal, add dodge charges, generate independent powers, or recursively trigger
other item effects. Expanding the catalog does not increase rarity chances.

Existing saved items, identities, forge choices, favorites, locks, loadouts and
character progression remain intact. This build's executed checks and limitations
are recorded in [ScarcityMilestone.md](ScarcityMilestone.md).
