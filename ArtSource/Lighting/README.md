# Lighting reference and implementation

`Shadow-Reference.jpg` is the user's supplied reference, preserved without
modification. Its compact dark oval character shadows are the grounding target;
the image is not imported into the production game.

Lighting is authored in code and material graphs. No source sprite or texture
was repainted. `Scripts/import_stylized_lighting.py` wraps existing material
color outputs while preserving their alpha, animation atlas and clipping logic.
It produces two original analytic shadow materials and a per-world parameter
collection. Existing prop alpha silhouettes provide directional scenery shadows.

The first eight light slots are persistent scenery sources; four additional
slots are short, coalesced combat pulses. Dark reference-style actor ovals share
one instanced mesh renderer. Existing environment shadow meshes are reused.
`rogue.Lighting.Enabled 0` restores the old presentation for paired review.

See `Docs/Validation-Lighting.md` for actual validation results and limitations.

`Review/Sanctuary-Before.png` and `Review/Sanctuary-After.png` are unchanged
captures from the final paired review. `Review/Boss-Earlier.png` preserves the
earlier gold-dot projectile appearance; `Review/Boss-Updated.png` shows the
new soul-bolt art and darker shadows. The boss images come from successive
reviews, so use the final report's controlled pairs for performance comparisons.
