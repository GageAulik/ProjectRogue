# Spell-effect production sources

- `MoonScythe-Animation.png`: eight drawn poses around a fixed horizontal oval, 1536x1024 RGBA, 4x2 grid. Changes the arc itself rather than spinning the same image. The original generated alignment study is retained as `MoonScythe-Animation-Revision01.png`. Both full built-in prompts are in [MoonScythe-Animation-Prompt.md](MoonScythe-Animation-Prompt.md). Final source SHA-256: `928b84ff778b3fc8fe9ecd79a2feb380c91f4e51dbcb35f32ddfba4ca89273aa`.
- `MoonScythe.png`: the user's exact 1536x1024 RGBA crescent attachment, copied unchanged. Runtime rotation and translation animate this existing art; no replacement image was generated. Measured crop: x224, y232, width1112, height560. Source SHA-256: `dea7241d8b67ad033b3d20d1d71b367d5a4834aa06f2b02b410e9678037fec24`.
- `EmberFan-Animation.png`: six-frame 3×2 RGBA atlas, 1536×1024, animating the user's approved fire cone. This supersedes the static Ember Fan atlas cell. Full built-in generation prompts are in [EmberFan-Animation-Prompt.md](EmberFan-Animation-Prompt.md); sources remain unchanged.

Generated with the built-in image tool. Exact prompts are preserved in [GenerationPrompt.md](GenerationPrompt.md), [FaultLine-v2-Prompt.md](FaultLine-v2-Prompt.md), and [CinderTrail-v2-Prompt.md](CinderTrail-v2-Prompt.md). All generated PNGs remain unchanged; runtime material sampling controls pixel scale, alpha, animation and measured atlas regions.

- SpellEffects.png: eight-cell RGBA atlas, 1774x887. The original first fissure and fire-patch cells are retained for provenance but no longer used.
- FaultLine-v2.png: separate horizontal branching fissure, 1536x1024, following the user's rejection of the stretched first runtime version.
- CinderTrail-v2.png: four-frame sparse flame-to-ember animation, 2172x724, following the user's direct low-intensity reference. Frame rectangles keep one shared footprint and preserve the original PNG.

The [approved effect concepts](../Concepts/SpellEffects-20260915/README.md) establish visual identities. The user's later Fault Line and Cinder Trail corrections supersede the corresponding first runtime attempts. Actual game captures and runtime validation are tracked separately in [SpellcraftMilestone.md](../../Docs/SpellcraftMilestone.md).
