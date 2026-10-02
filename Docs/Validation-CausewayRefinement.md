# Mourning Causeway refinement validation

Date: 2026-10-01. This validates the current refinement source and editor assets; the existing `0.25.0-causeway` playable archive has not been repackaged with these changes.

## Changes and cause

Causeway enemies use a different visible body component from the earlier chapters. Health bars and ground shadows previously inspected the earlier components, which are hidden on this roster. Both systems now select the actual visible body. Causeway overhead positions use the standing sprite's occupied top rather than the padded animation canvas, so bars remain stable between poses and the boss bar remains separate from the boss interface.

The bridge now has continuous raised parapets, coping, corner returns, a thick underside, piers and arches. Its boundaries come from the complete playable floor outline before streaming divides it into chunks, avoiding internal walls at court and chunk joins. Foreground coping is lower to preserve visibility of actors and hostile warnings against the edge. The architecture has no collision; existing movement boundaries remain authoritative.

New Causeway-only materials provide worn limestone, shaded masonry, deep jade water and drifting mist. A new original stone source is sampled on a 64-cell grid with nearest filtering. Logical world coordinates keep the materials aligned during world rebasing. Existing Greek ruins are reused below the bridge. The camera and earlier chapters' environment materials were not changed.

## Automated evidence

- Editor target: `Saved/Validation/CausewayRefinement/Build05.log` — successful. An existing potentially uninitialized `Top` warning in `RogueArtPreviewAudit.cpp` is outside this change.
- Native run: `Saved/Validation/MourningCauseway/Runs/RefinementNative03/Report/index.json` — 27 passed, zero failed, zero warnings.
- Native coverage includes visible-body selection, health/lifetime, hidden and dead actors, summon pool reuse, shadow grounding, all Causeway roster anchors across poses and rebase, continuous architecture, streaming joins, objective routes, chapter isolation, schedule independence, two chalices, progression and reward behavior.
- Final visual runs: `Refinement1600-03` at 1600×900 and `Refinement1920-01` at 1920×1080 — both passed, 47 original captures each (94 total). Each has a `Report.json` under its `User/Saved/Validation/MourningCauseway/Visual/<run>` directory. Both completed with zero fixture failures and passing screenshot pixel checks.
- `PixelChecks.json` in each final visual directory checks actual compact bar fill and border pixels. All 18 roster scenes require every projected bar. Six mixed-crowd scenes require at least 80% of projected bars and representation of ordinary, champion and boss roles. The tight boundary probe requires both small enemy bars. Other scenes report overlap without asserting that every bar is unobstructed.
- Runtime fixture checks also verify the imported masonry material supports instancing, the reusable block mesh is under cooked game content, and decorative architecture has no collision.
- Screenshot pixel coverage: 220/232 projected bars at 1600×900 and 222/232 at 1920×1080; all required roster, mixed-crowd and boundary probes passed. The remaining overlaps occur in scenes that report coverage without requiring every projected bar to be unobstructed.

## Visual review

The capture set contains all 17 Causeway enemy types in idle, warning and release samples; both chalices; the procession; dense experience drops; the brazier; and the final crowd. Additional scenes cover both bridge sides, court transitions, end caps, intentional breaks, chunk joins, damaged mixed crowds, two short movement samples, a streaming revisit, a world rebase, and actors with a real hostile warning at the legal foreground boundary.

Manual inspection confirms connected masonry and coping at courts, ends and breaks, visible piers and arches over the water, and stable floor and wall alignment after revisit and rebase. The foreground edge exposes the hero, small enemies and the warning fill. The water-level broken column is visible and subdued; the distant reused arch was not visible in the sampled manual geometry views.

The review provides matched before/after images and both complete galleries:

- `Saved/Validation/CausewayRefinement/Review.html`

Initial failed evidence is retained. Earlier captures exposed a missing instanced-material flag, padded boss-bar positioning, a too-high foreground rail and a crowd fixture with the boss outside its framing. Those issues were corrected before the final runs.

## Performance and limits

Architecture uses four instanced mesh groups per occupied chunk instead of a separate component for each stone. Reports record component counts, instance counts, material identities, bounds and 16 synchronous scenery-refresh samples per scene. They also record viewport frame intervals.

These are isolated editor fixtures with transient profiles, mostly frozen actors and uncontrolled desktop load. The short movement samples and still images do not establish sustained live-combat FPS, GPU cost, continuous animation quality or a complete expedition playtest. No comparable historical frame-time baseline was collected, so no performance improvement is claimed. The existing playable ZIP was not launched or changed.
