# Ember Fan animation

This animation is part of [0.16.2-spellmotion](SpellMotionMilestone.md), together with the launched Moon Scythe.

The exact approved reference is retained at `ArtSource/Concepts/SpellEffects-20260915/EmberFan.png`. The user's original generated-image path was normalized from `/C:/...` to `C:/...`; its hash matches that preserved concept.

The built-in image-generation tool produced the six-frame atlas at [EmberFan-Animation.png](../ArtSource/SpellEffects/EmberFan-Animation.png). Both complete prompts, including the alignment refinement, are preserved in [EmberFan-Animation-Prompt.md](../ArtSource/SpellEffects/EmberFan-Animation-Prompt.md). The final source SHA-256 is `874adc6e874f182472de38d99939a76970ad7ba0a41a744862e4563288d90c89`.

Frames play ignition, flare, changing flame tongues, breakup, and embers over the existing 0.42-second effect. Damage, range, and cooldown are unchanged. Material sampling uses nearest-neighbor pixels and real alpha. Measured row crops keep the cast tip stationary: local X24, Y120 for the upper row and Y73 for the lower row, 480x420 pixels each. Row stride is 512 and column stride is 512 in the 1536x1024 source. Crops may include empty gutter but no neighboring frame artwork.

The animation remains anchored to the captured cast origin and aim, pauses with gameplay, translates during world rebasing, and resets to its first frame on renderer reuse. A native regression covers playback, pause, expiry, and pooled reuse. The real-cast render audit captures 25 frames at 30 fps and distinguishes the acquisition flash from the actual power cast. Final results and preview links are recorded in the milestone document.
