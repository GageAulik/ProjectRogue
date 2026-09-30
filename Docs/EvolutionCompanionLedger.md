# Moon Scythe and companion Evolution ledger

Implementation: `RogueMoonAscension.cpp`, `RogueSummonAscension.cpp`. This records intended live formulas; validation results belong in the release validation report.

`D` means the original attack damage after its existing source, rarity and learned damage modifiers. The Evolution factors below apply afterward. Display rounding does not round the underlying damage. Each distinct listed phase may hit an enemy once; multiple lanes in the same phase share that hit set unless noted.

| Parent / Evolution | Actual delivery | Damage and timing |
|---|---|---|
| Moon Scythe / Harvest Orbit | Original outbound crescent, two shrinking revolutions at its destination, learned return to its moving owner | Outbound `D`, orbit `0.6D`, return `0.5D`. Orbit lasts `1.2 × 420 / projectile speed` seconds. Terrain ends the orbit safely. |
| Moon Scythe / Selene's Descent | Rise, crest, curved descent through a captured lane, learned return | Descent `1.6D`, return `0.8D`. Rise/crest/descent durations are `0.35/0.30/0.65 × 420 / speed` seconds. |
| Asphodel Legion / Phalanx of the Dead | Small spear groups brace and perform a shared-direction thrust, then reposition | `1.4D`; reach `1.8 × original attack range`; base committed duration `0.38s`. Nearby ready members of the same three-warrior group synchronize. |
| Asphodel Legion / Myrmidon Charge | Grounded charge and landing | Charge `1.2D`, landing `0.4D`; duration `0.50s`. |
| Shades of Styx / Choir of Lament | Traveling spectral wave from the shade | `1.35D`; width radius `55`; duration `0.70s`. |
| Shades of Styx / Soul Weavers | Up to three captured soul tethers, then a converging strike | `1.25D` per affected enemy across the shared three-target phase; radius `55`; duration `0.60s`. |
| Ossuary Archers / Bone Ballistae | Deployed siege bow and a moving piercing shot | `1.5D`; shot radius `18`; original range plus `150`; duration `0.65s`. |
| Ossuary Archers / Rain of the Ossuary | Visible upward trajectories followed by three staggered captured landings | `1.4D` once per enemy across the volley; landing radius `70`; duration `0.85s`. |
| Grave Captain / Colossus of the Grave | Wide melee sweep followed by ground slam | Sweep `1.05D`, slam `0.6D`; duration `0.70s`. |
| Grave Captain / Standard of the Fallen | Melee strike followed by three charging apparitions | Melee `0.85D`, apparition phase `0.7D` once per enemy; duration `0.80s`. |
| Soul Harvest / Ferryman's Passage | Spirit skiff crosses a captured enemy lane | `1.5D`; lane radius `55`; duration `0.85s`. |
| Soul Harvest / Reaping Host | Fast reaper pass across the captured target | `1.5D`; lane radius `35`; duration `0.42s`. |
| Alpha Pack / Hounds of Hades | Multi-headed hound pounce and landing | Pounce `1.2D`, landing `0.4D`; duration `0.52s`. |
| Alpha Pack / Moon Hunt | Two ordinary bites mark prey; the third attack rushes toward marked prey | Rush `1.2D`, landing `0.4D`; duration `0.38s`. Prefers marked enemies not reserved by another rushing packmate. |

Companion committed durations multiply by the effective attack interval, bounded to `0.15–1.5` for the animation window. The existing attack interval still controls the next attack. Summon population has no new cap; apparition graphics do not create additional summon actors, corpse rewards, or recursive summoning.

Learned Commanding Blow, Last Stand, Shield Wall, Pack Tactics, Cleave, Soul Rend, Barbed Arrow, Haunting, Hamstring, Grave Chill, Soul Chill and Crushing Blow retain their applicable conditions and source attribution. Crossfire, Haunting Echo, Harvest Echo and general summon Echo capture a single delayed damage copy. Echoes carry no further Echo, status or equipment triggers. All healing remains in its original path.

Lunar Volley remains repeatable with no acquisition ceiling, preserves its original damage tradeoff and gives every crescent its selected Evolution. Both branches use the existing drawn flat-plane spin frames. Return Flight retains its original terrain-safe catch behavior. Moonwake still applies on eligible crescent hits.

Each evolved crescent captures the nearest reachable enemy inside its own flight lane and commits its orbit/descent there, within the original range allowance. Empty lanes retain their range endpoint. Targets are captured at launch; moving them later does not teleport the committed phase.

The selected parent ID determines the transformation. A matching summon type produced by equipment or another power keeps its original behavior. Pools clear pending phases, targets, Echoes and persistent graphics; captured positions rebase with the world. Gameplay pause freezes the actions.
