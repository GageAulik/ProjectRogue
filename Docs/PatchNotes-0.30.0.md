# Chronicles of Styx 0.30.0 — The refuge rebuilt

- Rebuilt the lobby as a dark stone refuge with an engraved central court,
  temple edges, warm local lights and clearly separated preparation services.
- Added original pixel artwork for the Achievement Mirror, Armory, Talent
  Shrine, Forge, Golden Light, Blessing Altar, Dealer, columns and stone paving.
  New scenery shares a measured pixel scale and proportional ground anchors.
- The world Campfire now gathers the available heroes around the animated fire
  and opens the existing character preview/Select menu.
- The upper Achievement Mirror opens existing achievements, quests and mastery
  progress. Existing rewards and saved progress are retained.
- Walking into the Descent Pool opens Destinations. Canceling returns control
  and requires leaving the pool before it can reopen. Enter confirms the chosen
  unlocked chapter and fades into the expedition.
- Replaced the persistent lobby controls footer with one compact bottom-center
  interaction action. Keyboard/controller use updates its glyph; controller A
  interacts and the left stick moves in the lobby.
- Added sparse sparks/smoke, stepped pool currents and restrained light flicker.
- Included an optional world-only pixel finishing prototype for development
  comparison. It stays off by default; interface text and cursor remain sharp.
- The studio splash, lava main menu, fixed camera, character selection rules,
  chapter unlocks, pending Forge protection and expedition mechanics remain.

Validation: all 14 relevant regression tests passed. Actual D3D12 game reviews
passed at 1920x1080 and 3440x1440 with 135% interface text, including every lobby
service, pool cancellation/re-entry, confirmation, departure and lobby return.
The existing player files remained unchanged throughout isolated validation.

The full validation and pixel-treatment recommendation are recorded in
`Docs/LobbyOverhaul.md` and `Docs/LobbyPixelReview.md` in the source project.
The broader internal-menu redesign and historical illustrated Spirit Wings
art overhaul remain future work.
