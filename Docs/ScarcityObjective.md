# Ambrosial Spring

One Ambrosial Spring is available at the start of every ordinary descent. It is
an exploration reward, separate from the two map Power Scrolls and four timed
scroll rewards. The spring appears six or more terrain chunks from spawn,
preferring a different exploration direction from both scrolls.

The player interacts with its visible focused prompt and chooses one gift:

- **A Lasting Drop:** +1 Life regeneration per second for the rest of this run.
  It grants no immediate healing.
- **A Deeper Vessel:** +20 Maximum Life for the rest of this run. Current Life
  stays unchanged.

The player may leave the menu and return without spending the opportunity.
Selecting either gift consumes the spring before reward application. It never
offers a power, consumes a scroll, changes a weapon, grants a run level, or
writes a permanent upgrade. Its used state remains visible on return.

## Placement and persistence

`RogueScarcityObjective.cpp` keeps one run-local logical record in the expedition,
independent of streamed presentation actors. Placement checks every segment of
a complete route from spawn through reserved central walkways and river bridges.
It tries unused directions and several distances; blocked candidates are retried
instead of placing a marker on locally clear but unreachable terrain.

The spring actor loads within 1,900 world units and unloads beyond 2,100. Destroyed
actors can be reconstructed without losing the location or consumed state.
Manual terrain rebasing uses the arena logical origin; genuine engine shifts
track the inverse origin offset. Expedition reset clears the gift for a new run.
Repeated initialization during an existing descent never clears a claim.

The spring uses the same smooth edge lane, icon separation and on-screen fade as
Power Scrolls. A reserved negative marker ID keeps it distinct from all scrolls.
Its icon is a small spring bowl with a thin yellow silhouette stroke. Existing scroll sizes,
yellow silhouette strokes and arrows are preserved. The local minimap also
marks the spring as a shrine, including its consumed state.

## Healing and art

Regeneration calls the shared exact fractional Life-restoration function with
the attribution `Objective.AmbrosialSpring`. It advances only while gameplay
is Playing and the hero is alive. Paused menus do not grant recovery; fractional
frame contributions are retained rather than individually rounded to tenths.

`RogueScarcityArt.h` holds measured art bounds and anchors for the original
`/Game/Art/Scarcity/T_AmbrosialSpring` asset. The prop uses the approved world
projection and existing imported-site shadows and focus halo. The choice menu
uses two centered cards and explicitly explains the run-only duration.

## Verification

`ProjectRogue.Scarcity.Objective*` contains native checks for initial reachable
placement across five seeds, unchanged six-scroll budget, no automatic reward,
cancel and duplicate input, both mutually exclusive choices, fractional recovery
at 60 and 120 frames per second, pause behavior, capacity without healing,
streaming reconstruction, both rebase paths, consumed-state preservation, run
reset, shared marker separation, visibility fade and state removal.

These are authored checks; execution results and packaged art review are recorded
in the milestone validation report after the integrated build is tested.

`Scripts/run_scarcity_visual.ps1` launches an isolated, unattended visual review
at a requested resolution and supports the packaged executable. Its eleven
captures cover four existing helm references beside all sixteen new named icons,
32/48/64-unit icon sizes, the smaller world equipment, three exploration markers,
the actual spring prop and focused prompt, both default and enlarged choice text,
the consumed spring, actual collection/equipped-helm tooltip/forge presentation,
and a new named item found through genuine deterministic dealer rotations.
The review does not modify the user's real inventory or save.
