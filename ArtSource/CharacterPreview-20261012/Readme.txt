CHARACTER ANIMATION PREVIEW - OCTOBER 12, 2026

Open Character-Preview.html. This is a self-contained offline review with all
art embedded. It does not require installation, a server, or the game.

Atalanta, Hecate, Hoplite and Keiana each have four drawn poses for Idle, Move,
Attack, Dodge, Hit and Death: 96 displayed poses total. Use the animation tabs,
speed, scale, pause, frame slider and character filmstrips. Light and dark
backgrounds make transparency edges easy to inspect. This is one facing
direction with representative review timing, not a complete production rig.

CURRENT REVISIONS
Keiana now has a longer angular muzzle, smaller ears, heavier shaggy shoulders,
a dark leather strap, a straight low tail and a torso-length greatsword. The
wide final sheet preserves her roughly 33-pixel body while extending the blade. Atalanta's braid follows gravity in the bow sequence
and idle. Her third attack pose also has a corrected horizontal body anchor
to prevent a sideways snap. Hoplite's move, attack, dodge and hit sequences were regenerated as separate
four-pose strips to correct broken or duplicate shafts, head intersections,
missing spear tips and inconsistent grips. The user preferred these regenerated
sequences. The revised strips override those rows in the older full sheet.

All artwork was made with the built-in image-generation tool. Previous versions,
targeted repairs and exact prompts are preserved. Prompts.txt collects prompts;
individual prompt files remain beside the corresponding source art.

Poses are isolated using measured connected-component ownership spans, not
fixed rectangular cell cuts. The viewer samples on an integer logical grid,
then enlarges crisply. Separate sheet resolutions are registered to preserve
body size. Approximate standing heights: Atalanta 43 logical pixels, Hoplite 40,
Hecate 38-42 including staff, Keiana 33. Crouches and lunges retain their natural
height changes. Alpha at or below 160 is rejected only in preview buffers;
surviving pixels are opaque. Original PNGs are unchanged. Ground anchors are
authored per pose/sequence; Hecate's feet remain suspended. No body warping or
artificial bob animation is synthesized by the viewer.

The reference video has roughly 3 screen pixels per character pixel at 1920x1080,
with approximate humanoid silhouettes 119-132 screen pixels high. These are
screen measurements, not extracted native sprites or exact PPI. The preview
is a scale study, not a validated engine capture.

The user approved this final preview on October 12, 2026. These exact approved
sources are frozen and packed under ArtSource/Characters-20261012 and imported
into Content/Art/Characters20261012. Gameplay, Campfire and portraits now use the
new art. Engine verification covers all 96 poses and mirrored facing, combat
timing and in-engine scale. The camera and stable identities are unchanged;
Keiana remains StyxWolf. See Docs/ApprovedCharacters-20261012.md for completed
integration and validation evidence. Play-Working.bat launches the updated
working project; older packaged releases are unchanged.

Review.html is the editable viewer template. prepare_review.py packages metadata
and embeds the original PNGs into Character-Preview.html. Pose measurements and
Preview-Registration.json record source hashes, masks, scale and body anchors.

Latest idle correction: Atalanta-Idle-Revision.png overrides the old idle row.
Four subtle poses have a shorter, slimmer braid, visible quiver and stable
body/foot registration at0.068logical/source, about43logical pixels tall.
The user-visible stale preview tab was refreshed with all latest artwork.
