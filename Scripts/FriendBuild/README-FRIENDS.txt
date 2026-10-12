CHRONICLES OF STYX
Windows 64-bit early playtest - 0.31.0-asymmetric-lobby - October 12, 2026

GET STARTED
Extract the entire ZIP, then open Play.bat or ProjectRogue.exe. Keep all
included folders together. You do not need Unreal Engine installed.

If Windows reports a missing Microsoft Visual C++ runtime, run:
Engine\Extras\Redist\en-us\vc_redist.x64.exe

If the game has a graphics-related launch problem, try Play-DX11.bat.

NEW IN 0.31.0: THE ASYMMETRIC REFUGE
The lobby has been rebuilt as a darker stone refuge with a central trident
mosaic, level paths, larger pixel-art stations and a new arrangement of the
existing preparation services. The Campfire sits on the left, the workshop
and storage line the right, and the Achievement Mirror follows the rear wall.
The original animated Golden Light returns to the center of the room and
blends over the mirror. Your existing progression and service menus remain.
Walk to the Descent Keystone and press E to choose a destination, then choose
Enter. Walking near it does not open the menu or begin an expedition. Resolve
any pending Forge choice before leaving.
The lobby flame currently uses a static pose. The fixed camera and coarse
pixel treatment are intentional. Full gameplay, behind-prop visibility and
performance on other hardware still need human testing. See PATCH-NOTES.md
for the completed checks and known limitations.

FROM 0.28.1: BOSS HEALTH, UI ALIGNMENT AND DISTANT LIGHTS
Talos and Aeacus now have about four million Life at their scheduled arrivals,
before optional difficulty bonuses. Small fractional hits remain accurate at
these larger health values. Optimized builds can still defeat them quickly;
their damage needs further balancing.
Empty banner subtitle plates are hidden, Campfire names are centered, and
interaction prompts show an unframed input key. Upgrade text has even margins,
equipment details are clearer, and Settings avoids a second decorative banner.
Visible torches and other stylized lights illuminate the edge of the view
without waiting for you to approach. Causeway ground and walls receive light.
Lighting performance in moving late-game crowds still needs human testing.
See PATCH-NOTES.md for validation and known limitations.

FROM 0.28.0: CAMPFIRE AND MENU REWORK
The Campfire gathers the four heroes around an original animated bonfire,
with warm light and each hero's own idle animation. Click a hero to preview
their name, level, weapon and innate traits. Select commits your choice.
Previewing does not change your played hero. Resolve a pending Forge choice
before changing characters or embarking.

Menus share black reading surfaces, ivory text and ornate Greek frames.
Talent, Power, upgrade and Evolution choices retain their original painted
cards and diamond icons. Quest icons, details and tooltips are clearer.
Results now has Overview, Damage, Final Build and Loot tabs, with selectable
build icons, recorded damage, run-average DPS and collected equipment.
Victory names the chapter's guardian; defeat and End Descent remain distinct.
Save and optional report-upload status remain visible at enlarged text sizes.

The menu review used controlled scenes and disposable example builds.
This release still needs human keyboard/controller, sound and full gameplay
playtests. Destination portraits show fixed examples; actual map layouts vary.
Dense late Causeway crowds retain the CPU limitation from the previous release.
See PATCH-NOTES.md for the change list and known limitations.

FIRST EXPEDITION
Walk to the Descent Keystone, press E, select the Shores of Styx and choose Enter.
Attacks aim and fire automatically. Find two Power Scrolls by following their
edge markers; four timed champions also drop scrolls. Each scroll grants one
new power, up to six. Your weapon uses no power slot. XP levels improve your
weapon, acquired powers and passives. Defeat the Stygian Warden to win.
Gear, obols, and permanent talents carry between expeditions; run upgrades
start fresh each time.

OPTIONAL PLAYTEST REPORTS
On first launch, choose I accept or I decline on the Playtest data & game
analytics screen before the menu. Either choice lets you play, and the game
remembers your decision. Existing sharing choices are kept when updating.
You can change the choice in Settings > Playtest data before starting your
next expedition. Sharing remains off until you accept.
Eligible runs start uploading as soon as the report is saved after defeat,
victory or End Descent. The results screen shows upload status. The collector
address issue in earlier builds is fixed, and pending reports retry on startup.
Closing the game during an unfinished run does not submit it.
Offline reports retry later while
the game is open outside an expedition. Turning sharing off removes unsent
uploads; local reports and already submitted reports remain.

Reports include the game version, gear, talents, powers, upgrades, combat
results and timing, plus a random installation ID, operating system, CPU,
graphics card and memory. Reports go to the developer's Supabase database and
Google balance spreadsheet. You do not need a Google or Supabase login.
The spreadsheet refreshes every five minutes; server acceptance comes first.

ALSO INCLUDED: EVOLUTION BALANCE AND CAUSEWAY PACING
Evolved attacks now grow directly with their parent power, with much lower
damage for most branches. Ordinary upgrades continue to improve them.
Mourning Idols pursue you and unleash a large blast after a one-second warning.
The Causeway extends indefinitely in both directions; Aeacus still arrives
at thirty minutes. Discoveries are farther away, and Divine Sparks are guarded.
Newly arriving enemies gain more Life as an expedition progresses. Bird Swarm
and Stone Ward have lower base damage and more gradual attack-speed growth.
Basic weapon attack rates are halved except Hoplite's, which is reduced
by one quarter. Existing attack-speed upgrades still improve these rates.
Thunderbolt's two Evolutions remain very strong against dense crowds and need
further balancing. See PATCH-NOTES.md for the changes and known limitations.

FROM 0.25.1: CAUSEWAY REFINEMENT AND AUDIT FIXES
Chapter III now has restored enemy health bars and shadows, raised stone walls,
bridge supports and deeper jade water and mist. Funeral Processions navigate
bridge gaps, and distant idle Idols no longer block ordinary reinforcements.
Fast basic attacks and summons retain their earned Echoes. Revisited Power
Scrolls preserve paid locks, and dense lightning uses faster target searches.
Please check combat readability, complete expedition pacing and performance
in moving crowds. See PATCH-NOTES.md for validation and known limitations.

FROM 0.25.0: THE MOURNING CAUSEWAY
Defeat Talos in the Ashen Dunes to unlock Chapter III. Cross a Greek underworld
bridge with new enemies, advancing shield processions and discoveries. Veteran
enemies join at 20:00; the Last Passage begins at 25:00. Aeacus arrives at 30:00.
Find two chalices containing Divine Sparks and earn 16 new achievements.
Overloaded crystal fields now combine excess nearby XP without losing any.
This build also contains the completed Evolution balance pass, including
Thornlash overlap fixes and Soul Harvest recruitment changes.
Please focus on the complete Chapter III difficulty curve, attack readability
in moving crowds, animation continuity and late-run performance.
See PATCH-NOTES.md for the full change list and known limitations.

POWER EVOLUTIONS
Upgrade an acquired, unevolved power three times to make it eligible for
Evolution. Initial acquisition does not count. Follow the yellow-outlined
Divine Spark marker and defeat the vessel's five guardians. Its yellow bubble
stays sealed until a power is eligible and its guardians are defeated.
Collecting an available Spark immediately pauses combat and opens Choose an
Evolution. Choose an eligible power and one of its Evolutions to resume.
This choice cannot be canceled, closed or deferred; you may switch between
eligible powers before selecting. Available Sparks reserve eligible powers,
so another Spark needs another eligible power. The Dunes contains one Spark
and the Causeway contains two; there are none on the Shores.
Your six Power Scrolls remain separate.
There are 58 branches across 29 ordinary powers. Legendary-only signature
powers will receive Evolutions later. Ordinary powers at Legendary rarity
can evolve now. Learned upgrades, power rank and rarity are preserved.
For this playtest, focus on finding the Spark, the third-upgrade message,
attack readability, and the feel of your chosen branch against crowds/bosses.
See PATCH-NOTES.md for the full change list.

LUNAR VOLLEY FROM 0.22.1
Twin Moons is now Lunar Volley. Each purchase adds one simultaneous Moon
Scythe, and you can keep selecting it for more crescents. Each blade retains
the existing 70% damage. Return Flight still follows your moving character.
Attack-frequency upgrades show the actual change in time between attacks;
choices that cannot improve a minimum interval are no longer offered.
For this playtest, check repeated Lunar Volley choices, returning groups of
scythes, and whether the upgrade cards clearly describe what changes.

POWER DELIVERY AND UPGRADES FROM 0.22.0
76 new ordinary upgrade cards improve your acquired powers. Waves, ice,
storms, seeds, fire strikes and sacred bolts now have distinct travel and
impact timing. Power damage uses the approved reference baselines with our
rarity scaling. The new Evolution system builds on those ordinary upgrades.
The quest journal places characters first and chapters on the right, with
room for future chapters. Hidden objectives still progress and reveal their
neighbors when completed. Existing saves and unlocks remain compatible.
For this playtest, focus on early power strength, sanctuary damage against
single enemies, dense-combat readability and the feel of ordinary upgrades.

THE LATE DESERT ONSLAUGHT
From fifteen minutes onward, reinforcements build continuously toward Talos.
Density settings rise to twice their previous level at 15:30, 2.5 times at
17:00 and three times at 19:00. Late recovery gaps no longer empty the desert.
Armored Vanguards have twice ordinary infantry Life and a warned short lunge.
Veteran Spellcasters have 80% more Life and fire wider volleys with shifting
gaps. Both retain ordinary walking speed and use existing animated pixel art.
Extra reinforcements account for loot scarcity and grant no extra Scrolls.
Talos still arrives at 20:00, independently of surviving enemies.
For this playtest, please check frame rate during the final five minutes,
especially at high Restless Host. Maximum-crowd performance remains unverified.

Enemies continue to strike immediately in close range, including during casts.
Fired projectiles persist after their source dies. Attack warnings retain their
clean boundaries, restrained fills and cast progress.

SHIELD PINCERS
At 8:20 and 16:30, two broad shield walls approach from above and below the
screen. Each wall is four rows deep. Break shields or defeat enemies to open
a route through the ranks. Their approach provides the warning; no ground
decals are added. These encounters replace nearby ordinary formation bursts
while champions, Closing Rings and Talos retain their independent schedules.

DESERT ANIMATIONS AND ATTACK WARNINGS
The desert's five enemy types, four champions and Talos now have drawn
movement, attack and death animations. Cleaner warnings distinguish each attack,
join curved spell paths, clarify safe ring openings and fit falling columns to
their danger lanes. Every enemy on both maps also has a visible close-range
melee attack, including ranged enemies and bosses. Enemy Life, existing special
attacks and encounter timing are unchanged.

THE ASHEN DUNES
Defeat the Stygian Warden on the Shores of Styx to unlock a second expedition
for every character. Existing recorded victories count. Choose the Ashen Dunes
in the sanctuary's Embark panel; the Shores remains available.

Explore a Greek desert of dry riverbeds, ruined courts and branching routes.
Five new enemy types and four champions guard a harder twenty-minute descent.
Ordinary enemies have more Life and deal 10% more damage. After the first
minute, the desert's extra enemy density rises to 15% by the third minute.
At twenty minutes, face Talos, the Last Sentinel, through three attack phases
and brief Overheated Core openings. The fight continues until victory or defeat.

ASHEN DUNES SCHEDULE
Start     Two exploration Power Scrolls
2:00      Spear Commander: first champion Power Scroll
4:00      First Closing Ring
6:40      Scorpion King: second champion Power Scroll
8:20      First Shield Pincer: four shield rows from above and below
10:00     Elite lamia: third champion Power Scroll
12:00     Second Closing Ring
14:00     Bronze Guardian: fourth champion Power Scroll
15:00     Late onslaught begins; tougher ordinary variants join reinforcements
16:30     Second Shield Pincer
19:00     Final Surge
20:00     Talos, the Last Sentinel

Each event follows its own clock, even while earlier enemies are still alive.
Collect the Scrolls yourself: two exploration rewards and four champion drops
still provide exactly six power choices. Your weapon keeps its separate upgrades.

Find two Buried Treasuries, three Broken Obelisks, the Vault of the Buried Sun
and two Oracles of the Dunes. Restore all three obelisks to unlock the guarded
vault. Oracle offerings cost 10 Life and grant a choice of Maximum Life or
pickup range for that run. These discoveries do not grant additional powers.
Chapter II adds thirteen achievements for exploration, champions and Talos.
Existing equipment, characters, talents and quest rewards are retained.

CONTROLS
WASD / arrows       Move
Space               Dodge (charges recharge over time)
B                   Toggle automatic / mouse aiming
E                   Interact with a nearby object
1 / 2 / 3 or click  Choose a power or passive
Tab                 Inspect your current build; close the overview
Escape              Pause; go back or close the current menu
I / T / O           Sanctuary equipment / talents / settings
Mouse wheel         Zoom the world or talent tree
Drag the tree       Pan talents
Home                Fit the whole talent tree
F8                  Save a screenshot
Alt+F4              Exit the game

Required Evolution choices cannot be closed with Escape or Tab.
In the Campfire, arrows or D-pad preview heroes; Enter or A selects.
In Results, Q / E changes tabs, arrows select entries and PgUp / PgDn changes
pages. Detail arrows reveal longer descriptions. C copies the report;
Continue or Enter returns to the sanctuary.

INDEPENDENT ENCOUNTERS AND CLOSING RINGS
Scheduled encounters follow their own timers. Champions, rings and the final
boss do not wait for earlier enemies to appear or die. On the Shores of Styx,
the Warden is due at fifteen minutes; unfinished encounters retain their
enemies and rewards. The Ashen Dunes uses the schedule above.
Waiting major attacks get a turn even in dense crowds; warning timing and the
Warden's attack rhythm are unchanged.

Undertow damages and slows enemies, then pushes ordinary enemies away from you.
Deep Undertow strengthens the outward push. Terrain and displacement immunities
still apply. Each Closing Ring begins entirely outside the screen as two
concentric circular ranks of shield skeletons, packed shoulder to shoulder.
They bend around solid scenery while keeping intact shield walls closed.
Rings and champion shield escorts stop before each other.
They advance into view; their approach is the warning, with no ground indicator
or close-range materialization. Break shields or defeat their owners in both
ranks to escape. Broken slots stay open. Unsafe terrain can delay a ring until
a complete offscreen approach fits. The Shores of Styx opportunities at three
and nine minutes remain separate, even if an earlier one is alive. The Ashen
Dunes has its own opportunities at four and twelve minutes.

OFFERINGS AND SPELLCASTER PROJECTILES
Demeter's Mercy restores 20 Life, up to your Maximum Life. Charon's Tithe,
Cursed Altar, Burial Trial and Fruit Tree each cost 10 Life; you must have more
than 10 Life to accept. Fruit still grants one run level.
Ricochet makes the Hoplite's third-attack thrown spear jump between enemies.
Each rank adds one jump. An Echo repeats direct damage, not those jumps.
Enemy spellcaster bolts have new coarse animated artwork and a short trail.

SCARCITY UPDATE
Equipment is much rarer and ground gear is half its previous size.
Sixteen new Unique and Legendary items add conditional effects for all four
heroes. Their icons use the same coarse 32-pixel treatment as existing helms.
Level-ups no longer heal. Other repeatable healing is small and limited;
hearts are rarer but still restore 15% Maximum Life before existing modifiers.
Find the Ambrosial Spring and choose either +0.1 Life per second or
+20 Maximum Life for this run. Neither choice restores Life immediately.
The spring has its own exploration marker and can be claimed only once.
Your weapon and the six Power Scroll opportunities are unchanged.

RESTLESS HOST UPDATE
The first minute keeps its previous spawn rate. The second minute ramps up
to twice as many ordinary enemy spawns. Restless Host adds five optional
difficulty ranks, each granting +10% spawn rate and +12% equipment rarity.
The crowd limit is now 360, or 540 with all five ranks.
Intact large skeleton shields block walking, dodges and blinks. Break a
shield or defeat its owner to escape a complete shield ring.
Stone Ward circles clockwise 50% faster, with 2/4/6 stones by rank and a
seventh from Wild Concord. Stones remain intact and hit on every separate
contact, with no target-count limit. Thornlash independently targets enemies;
each vine and its branches visibly connect their source to their targets.
Helm icons and basic arrows, spears and staff bolts have refreshed artwork.

COMBAT AND THE FINAL SURGE
Walking is 25% slower. Dodge, dash and blink movement is unchanged.
Eligible basic attacks, Powers and summon attacks can Echo once. Echoes begin
at 50% damage; several sources improve that same Echo instead of creating more.
Echo damage can scale without a maximum, but Echoes cannot Echo or repeat
statuses, damage over time, healing, resources, chains, splits or other procs.
Weapon and unconditional talent scaling are slower, so strong builds require
focused investment. Allied armies have no shared, per-source, wolf or hidden
population cap. Former summon-limit bonuses now maintain real Bound Shades;
fallen maintained allies reform after about four seconds.
The last minute is a continuous Final Surge. Its ordinary enemies grant 25%
of normal XP. The Warden has half its former health, but must perform a pattern
in each phase. Surviving the crowd does not restore your health when it arrives.

MOVEMENT AND MOON SCYTHE
You can walk through enemies except intact large shields, but vulnerable
contact can hurt you.
You now store one dodge charge. Its base recharge is 6 seconds; upgrades
can reduce recharge to a minimum of 3.5 seconds. Walking-speed bonuses
have diminishing returns, and temporary speed effects share a limit.
Moon Scythe's Return Flight follows you back as you move. Lunar Volley adds
one simultaneous crescent per purchase, each dealing 70% of its normal damage.

GEAR AND CRAFTING
Hover an item for details and stat comparisons.
Hold Alt while its tooltip is open to inspect it. Click dotted-underlined
terms to read their definitions; release Alt to return.
Right-click gear, or drag it into a matching slot, to equip it.
Hover an item and press L to lock it or F to favorite it.
Drag gear onto the forge anvil to choose a modifier and pay for a reroll.
Resolve any paid reroll by keeping the old modifier or accepting the new
one before embarking.
The forge has Reforge and Salvage tabs. Take the salvage hammer, then click
items to destroy them for obols. Esc or right-click puts the hammer away.
Legendary and Unique items require individual hammer confirmation.
Bulk salvage uses your collection filters across every page, protects
equipped/locked/favorite items and waiting forge results, and excludes
Legendary and Unique items. Check the item count and obol return first.

Browsing another hero's equipment does not change the hero you play.
All recovered gear enters a shared collection. Each character keeps a
separate loadout and can equip compatible items from that collection.
Change your active hero through the Campfire in the sanctuary.
Preview a hero, then choose Select. A pending Forge choice must be resolved.
Equipment and talents can be changed in the sanctuary.

DIFFICULTY AND BLESSING CHARGES
Use the golden light in the sanctuary to buy difficulty ranks for obols.
Plus buys a rank; minus refunds it. Higher difficulty improves equipment
rarity. Your chosen difficulty applies when you start an expedition.

The Blessing Altar sells permanent reroll, banish, and lock capacity for
each character. Those charges refill at the start of each run.
On blessing choices, press R to reroll, hold X and click to banish, or hold
L and click to reserve an offer for the next choice of the same kind:
the next level-up or the next Power Scroll. These actions require an
available charge. Opening the other kind of choice preserves the reservation.

PROGRESS AND FEEDBACK
To end an expedition and retain earned rewards, open the pause menu and
choose End Descent before exiting. Progress saves automatically; check the
Results save status if a disk-save problem is reported.

Results has Overview, Damage, Final Build and Loot tabs.
Click COPY REPORT or press C to copy the version, seed, damage breakdown and
your final build. Paste it alongside your notes when giving feedback.
Automatic sharing is optional; see Playtest data in Settings and the notes
above. A seed identifies a run; it is not a replay.

This is an early playtest. When reporting an issue, include what you were
doing, what you expected, a screenshot if possible, and how to reproduce it.

OTHER EXISTING FEATURES
This balance pass adds the shared Echo rule, uncapped armies and passive Bound
Shades. Keiana and Hecate's strongest permanent scaling routes were retuned,
and weapon damage, speed and range upgrades now require greater commitment.
Powers have 76 new behavior upgrades, offered only when your build can use them.
Level-up choices give acquired powers more room alongside weapons and passives.
Dash effects are passives. Glacial Trail no longer occupies a power slot.
Permanent Talents has a Back button; opening Tab starts on Powers each time.
Dodged enemy projectiles pass through you. Fruit Tree grants +1 Level.

Ember Fan now flares, rolls through changing flame shapes, and fades into embers.
Moon Scythe launches outward as a counterclockwise-spinning crescent, piercing
enemies along its path and stopping at solid obstacles.
Its damage, reach, and cooldown are unchanged.

Spell effects now have distinct pixel artwork. Cinder Trail leaves small flames
and fading embers, and Fault Line opens a branching crack across the ground.
Stone Ward rocks stay intact. Every third released Hoplite attack throws a spear.
Hover powers, passives, and weapon upgrades in the Tab menu for their details.

Collect six Power Scrolls to acquire up to six powers, with unlimited passives.
Your weapon has its own basic attack and upgrades, separate from those slots.
New fire, earth, ice, and close-range powers broaden the available builds.
Helms, hoods, and circlets use the new Head equipment slot.

Visit the Quest Pedestal in the sanctuary for Chapter I and a story page
for each hero. Progress tracks automatically, including hidden objectives.
The new Mastery pages reward focused builds and harder runs. Completing a
quest earns obols once, reveals neighboring quests, and permanently adds
+0.25% run XP for every character. Existing earned completions are kept.

The Shady Dealer sells six fully revealed items for permanent obols, with
a small chance of extremely rare gear. Stock rotates after a run lasting
at least two minutes with 40 kills (or a victory). Reopening the shop and
switching heroes keep the same offers. Purchases enter the shared collection.

Find Fruit Trees during your descent: sacrifice 10 current Life for one
run level, or resist for 20 extra Maximum Life this run without healing.
The sacrifice requires more than 10 Life. Each tree offers one choice.

Rime Ward now surrounds you with an icy bubble when ready and shatters
when it absorbs a hit. Menus have distinct illustrated pixel-art settings.

Dark character contact shadows, directional scenery shadows, colored light
around sanctuary sources, and original Warden soul-bolt projectile art.
Includes shared gear collections, permanent character leveling, coordinated
Shield Skeleton formations, and Whirl Bats with curved approaches.

The complete pixel-art overhaul: sanctuary and level scenery, characters,
enemies, summons, divine effects, portraits, equipment, and interface art.
Includes Keiana, Pan's animal and nature powers, expanded equipment and
crafting, keyword inspection, refundable difficulty ranks, permanent
blessing-charge capacity, and filling enemy attack warnings.
