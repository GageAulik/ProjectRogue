# Wayfarer artwork

Generated with the built-in ImageGen tool. Whole original PNGs were copied into this folder without pixel conversion, recoloring, resizing, background removal, or splitting. Unreal samples measured atlas regions. Motion, relic, HUD and effect sheets retain their original transparent alpha; the talent and backdrop images are intentionally opaque.

## Final files and art briefs

The following briefs summarize the generation instructions and corrections; the exact final talent correction is recorded in `TalentWolf-final-edit-prompt.txt`.

- `WolfMotion.png`: 20 animation poses in four columns and five rows. A natural quadrupedal gray wolf with amber eyes and a red leather/bronze collar. The teeth grip the leather handle of a rigid straight sword, with blade, hilt and pommel aligned on one axis. No humanoid pose, blade biting, curved blade, floating weapon or scenery. Dark Greek fantasy pixel illustration, genuine transparency. Idle and hit poses on row one; running, sword attack, death and dodge sequences on successive rows. Generated original: `exec-a48c2d73-b0fe-453a-ad48-7928e6e00f44.png`.
- `WolfRelics.png`: matching wolf portrait and three distinct straight sword item images. The portrait holds the sword by its handle, with the guard outside the jaw and a continuous straight centerline. Ordinary steel/bronze, unique silver/amber wolf detail, legendary black/red runes. Four separate illustrations on genuine transparency. Generated original: `exec-d4f85446-b7e7-4b6e-b2eb-2312fed00026.png`.
- `TalentWolf.png`: 64 square dark navy, silver and bronze Greek wolf/sword talent images in an eight by eight atlas. Fangs, paws, moon, movement, defense, blood and exile motifs; no text. Sword-carrying wolves grip the handle. Five problematic frontal portraits were replaced with weapon, paw, collar and moon symbols. Generated original: `exec-49b6ca5a-c33e-4383-a232-52098c656940.png`.
- `TreeWolf.png`: a deeply defocused blue/silver moonlit forest with ruined Greek stonework, subdued contrast to support a large talent graph. Generated original: `exec-cd3b5bf7-f491-4c4e-b9f3-f6bddd74f7e4.png`.
- `WayfarerSymbols.png`: thin bronze/silver bottom HUD with transparent health and dodge troughs and central portrait opening; circular minimap frame, small timer ornament, red and amber fill strips, lightning/shrine/heart/magnet/player/gear symbols. Genuine transparent empty regions; no rectangular background. Generated original: `exec-0a7e2b5b-1b84-4ccf-8704-d24a6b938282.png`.
- `WayfarerEffects.png`: eight fantasy pixel effect frames, four columns by two rows. Four silver/bronze sword-swipe crescents facing right, then four upright golden lightning strike frames. Consistent frame scale, empty transparent gutters, no text or scenery. Generated original: `exec-6d1e9e5c-ee6b-4bd8-8d2a-41d8a7353349.png`.

The latest user-provided wolf reference establishes posture, straight sword geometry and handle grip. The final characters and equipment retain the game's own gray/silver/bronze design.

## Import and regions

`Scripts/import_wayfarer_art.py` verifies native alpha and source hashes, imports all six whole textures into `/Game/Art/Wayfarer`, and creates the muted talent material. Its report is `Saved/WayfarerArtImport.json`. `RogueWolfFrames.inl` stores measured silhouettes and anchors; `RogueItemArt.h` stores item regions; `RogueUIArt.cpp`, `RogueWayfarerHUD.cpp` and `RogueCombatArt.h` consume portrait, UI and VFX regions.
