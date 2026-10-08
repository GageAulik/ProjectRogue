# Chronicles of Styx — 0.28.1-balance

- Talos now has approximately **4 million Life** at his normal 20-minute arrival, about 9.2 times his previous health. Aeacus has approximately **4 million Life** at 30 minutes, about four times his previous health. Existing difficulty bonuses still apply. Their attacks, rewards and phase requirements are unchanged.
- Small fractional hits retain their actual damage against these larger boss health pools. Run reports, analytics and conditional item effects record the same precise Life loss. Hits blocked by a boss phase remain discarded immediately.
- Painted headings hide their lower subtitle plate when it has no text. Campfire character names are centered, interaction keys no longer have their own frame, and upgrade descriptions use consistent margins.
- Equipment icons and descriptions have clearer spacing. Settings uses a plain secondary heading instead of doubling the decorative banner. The original ornate Talent, Power, upgrade and Evolution artwork remains the shared baseline.
- Visible torches and other stylized lights are selected across the camera view, including its edges, rather than waiting for the player to approach. Stable transitions reduce light popping when many sources compete. The Causeway's stone, water and mist now receive the intended lighting.
- Saved character, item, talent and power identities, existing progression and optional analytics consent are preserved.

## Validation

The completed matched boss audit contains 84 controlled cases. Twenty final
production-health encounters succeeded across all four characters and ordinary,
optimized, summon and weapon-focused builds. Eighteen focused boss, precision,
reporting, analytics and item regression checks passed. These are controlled
encounters, not measured player win rates or complete expedition tests.

The UI pass includes 26 captured menu states at normal and enlarged text sizes.
Lighting checks include native lifecycle and view-boundary coverage plus eight
paired screenshots across the Sanctuary, Shores, Dunes and Causeway. Protected
player saves and preferences remained unchanged during validation.

## Known limitations

Optimized builds still defeat Talos and Aeacus near their phase minimums, around
21 and 19 seconds in the controlled tests. Their damage spread remains too large
for one fixed health value to give every build a similar fight length; ability
damage needs a separate balancing pass.

The lighting receiver budget increases from 12 to a bounded maximum of 36
entries. Moving-combat GPU cost has not been established. Dense late Causeway
crowds retain the previously documented CPU limitation.

Destination portraits show fixed examples of procedural maps; actual layouts
vary. Human keyboard/controller, sound, complete expedition pacing and moving
crowd performance still need playtesting.
