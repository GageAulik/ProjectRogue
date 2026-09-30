# Scarcity healing revision

September 18 follow-up: Demeter's Mercy is deliberately restored to a flat
20-Life shrine reward. This exception does not change repeatable recovery,
hearts, the Ambrosial Spring or the removal of level-up healing.

This revision removes routine recovery as a substitute for avoiding damage.
The user's final clarification preserves **heart restoration amounts**, while
level-up healing must not exist. Root tuning separately reduces heart frequency.

## Recovery removed

- Ordinary and bonus run levels no longer restore 6% Maximum Life after choices.
- Exhausted level-choice pools award their existing obol without the old +8 Life.
- Increasing Maximum Life through stats, powers, equipment or temporary bonuses
  leaves current Life unchanged. Losing capacity still clamps excess current Life.
- A new run continues to start at full Life; no saved identity or item is removed.

## Authored healing

| Source | Life restored | Healing interval / condition |
| --- | --- | --- |
| Heart of Life | **Unchanged:** 15% Maximum Life, with existing heart multipliers | A scarce collectible, once only |
| Kill-recovery talent modifiers | +0.1 per ordinary modifier rank; Crimson Offering +0.2 per rank | All kill-recovery talents share 8s; combined +0.5 maximum |
| Blood Harvest / Soul Conduit | Each adds +0.1 for its bleeding / cursed kill condition | Same shared kill-recovery limit |
| Dodge-recovery talent modifiers | +0.1 or +0.2 per rank | Shared 12s; combined +0.5 maximum |
| Second Wind passive | +0.1 × rank/rarity value, rounded to tenths and capped +0.5 | Shares the dodge recovery budget |
| Crimson Feast | +0.1 × rank/rarity value, capped +0.5 | Bleeding kill, 8s |
| Seafoam | +0.1 × rank/rarity value, capped +0.5 | 20s while injured |
| Deluge | +0.3 | On a surge, 12s |
| Sacred Ground | +0.1 × rank/rarity value, capped +0.3 | On a pulse, 12s |
| Unbroken Oath | +0.5 | Low-Life burst, 40s |
| Blood Price | +0.1 per previously bleeding target, maximum +0.3 | 12s |
| Calm Waters | +0.2 | Stay in original surge after 1s, 12s |
| Mercy | +0.1 per target, maximum +0.2 | 12s |
| Respite | +0.1 after 1s, 2s, 3s | One sequence per 40s |
| Communion | +0.1 | Funeral Rites trigger, 8s |
| Demeter's Mercy shrine | +20, capped at Maximum Life | One exhausted shrine choice |
| Ambrosial Spring | +1 Life per second | Run-only objective choice; implemented by expedition |
| Moonlit Renewal | +0.1 / +0.2 / +0.3 / +0.4 / +0.5 Life per second per upgrade rank by rarity | Continuous while playing with the eligible sword; replaces Moon Dance |

Power cooldown bonuses still affect offensive casts, but do not shorten healing
budgets. Simultaneous kills cannot heal once per target. No new named equipment
adds healing. There is no maximum-Life multiplier on non-heart healing.

## Precision and reporting

`RestoreLife` is the shared actual-restoration path. It rejects negative or
nonfinite amounts, paused gameplay, and dead heroes; the explicitly chosen
Demeter shrine reward is the only interaction-menu exception. It clamps to
Maximum Life and reports only the real amount restored.

Life remains floating point. Continuous regeneration is **not** rounded per
frame. A double-precision rounding remainder compensates storage loss, keeping
0.1/sec consistent across frame rates and at large Maximum Life values. Discrete
authored non-heart effects use deliberate tenth-Life increments. Full-Life
overflow is discarded rather than banked for later damage.

The Life HUD shows one decimal place. Small green healing labels accumulate until
approximately 0.1 Life so regeneration does not produce a label every frame.
The copied playtest report includes total Life restored and source-specific actual
totals; initial Life and capacity increases are excluded.

## Verification coverage

`ProjectRogue.Scarcity.FractionalHealingBudgetsLevelsAndHearts` exercises actual
Life restoration, negative/nonfinite input, pause/death rejection, 100 seconds at
30/60/144 fps with a 5,000-Life capacity, overflow attribution, 540 simultaneous
kill events, kill/dodge cooldowns, capacity upgrades, ordinary and exhausted-pool
level choices, unchanged heart percentage/modifiers, duplicate collection, and
run reset. Existing combat tests were updated for the deliberately reduced
rewards rather than removed.

Build, native test results and packaged visual validation are recorded by the
overall milestone; this document does not claim tests passed before execution.
