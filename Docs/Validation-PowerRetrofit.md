# Power retrofit verification — 0.22.0

Implemented from the approved [specification](AbilityRetrofitPrompt.md).
[Delivery rules](PowerRetrofit.md), [upgrade families](PowerUpgradeCoverage.md),
[mastery delivery](Validation-MasteryMotion.md), and the
[1,660-row numerical ledger](PowerNumericalLedger-0.22.0.csv) describe the
runtime. [Balance snapshots](Balance-PowerRetrofit.md) distinguish measured
combat from theoretical comparisons with old raw anchors.

## Native verification

The initial integrated run selected 63 tests. All new motion, mastery,
ordinary-upgrade, balance and navigation tests passed. Nine Scroll tests
confirmed two starting exploration destinations, four designated elite
rewards, six distinct acquisitions for each character, separate weapon
progression, selection controls, cancellation, consumption, streaming,
rebasing, restart and continuous screen-edge markers. All 16 quest tests
passed, including persistence, hidden completion and receipt migration.

Ten older tests initially failed. The affected tests were checked against
current contracts: delayed storm/ice delivery, Stone Ward's approved 25 raw
anchor, and older assertions predating the current Echo, talent, soul,
summon-replenishment and Undertow rules. These assertions were refreshed
without changing those preexisting gameplay rules. Details of the mastery
fixtures are retained in its validation ledger.

Initial report: `Saved/Validation/PowerRetrofit/Native01/Report/index.json`.
Editor build05 succeeded. The targeted Native02 rerun passed **14 of 14**
tests: all ten corrected fixtures plus motion, mastery, Moon Scythe and
lightning/sacred projectile regression tests. Combined with the unchanged
passing checks from Native01, all **63 selected tests** have passing results.
Native02 reported one unrelated engine HTTP connectivity timeout warning
(`google.com/generate_204`); no gameplay assertion failed and no test was skipped.
Final report: `Saved/Validation/PowerRetrofit/Native02/Report/index.json`.

Review also corrected terrain-center clearance for traveling powers and
projectiles, checked the final spark-to-moving-target path, and consumed
completed casts even if their hit opened a menu. A blocked wave/spark
regression fixture covers long-frame travel through an authored column.

The new ordinary tests cover all allowed rank/rarity combinations, signed
tradeoffs, actual consumers, formatted values, parent ownership, choice
controls and exhausted pools. Existing fixed effects retain their IDs and
their original rank/rarity rules. No new Evolution cards or powers were added.

## Measured scope and limits

116 deterministic combat snapshots cover all four characters and all 38
power sources, with at most six powers per fixture. Damage-source totals
matched actual health loss to within 0.00003 Life. The numerical export has
480 component rows and 1,180 upgrade-stat rows. Captured source averages,
coverage, control and CPU timings are in the balance report.

These are short controlled scenes. They do not establish full-run balance,
natural trigger frequency, or GPU frame rate. Sacred Ground's shared budget
and Eternal Winter's burst are explicit follow-up playtest priorities. No
unrequested healing, movement or acquisition rebalance was introduced.

## Rendered evidence and release

The actual quest review passed **4,954 checks with zero failures** and captured
45 screenshots: fresh, first completion, partial, complete, hidden completion,
other boards, controller focus and temporary chapter expansion. Resolutions
were 1920×1080 at 100% text, 1280×720 at 135%, and 1280×960 at 135%.
Screenshots and the report are linked from [quest validation](Validation-QuestBoards.md).
Temporary Chapter III–VI definitions are audit-only and do not ship.

The first power motion review passed **253 checks with zero failures** and
captured 1,051 actual gameplay frames into 19 clips: dense scenes for all
16 delivery redesigns and sparse scenes for the three priority powers.
Capture is 1920×1080, 15 FPS output with 60 Hz gameplay steps, at normal
1500 camera width. Root and visual reviewer inspected real frames. This caught
the mature Bloom obscuring central enemies; its opacity was reduced to 45%,
with seed opacity and the growing damage boundary unchanged. The focused Bloom02
recheck passed **65 checks**, captured 158 frames in two replacement clips, and
confirmed unchanged direct damage with enemies visible through the mature art.

Tempest03 adds a clip of eight staggered strikes. **52 checks passed; one visual
identity check failed** because generic Zeus sprites do not carry the parent
power's visual ID. Two reviewers inspected the actual blue sky lances, and the
collision record confirmed eight separate damage steps. The failed raw report
is preserved alongside a narrowly documented manual acceptance; it has not
been rewritten as an automated pass. The complete set contains **20 final
clips for 17 powers**, with reports, timing evidence and this limitation in
[the motion review](Validation-PowerMotion.md).

Audit profiles are isolated. Quest and all completed motion reviews confirmed
the real player save and preference files remained byte-for-byte unchanged.

Final editor build07 and Shipping BuildCookRun both succeeded. The Shipping
build compiled, cooked, staged and archived with AutomationTool exit code 0.
Its log is retained at
`Saved/Validation/PowerRetrofit/ShippingBuildCookArchive.log`.
Packaging the fresh archive produced
`Releases/ChroniclesOfStyx-0.22.0-powers-Windows-x64.zip`:

- 34 runtime files; four development metadata files excluded.
- ZIP size: 493,058,841 bytes; expanded size: 643,635,085 bytes.
- Every ZIP entry passed CRC verification. Runtime prerequisites and notices
  are present; no save files or development files were bundled.
- SHA-256: `e7ee5660c15b8d6759a8e806088605c71f5870d852da1cf652e8ef5df7cc14d1`.

The per-file checksum manifest is
`Saved/Validation/PowerRetrofit/ShippingPackage.json`, with a separate checksum
file beside the ZIP. The root launcher now selects this release first and
retains previous releases as fallbacks. **The packaged build was not launched.**
Human full-run balance and crowded GPU performance remain unverified by these
bounded checks.
