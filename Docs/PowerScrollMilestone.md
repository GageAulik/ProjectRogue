# Power Scroll acquisition

Current addition: `PowerEvolutions.md` defines the separate Divine Spark reward.
It transforms a power already improved three times and does not acquire a new
power, consume a seventh slot, or replace any of the six Scroll opportunities.

September 16, 2026 — `0.16.3-powerscrolls`

## Delivered rules

A run starts with its selected weapon and no independent powers. The existing
weapon attack, signature and mastery upgrades are preserved. The weapon uses no
power slot. Six physical scrolls provide the only opportunities to acquire new
independent powers: two exploration destinations available from the start, and
four designated encounters at **1:30, 5:00 (Asterion), 7:30 and 10:30** in a normal
15-minute run. Timings scale with diagnostic run duration, not difficulty.

Only those four designated enemies replace their equipment reward with a scroll.
Other elites, trial enemies and the Warden retain their existing loot rules.
As revised in 0.19.4, each scheduled encounter follows its own timer. Failed
placement leaves only that event pending, including beyond the run deadline.
The Warden arrives on its own fifteen-minute timer without waiting for champion
defeats or scroll collection. Existing champions and their rewards remain intact.

Scrolls offer up to three eligible, distinct, unowned powers. Selection grants
one first rank and consumes one reward; it grants no XP, level or level-up heal.
Ordinary and bonus levels provide weapon upgrades, passives and improvements to
owned powers. Classification, prerequisites and saved identities are preserved.
Hecate's optional summon foundation moves to her first scroll.

Reroll, banish and lock budgets remain shared. Locks carry to the next choice of
the same kind. Banish validation preserves a reachable six-power build. No-op
rerolls and useless final-scroll locks spend no charge. Dismissed scrolls retain
their exact draft and must be approached again. Unavailable drafts leave the
reward unspent. Physical XP and other scrolls wait while a choice is active.

The six-record run ledger owns reward positions and consumption independently of
streamed pickup actors. Elite drops validate reachable ground and retry when
terrain is unavailable. Magnets and victory gathering ignore scrolls. Duplicate
callbacks cannot grant a second reward, and a new run starts fresh with distinct
record identities.

## Presentation

Original artwork: `ArtSource/PowerScroll/PowerScroll.png`.
The complete original generation prompt is in `ArtSource/PowerScroll/Prompt.md`.
The PNG is preserved unchanged; SHA-256:
`fe5d60697eb8892b5293569691cbc76f853db2eea2fee3693992f2ac8d113524`.
Import: `/Game/Art/PowerScroll/T_PowerScroll`, nearest sampling, no mipmaps.
Runtime crop: origin (285,192), size 722x906 on the 1254x1254 source.

The same scroll art identifies exploration and combat rewards. Their directional
edge indicators hide when the destination is on-screen or a menu is open and
disappear permanently after selection. Combat indicators are smaller. Layout
avoids the minimap, timer, vitals, objective text and other scroll indicators.
The camera and existing effect art are unchanged.

## Verification

Completed verification:

- Editor and Windows Shipping builds succeeded.
- `Saved/Validation/Mastery/PowerScrollNative02/index.json`: **168 passed,
  zero failed, zero skipped**. This includes all four heroes acquiring six
  distinct powers through physical pickups, separate weapon progression,
  source-specific drafts and controls, cancellation and XP ordering, timed
  encounter delays and reward boundaries, reachable routes across five terrain
  seeds, streaming, rebasing, duplicate callbacks and resets.
- `PowerScrollNative02-CopiedProfiles.json`: all five copied profile migrations
  passed with their source files unchanged.
- `Saved/Validation/PowerScrolls/EditorScroll01User/Saved/Validation/PowerScrolls/EditorScroll01/Report.json`:
  **68 passed, zero failed**, seven actual game captures.
- Final packaged executable, `ShippingScroll1080` and `ShippingScroll900`:
  **68 passed, zero failed each**, with seven captures each at 1920x1080 and
  1600x900. Reports are in each corresponding `...User/Saved/Validation/PowerScrolls/<label>/`
  directory. Screenshot dimensions were checked and the scroll, markers,
  acquisition menu, upgrade menu and separate six-power loadout were visually
  reviewed. Marker geometry also passed native checks at 1440x1080.

The first native pass exposed five outdated diagnostic assumptions about
level-up acquisition or skipped prerequisite encounters. These were corrected,
then the entire suite was rerun successfully. Diagnostic grants are restricted
to transient profiles and use explicit choice sources. The old Ascension
mixed-choice screenshot fixtures are not part of this milestone's verification.

The rendered audit uses an isolated transient profile, actual scroll choices,
scheduled spawns and defeat callbacks. It advances time and freezes combat for
screenshots; it is a flow and presentation check, not a difficulty simulation.

## Playable package

`Releases/ChroniclesOfStyx-0.16.3-powerscrolls-Windows-x64/Play.bat`

The matching ZIP is 462,067,369 bytes. SHA-256:
`4438af3cd741b466823206adaef1630a9d4a2e46942ef28deff4bc30397e703d`.
Packaging verified ZIP CRCs and excluded saves, development files and logs.
The file manifest is `Saved/Validation/PowerScrolls/ShippingPackage.json`.

![Initial exploration markers](Images/PowerScroll-01-InitialExplorationMarkers.png)
![Original scroll on the game floor](Images/PowerScroll-02-MapScrollWorldArt.png)
![Six acquired powers and a separate weapon](Images/PowerScroll-06-SixPowersAndSeparateWeapon.png)

Relevant implementation: `RoguePowerScrolls`, `RoguePowerAcquisition`,
`RoguePowerEncounterSchedule`, `RoguePowerChoices`, `RogueBlessingChoices`,
`RoguePowerScrollHUD` and `RoguePowerScrollMarkerLayout`.
