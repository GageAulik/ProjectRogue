# Illustrated talent trees and collection filters

The four equipped panels in the sanctuary now filter the collection by weapon, armor, boots or amulet. Empty slots work too. Clicking the active category returns to all slots. Category changes return to the first page and retain rarity, favorites and sorting. They do not equip or modify items.

Each character has sixty square illustrated talent icons. Learned icons retain their class colors and bronze edges; locked icons are desaturated. Rank badges and keystone emblems remain visible, and the selected talent has a larger illustration beside its name and a fixed description panel. All existing prerequisites, costs, specializations, save IDs and allocation limits are unchanged.

The graph uses compact display spacing. Overview/Home fits all sixty nodes; F focuses the selected node. Dragging, arrows, mouse-wheel zoom, route shortcuts and Q/R browsing remain supported. Nodes and their click targets are only drawn when their complete frames fit inside the graph viewport.

Each tree has an original, deliberately out-of-focus backdrop: a bronze/crimson battlefield for the Hoplite, a violet/blue sanctuary for Hecate, and a forest-green/teal grove for Atalanta. The bitmap artwork was generated outside Unreal and imported whole. Runtime materials only desaturate locked icons; they do not create the illustrations.

Blessing illustrations are clipped to the interior of their diamond frames. Headers, descriptions, dividers and accept buttons have consistent inset margins that avoid the decorative border.

## Art sources

- `ArtSource/UI/TalentHoplite.png`, `TalentHecate.png`, `TalentAtalanta.png`: three 8×8 atlases, sixty mapped icons and four unused cells each.
- `ArtSource/UI/TreeHoplite.png`, `TreeHecate.png`, `TreeAtalanta.png`: three blurred landscape backdrops.
- `ArtSource/UI/TalentArtPlan.json`: every stable talent ID, name, subject and atlas location.
- `ArtSource/UI/talent-art-provenance.json`: built-in image generation prompts, original output locations and workspace copies.

The importer is `Scripts/build_ui_art.py`. New textures and immutable locked-state materials live under `/Game/Art/UI` and are included in the packaged game.

## Focused validation

`-RogueUIPolish -unattended` enables a short rendered validation with an explicit in-memory profile. `-RogueUIScale=1.35` selects enlarged text, and `-RogueUILabel=Name` selects a report folder under `Saved/Validation/UIPolish`.

It exercises all four category filters, empty equipped slots, combined filters, pagination reset, toggle-to-all behavior, guards in forge/run inspection, all 180 icon mappings, full and focused trees, locked keystones and long Hades cards. It records screenshots and checks that existing player saves and preferences retain their original bytes. It grants test inventory and legally purchases talents using test currency, so its results are functional/visual evidence rather than balance evidence.
