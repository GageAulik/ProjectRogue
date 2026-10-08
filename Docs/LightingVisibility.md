# Viewport lighting visibility — October 8, 2026

The old lighting pool admitted every source within `2400 + radius` units of the
player, then kept eight by distance divided by radius squared and intensity.
Flame art stayed visible, but illumination could be completely absent until a
source gained a slot on approach. A production trial boundary alone has twelve
candles. Later chapter materials also contained copies of the twelve-total-slot
receiver, which must migrate with the runtime.

The presentation pool now has at most 32 persistent emitters and the unchanged
four optional impact flashes. Persistent eligibility follows the constrained
orthographic viewport and the projected ground influence, with a 120-world-unit
preload margin. Player distance no longer ranks visible lights. If more than 32
eligible sources compete, visible influence takes precedence over preloading,
then intensity and visible area determine importance. Retained sources receive
20% hysteresis; replacements fade out/in over 180 ms instead of switching
instantly. Hidden, destroyed or wholly offscreen sources release their slots.
Visible art can continue animating beyond the old animation-distance shortcut.

`Scripts/import_stylized_lighting.py` appends MPC parameters without replacing
existing parameter identities, updates the shared receivers and expands the
existing Crossroads, Scarcity, Evolution, Dunes and Causeway receiver loops while
preserving their sampling, alpha and color tuning. Their source importers read
the collection's light count so a later art import cannot restore the old limit.
Each shader skips zero-intensity slots and rejects pixels outside the light's
square footprint before computing distance and falloff.

The first four-map rendered audit exposed a separate Causeway omission: all 73
of its stone, water and mist components used newer standalone environment graphs
with no lighting receiver at all. `Scripts/import_causeway_lighting.py` adds
actual receivers to Stone, Masonry, Water and Mist without replacing their color,
alpha, sampling, animated currents or instancing. No-source color remains exactly
the old base color. These receivers use full three-dimensional light distance,
so deck torches do not brighten the river and mist hundreds of units below.
Both the shared lighting importer and the Causeway environment importer invoke
this targeted integration to preserve it across later imports.

The worst-case receiver budget rises from 12 to 36 uniform light entries. This
remains bounded, with no hardware shadowed point lights, but is not a claim of
unchanged GPU cost. The paired audit records wall-clock frame intervals including
render/presentation work, not isolated GPU timings or full moving combat cost.

Validation added:

- `ProjectRogue.Lighting.ViewportEntryAndStableOverload` covers all twelve edge
  candles plus eight inner emitters at minimum/default/maximum zoom and 4:3,
  16:9 and 21:9; preload, offscreen competition, stable overload fades, hidden
  and destroyed sources, and world rebasing.
- Existing lifecycle tests continue to cover impact coalescing, expiry, disabled
  lighting and the shared hard cap.
- `-RogueLightingAudit -RogueLightingViewportAudit` uses an isolated transient
  profile and the actual sanctuary, Shores, Dunes and Causeway ground materials,
  with twelve real imported perimeter props. It captures before/after pairs,
  checks each visible emitter has a light slot, records material parameters and
  performs the balanced disabled/enabled/enabled/disabled timing sequence.
  Every sample waits at least three seconds and for pending shaders, followed
  by sixty warmup frames, so first-use compilation cannot hide a fixture's art.

The final editor compilation and material imports succeeded. Six native lighting
tests passed; the final four-map capture recorded 256 assertion passes and zero
failures, including all 73 Causeway ground receivers. The paired wall-clock
timings varied substantially and do not establish a moving-combat GPU budget.
Evidence and eight screenshots are linked from
`Saved/Validation/UIAlignment-20261007/Review.html`.
Camera settings, interaction/activation distances, encounter triggers, item
collection and other proximity-based gameplay are unchanged.
