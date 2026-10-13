# Concept campfire correction

The user confirmed the missing feature was the actual flame-and-log fire from
the approved v8 concept. The earlier UI integration incorrectly kept the older
stone-ring hearth. This replacement is integrated in the working game, in both
the lobby and Campfire character menu.

- [Log base source](Log-Base-Source.png)
- [Eight-pose flame source](Flame-Loop-Source.png)
- [Animation preview](Preview.html): self-contained, black background, pause and
  frame controls; native samples displayed at 2× and 4×.
- [Exact generation prompts](Generation-Prompts.txt)
- [Registration, dimensions and original hashes](Animation.json)

The built-in `image_gen` tool created both transparent PNGs using the approved
concept as reference. They remain unchanged; production uses registered source
rectangles and texel-center sampling. The log base is 59×17 logical pixels, the
flame 44×50, at eight poses/eight frames per second. Both game views share the
same art and animation clock. The final 0.9 flame pivot seats the fire five
logical pixels into the crossed logs; the saved actor anchors remain unchanged.
The menu uses a 112-unit-wide log base to approach the reference's proportions.

`Scripts/import_concept_campfire.py` imported only two new texture assets under
`/Game/Art/Campfire20261013`, with nearest filtering, no mipmaps and genuine alpha.
Ninety existing art/map packages were checked byte-for-byte during import;
no map was loaded or saved. Saved actor fields, transforms, attachments,
collision and interaction ownership are preserved. Effective sprite geometry
and material sampling are applied transiently at runtime.

The final Development Editor build passed. Rendered review
`Saved/Validation/UnifiedUI/CampfireConceptV8_02/Report.json` passed all 836 checks
with zero failures and captured 27 production screenshots, including eight
natural fire-pose observations in each view and the small-screen menu.
`CampfireConceptV8_01` retains the first captures that revealed a small flame/log
gap and undersized menu fire; the final pass corrects both.

The original 181 protected player/art files still match. Detailed visual notes
and build/import evidence are under
`Saved/Validation/Campfire-ConceptV8-20261013`. Captures are independent natural
pose observations, not a continuous video; this is a focused fire correction,
not an exhaustive game-wide visual sign-off or a rebuilt packaged release.
The HTML preview has static checks but could not be browser-tested because the
available browser tool reported no enabled browsers. Actual game renders were
reviewed separately.
