# Spell VFX implementation audit

All spell visuals are presentation only. Damage, target selection, ranks, rarity multipliers, cooldowns, chain retention, summon ownership, and enemy warning coverage remain in their existing combat paths. Every learned power also receives a small visual acknowledgement after acquisition or quality upgrade; those acknowledgements use a separate presentation timer and never consume gameplay randomness.

Eight source sheets use an 8-column, 4-row layout: row 0 directional/projectile; row 1 impact; row 2 area/field; row 3 cast/buff/trail. Whole sheets import at `/Game/Art/Refinement/T_VFX<School>`. Nearest pixel filtering, real alpha and the shared translucent unlit material are required. `Tint` alpha multiplies texture alpha.

One world renderer reuses at most 160 noncolliding sprite components; excess/offscreen events are dropped. Frames, lifetimes, movement and opacity freeze during choices, pause and interaction. Run reset and terminal phases clear effects. Cached positions shift with world rebasing. Direct magical projectile sprites remain within the existing 384-projectile gameplay cap, and fallback physical silhouettes remain visible when optional effects are disabled.

## Facing, projection and anchoring

The authored image determines the plane, independently of the power's composition. The previous renderer treated row 2 and row 3 primarily as floor art and applied cast-heading or procedural rotation. This flattened standing artwork and made dodge plumes, shields, souls and time effects turn sideways or upside down. `GetRowFacing` now provides one explicit rule for each school and row:

| School | Row 0: flight | Row 1: impact | Row 2: area | Row 3: cast / trail |
|---|---|---|---|---|
| Zeus | Travel | Upright | Ground | Ground |
| Ares | Travel | Upright | Ground | Upright |
| Demeter | Travel | Upright | Upright | Upright |
| Poseidon | Upright | Upright | Ground | Upright |
| Athena | Travel | Upright | Ground | Upright |
| Artemis | Travel | Upright | Ground | Upright |
| Hades | Travel | Upright | Upright | Upright |
| Hermes | Travel | Upright | Upright | Upright |

`Ground` keeps true floor discs on world XY and allows their intentional yaw/spin. `Upright` uses the fixed camera-facing basis and ignores cast heading and procedural spin; animation frames still advance normally. Poseidon's row-0 wave has an authored side-view crest, so it also stays upright while its position follows the real flight path. `Travel` keeps directional artwork facing the camera and turns its tip within that plane. `ScreenDirection` is an explicit exception for descending sky lances and links between targets.

The camera faces down at 60 degrees from world +Y. Image +U is screen-right and +V is screen-down. A world direction `(x, y, z)` projects to `(x, 0.8660254*y - 0.5*z)`. Projectiles use the projected heading, and links use both projected heading and projected endpoint distance. Sky lightning uses a downward screen direction. Projectile collision turns and subsequent homing refresh the sprite rotation in the same tick; damage, speed, pierce, chains and target selection are unchanged.

Hoplite `Roll` and Atalanta `SwiftStep` use the upright Hermes cast row; Hecate `Blink` uses the upright Hades soul row at departure and arrival. Their movement trails use those same row rules. All three classes retain one spell-art facing across cardinal and diagonal dodges. Movement, blink landing checks, trail positions, stamina, invulnerability and character-animation facing remain governed by the original gameplay code. Slipstream and Glacial Trail also retain upright artwork instead of borrowing dodge heading; their gameplay timers and affected areas are unchanged.

Standing artwork is anchored at its lower edge, rather than centered through the terrain: upright row-2 ice patches, graves and hourglasses; Ares and Poseidon row-1 eruptions and row-3 plumes; and Hades row-3 souls. The offset uses the current cropped display height and animated scale, keeping the lower edge six world units above the effect origin. Floating crests, shields and radial impacts retain their centered placement. Original sprite sheets and frame UV regions remain unchanged.

`GetActiveSprites()` exposes each active layer's school, row, frame, facing, age, world position, quaternion and drawn size for validation. It does not advance playback or modify gameplay.

## Power mapping

| Power | School | Composition | Runtime trigger | Visual identity |
|---|---|---|---|---|
| Thunderbolt | Zeus | Bolt | Automatic strike | Descending lightning lance and compact electrical impact |
| Stormchain | Zeus | Arc | Each chained thunderbolt | Directional fork joining actual successive targets |
| StaticField | Zeus | Field | Four-second pulse | Rotating floor lattice with four surrounding electrical discs |
| IonSparks | Zeus | Arc | Critical proc | Short thin arc from the critical target to its neighbor |
| HighVoltage | Zeus | Shards | Thunderbolt amplification | Six short outward lightning branches and a floor flash |
| OlympianTempest | Zeus | Bolt | Each tempest target | Twin sky lances with staggered visual aftershock |
| Rend | Ares | Impact | Primary bleeding hit | Upright crimson impact eruption and restrained blood flecks |
| BloodNova | Ares | Wave | Five-second pulse | Expanding blood disc with three moving blade streaks |
| ExecutionersDue | Ares | Shards | Primary hit below 35 percent health | Crossed crimson execution cuts |
| CrimsonFeast | Ares | Heal | Bleeding kill healing | Blood motes rising into the hero |
| WarCry | Ares | Fan | War cry activation | Three outward crimson blade streaks |
| WrathOfAres | Ares | Shards | Bleeding kill nova | Six radial blood cleaves and a ground impact |
| FrostNova | Demeter | Shards | Nova pulse | Six projected ice shards around a standing crystal patch |
| Winterbite | Demeter | Impact | Primary chill hit | Small faceted ice fracture |
| GlacialTrail | Demeter | Wake | Dodge pulse | Fixed upright frost wake and standing crystal patch sized from the pulse radius |
| DeepFreeze | Demeter | Field | Frost nova amplification | Standing ice patch with four surrounding crystal crests |
| RimeWard | Demeter | Shield | Ward becomes ready after four safe seconds | Brief upright ice plates around the hero |
| EternalWinter | Demeter | Field | Legendary pulse | Broad standing ice patch and surrounding upright crystal crests |
| TidalWave | Poseidon | Wave | Targeted wave pulse | Layered forward water crests over the affected floor |
| Undertow | Poseidon | Vortex | Outward knockback pulse | Expanding water spiral with outward spreading foam arms |
| Seafoam | Poseidon | Heal | Healing tick | Rising blue foam and three soft water droplets |
| Breakwater | Poseidon | Shield | Dodge guard | Two upright curved water shields following the hero |
| Riptide | Poseidon | Wake | Every fifth volley | Fixed upright water plume with a ground whirlpool sized from the pulse radius |
| Deluge | Poseidon | Field | Legendary pulse | Wide crossing water crests with rolling foam fragments |
| Aegis | Athena | Shield | Damage received | A short bronze-gold shield flash |
| Retaliation | Athena | Shards | Damage retaliation pulse | Radial gold spear rays and a compact center flash |
| SacredGround | Athena | Field | Holy ground pulse | Ground sanctuary seal with four upright winged crests |
| Bulwark | Athena | Shield | Damage received below half health | Paired heavy shield plates |
| DivineReprisal | Athena | Fan | Every fourth volley | Two authored gold lances matching the real secondary spears |
| UnbrokenOath | Athena | Heal | Low-health rescue | Rising golden wings plus the actual rescue nova footprint |
| HuntersMark | Artemis | Shield | Critical mark application | Small lunar target crest above the marked enemy |
| Ricochet | Artemis | Arc | Completed primary chain jump | Short green arrow afterimage at the real turning point |
| Farsight | Artemis | Wake | Primary release | Fixed upright lunar wake at release and projected arrow-flight overlay |
| SilverVolley | Artemis | Fan | Primary release | Three silver-green release streaks plus the real projectile overlays |
| PredatorsFocus | Artemis | Impact | Critical primary hit | Focused lunar star impact |
| WildHunt | Artemis | Fan | Every third volley | Five green spectral arrowheads on actual hunting arrows |
| AsphodelLegion | Hades | Gate | Warrior replenishment | Standing cracked grave opening and rising soul at each warrior arrival |
| ShadesOfStyx | Hades | Souls | Ghost replenishment and strike | Ascending soul ribbon then a spectral curse flare |
| OssuaryArchers | Hades | Gate | Archer replenishment and shot | Standing grave opening at arrival and projected violet flight art on archer shots |
| GraveCaptain | Hades | Fan | Captain replenishment and cleave | Three spectral crescent cuts following the real cleave cone |
| GravePact | Hades | Shield | Acquisition or quality upgrade | Brief violet pact crest as live army stats improve |
| SoulHarvest | Hades | Souls | Soul earned and burst ghost arrival | Soul wisps departing the defeated foe and rising at arrival |
| UnfinishedBusiness | Hades | Souls | Acquisition and ally expiry | Small fading soul ribbon above the ally |
| FuneralRites | Hades | Wave | Summon kill nova | Standing grave eruption with three moving spectral streaks |
| ArmyOfForgotten | Hades | Gate | Legendary warrior arrivals | Broad split grave gate and staggered ash plumes |
| ProcessionOfStyx | Hades | Souls | Legendary ghost arrivals | Three rising spectral ribbons around each ghost |
| FleetFoot | Hermes | Wake | Hero movement | Subtle wind strokes behind moving feet |
| QuickHands | Hermes | Fan | Every fourth primary release | Three compact directional wind afterimages |
| Slipstream | Hermes | Wake | Dodge speed boost | Fixed upright wind wake followed by upright movement trails while the boost is active |
| SecondWind | Hermes | Heal | Dodge healing | Three upward pale-green breaths |
| MessengerWings | Hermes | Shield | Acquisition or quality upgrade | Small winged crest around the hero's feet |
| StolenTime | Hermes | Time | Legendary slow pulse | Upright hourglass and animated wing wisps sized from the slow radius |

## Validation coverage

Existing native tests cover all 52 mappings against the real catalog, imported eight-school availability, actual frame changes, finite pooling/reuse/expiry, offscreen culling, pause, rebase, run cleanup, hostile-warning independence, unchanged live thunderbolt damage/cooldown, and physical-silhouette fallback after a paused camera change.

`ProjectRogue.Refinement.AuthoredFacingDodgeAndProjectileDirections` adds 24 actual class/direction dodge cases and 64 school/direction projectile cases. It checks against the real camera axes rather than the implementation's own rotation helper, and exercises fixed facing with advancing frames, preserved movement and stamina use, standing effects above terrain, ground discs, descending lightning, projected links, immediate chain/homing turns, pause and rebase. Its profile remains entirely in memory.

The rendered refinement driver supplies school galleries, alpha/readability and crowd evidence. The talent audit driver adds actual dodge cases and direction galleries for this orientation pass. These are coverage descriptions, not test results; build, native-run and rendered reports establish completion separately.

## Source sampling

The eight original whole RGBA sheets were inspected without raster changes. Seven are 1774×887; Athena is 1773×887. `GetFrameRegion` supplies symmetric, row-specific 2–6 source-pixel margins to the pooled renderer and magical projectiles. Display dimensions compensate for cropped margins so cores keep their original scale and pivot. Read-only alpha measurements and original hashes are recorded in `ArtSource/Refinement/VFXFrameRegions.json`. All rows retain at least 98.47% of nominal-cell pixels with alpha≥192; most retain over 99.8%. The small excluded fraction consists of boundary pixels, including crossing glow. Rendered inspection remains necessary to assess faint source fringes.
