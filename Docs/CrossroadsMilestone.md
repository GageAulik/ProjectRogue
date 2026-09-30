# Crossroads milestone

Approved September 13, 2026. Implementation follows the user's final combined
Rime Ward, illustrated menus, quests, Fruit Tree and Shady Dealer request.
The earlier equipment and forge interactions remain requirements, including the
shared collection, independent character inspection, both ring slots, exact
modifier comparisons and protected locked items.

## Artwork and menus

Original generated source atlases are in `ArtSource/Crossroads`. The complete
built-in image-generation prompts are preserved beside them. No reference-game
screenshots are imported into production. Importing preserves original source
pixels and alpha; materials sample a deliberate coarse pixel grid (320x200 per
menu scene, 96x96 per prop), with nearest filtering and stepped contours.

The eight scenes are temple trials, forge, divine ritual, Styx river, hero
gallery, chronicle, fruit grove and dealer stall. The illustrations span the
whole screen. Existing frames keep their carved borders but now reveal scenery
through dark reading surfaces. The existing talent tree remains its own unified
composition and retains its icons, prerequisites and layout.

World sprites include the quest chronicle pedestal, pomegranate tree and hooded
dealer stall. Their bases, contact shadows, candle motion and proximity prompts
use the game's shared projection. The camera remains unchanged.

The first world-prop paintings were rejected for shallow perspective. Their
replacement is authored against the actual paving axes, with the original
retained as `WorldAtlas-Revision01.png`. The world material now shares the
approved environment lighting receiver; menu illustrations remain unlit.

## Fruit Tree

The deterministic run-site ledger owns consumption, including streamed rebuilds.
There is a nearby tree at chunk (-1,0) and additional procedural trees. Existing
site clearings reserve land/access and keep optional scenery away; trunks block
ground movement. Trees do not permit walking over water.

Pick a Fruit sacrifices exactly 50 current health, bypassing combat damage
mitigation and Rime Ward, and requires more than 50 health. It grants exactly one
run level through ordinary upgrade-choice handling. Existing pickup XP and its
fractional remainder are retained; XP multipliers never multiply these levels.
The ordinary no-choices fallback remains available.

Resist Temptation grants 20 maximum health until the descent ends. Current health
is explicitly restored after refreshing stats. The bonus survives subsequent
stat recalculation and resets with the run. Both choices consume the tree before
rewards to prevent repeated input. Leaving the menu does not consume it.

## Quests and dealer

The reference investigation used the supplied Halls of Torment journal images
and its developer-authored [Steam description](https://store.steampowered.com/app/2218750/Halls_of_Torment/),
which identifies quest-based meta progression. Chapter/story organization and
hidden-neighbor discovery here follow the user's explicit requirements. They
are this game's implementation, not a claim of identical reference-game rules.

The sanctuary adds Quest Pedestal and Shady Dealer stations, reachable through
their nearby interaction prompts. Quests include Chapter I for the existing map
and one story for each of the four current characters. Discovery connections
reveal neighboring objectives; they do not gate completion. Hidden objectives
still track and can complete unexpectedly. Progress and one-time rewards share
the saved profile, with no dependence on a Steam connection.

The dealer sells fully disclosed equipment for permanent obols. Offers persist
across menus, characters and reloads. Qualifying completed runs rotate the stock
once through the existing run-reward receipt. Purchase adds the exact item to the
shared collection without equipping it. Character restrictions affect comparison
and future equipping, not buying. The configuration and transaction contract are
documented in `Dealer.md`.

## Verification

Use isolated transient profiles and dedicated UserDir folders. Before any live
profile migration, existing saves are backed up under
`Saved/Backups/Before-Crossroads-20260913`. Native and rendered validation results
will be recorded in `Validation-Crossroads.md`; do not infer success from this
scope document. A fresh Shipping archive is required for tester delivery.
