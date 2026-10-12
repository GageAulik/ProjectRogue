# Chronicles of Styx 0.31.0 — The asymmetric refuge

- Rebuilt the lobby around the approved dark stone refuge, with an asymmetric
  floor plan, central trident mosaic, wall pillars and level paths without stairs
  or raised platforms.
- Replaced the previous station arrangement with larger, individually placed
  pixel-art props. The Campfire sits on the open left floor, the workshop and
  storage line the right side, and the Achievement Mirror follows the rear wall.
  The existing hero provides the scale reference.
- Restored the original animated Golden Light above the center of the trident.
  Its light shaft now blends over the Achievement Mirror while ordinary props
  and the player retain their foreground layer.
- The Descent Keystone opens Destinations only when you interact. Walking near
  it does not open the menu or start an expedition. Enter confirms an unlocked
  destination; canceling preserves the prior choice. Pending Forge choices
  still prevent departure.
- All nine preparation services keep their existing menus, progression and save
  identities. The studio splash, main menu, character selection, chapter unlocks
  and expedition progression remain available.

The source project also includes independently selectable lobby actors and a
matching overview camera. Prop positions, interaction points and collision move
together; manual placements persist through construction, saving, reopening and
expedition return. The separate hearth and flame can move together. These editor
tools are part of the source project, not an in-game editing menu.

Release verification: all 14 selected engine tests passed without warnings,
covering navigation, launch menus, service transactions, expedition transitions,
scenery lifetime and Moon Scythe terrain collision. The rendered 1920x1080 check
at 135% text size passed all nine service views and menus, destination
confirmation, departure and normal return. A separate saved-map check retained
a moved mirror and the hearth/flame attachment after reopening, and the final
composition review verified the Golden Light layering correction. All 16
protected player files stayed unchanged. These checks used isolated editor
sessions; they do not establish full packaged gameplay or performance coverage.

Known limitations: the lobby flame uses a static approved pose. The Forge is
one compound workshop image, and the painted background remains a flat image.
The fixed camera and coarse pixel sampling are intentional. Painted edges have
been reviewed visually but are not a guarantee of exact geometric perspective.
Every possible prop arrangement, behind-prop path, hardware configuration and
full expedition still needs human playtesting. No new balance or performance
claim is made for this visual rebuild.
