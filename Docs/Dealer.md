# Shady Dealer

The sanctuary dealer offers six fully revealed pieces of gear by default. The
price uses banked obols. Buying transfers the exact quoted item into the shared
collection, marks that offer sold, and never equips it or switches characters.
Weapon compatibility affects the inspected comparison, not purchase eligibility.

Initial stock is saved before it appears. Reopening, changing the inspected or
played character, and reloading preserve the exact rotation, item GUIDs, affixes,
prices, and sold flags. There is no paid refresh. Stock changes only when a new
run receipt is recorded after at least 120 seconds of survival and 40 kills (a
victory can replace the kill requirement, but not minimum survival). Duplicate
results cannot refresh twice. AwardRun writes rewards, its receipt, and the new
stock together. Like existing earned rewards, a failed results save retains the
same pending state for retry; purchase failures instead restore the previous
balance, collection, and unsold offer.

Rarity weights are Common 6000, Magic 3300, Rare 650, Unique 45, Legendary 5.
Each offer rolls independently. No slot guarantees a top rarity. Unique and
Legendary offers come from the existing named-equipment catalog and preserve
their real effects. Ordinary gear uses the production base and affix generator.

`[ShadyDealer]` in Game.ini may override StockCount (1–6), CommonWeight through
LegendaryWeight, CommonPrice through LegendaryPrice, MinimumItemLevel,
MaximumItemLevel, LevelSpread, PricePerItemLevel, MinimumSurvivalSeconds, and
MinimumKills. Defaults are in RogueDealer::FConfig. Prices increase with item
level; existing stock keeps its quoted price when configuration changes.
Stock item level uses the highest permanent character level on the account,
converted to the existing 1–20 equipment scale, with a small configured spread.

The menu reuses the authoritative gear tooltip and stat comparison. Its
character selector creates detached inspection views; buying always targets the
account. Ring 1 and Ring 2 select the actual replacement slot explicitly, even
when the other slot is empty. The offer preview is never added to real inventory
until the transaction succeeds.

Native checks cover rarity distribution, real named items, exact purchases,
incompatible-character buying, no auto-equip, stale/duplicate/insufficient-funds
rejection, save-validation and Windows commit failures, persistence, initial
visits, quick-abandon rejection, and run receipt idempotence.
