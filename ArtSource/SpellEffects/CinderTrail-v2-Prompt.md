# Sparse Cinder Trail correction

Built-in image generation. The user supplied a direct reference of a thin ember trail with scattered small flames and requested lower intensity and frequency. This replaces the first runtime fire-patch atlas cell. Original outputs remain unchanged.

Use case: stylized-concept. ONE production pixel-art animation atlas on real transparent RGBA background for a SMALL QUIET CINDER TRAIL PATCH. The input image is the user's direct style and intensity reference. Follow its low sparse little orange flames over a thin dark-red ember smear. The previous implementation was rejected as a continuous towering wall of fire. This must be much smaller and less intense.
Canvas wide1536x512, four equal cells in ONE horizontal row. Each cell is the SAME compact ground patch at a different age, same scale and centered pivot. Do not draw a whole long trail: game will place single cells farther apart behind moving feet.
Cell1: a very low narrow smoldering dark-maroon patch, with TWO tiny orange/yellow licking flames separated by dark space and a few pinprick embers.
Cell2: same patch and same flame height, one little tongue leans left and one leans right; mostly dim red embers.
Cell3: mostly the burgundy/red ember smear with only ONE tiny orange flame, no smoke.
Cell4: dying scattered dark-red coals with one dim orange speck, no flame.
Composition: every cell footprint fits x12%..88% of its cell and y42%..67% of canvas. Preserve at least15% transparent gutters between cells. Slightly elevated50degree game view, flames upright; ground smear a narrow horizontal irregular ellipse. Maximum flame height approximatelyone-third patch width, predominantly ember-ground rather than flames. Native48x20 pixel appearance enlarged with nearest sampling: coarse deliberate pixel clusters, NO glossy high-resolution detail, smooth bloom, yellow mass, rocks, brazier, volcanic coal heap, smoke, container, outline frame, UI, text or scenery. Keep reference's restrained red-orange-yellow palette and delicate separated little flame accents. Background must be genuinely alpha transparent, not black painted background, no checkerboard.
