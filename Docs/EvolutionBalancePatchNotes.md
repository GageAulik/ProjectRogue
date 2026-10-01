# Chronicles of Styx — Evolution balance pass

Unreleased. The development compile, 32 targeted regressions and 411 audit cases
pass, covering every implemented Evolution. One recorded health-precision
warning is explained in the balance report. No playable build has been packaged
or published for this pass.

- Soul Harvest stores up to eight souls. Four souls summon a group of temporary
  ghosts, at most once every two seconds. Ghost attack speed and lifetime
  upgrades still apply; other summoned armies keep their existing rules.
- Soul effects no longer repeat when Soul Harvest's reserve is already full.
- A longer Soul Harvest stress check records a peak of 67 total summons,
  including supporting summons, while preserving each spirit's real lifetime.
- Rebalanced damage across transformed summons' strikes, charges, arrows,
  landings and companions. Their distinct attack patterns remain intact.
- Hydra Vines and Labyrinth of Thorns target distinct enemies when available.
  Overlapping vines share each attack phase's hit record, preventing excess
  concentrated damage. Their repeated bites, contraction and visible branches
  remain. Base Thornlash's damage numbers are unchanged.
- Base and evolved Thornlash hits now respect directional shields using each
  vine's actual root. Frontal hits can be guarded; rear hits retain their normal
  damage.
- Blood Nova and Frost Nova Evolutions retain repeated attack phases while
  preventing overlapping spears, crescents or crystals from multiplying damage
  within the same phase.
- Ball Lightning, Storm Cage, Sanguine Spears and the Frost Nova Evolutions
  spread their initial targets across enemy groups. Static Field Evolutions
  release more attacks as their pulse cadence improves. Each further pulse
  against the same enemy deals 35% less damage during that storm; Ball
  Lightning's final discharge retains full damage.
- Static Field Evolution hits and Echo damage now remain consistent across
  different frame rates and uneven updates.
- Storm Loom's traveling surges hit their selected enemies instead of also
  piercing every enemy along their paths.
- Winter's Pursuit distributes its fronts across up to three available enemies
  and has rebalanced eruption and final-impact damage.
- Selene's Descent spreads its landing areas more effectively and checks for a
  new target immediately before committing to a descent when its target dies.
- Storm Sovereign and Thunderhead share their cast damage across their lightning
  networks and discharges. Stormchain still expands their waves and branching
  coverage, and also increases their damage allocation.
- Athena's Procession and Pillars of Judgment keep their full sequences of
  guardians, charges, sweeps, pillars and linked impacts. Their increased cast
  damage is shared across those attacks and intended victims. Healing remains
  unchanged.

In the focused final comparisons, maximum-investment Thornlash Evolutions deal
79–89% less damage to a single target or moving boss while retaining roughly
2.3–3.2 times their matched base in the Potency build. The lightning and Sacred
Ground Evolutions retain roughly three to four times base in their late-build
sparse-target checks. These are controlled measurements, not promised encounter
clear times. Selected seed checks and the longer Soul Harvest stress check also
pass. Searing Brand's Evolutions remain deliberate strong burst exceptions to
the initial damage guide. Full results, coverage and limitations are recorded in
[the balance report](EvolutionBalancePass.md) and the
[complete comparison](../Saved/Validation/EvolutionBalance/Final/Review.html).
Human playtesting is still needed for encounter feel, visual clarity and
performance; these headless checks do not establish a frame-rate improvement.

Evolution still requires three improvements to an owned power and a Divine
Spark. Power Scroll acquisition, separate weapon progression and saved
identities are unchanged.
