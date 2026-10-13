LOBBY BACKGROUND TEXTURE REVIEW

Open Review.html locally. It needs no build step or network connection.
Approved source images resolve from ../Asymmetric-Layers-20261010/.
The candidate resolves from Background-Remade.png beside Review.html and is
retried every five seconds until present. Reload remake refreshes it afterward.

The page compares the exact original background and candidate in the same
896 x 504 logical frame. The current source is 1672 x 941 RGB. Native density
is 3 world units per logical pixel. Camera reference is orthographic pitch -50,
yaw -45, overview width 2688, gameplay width 1500, aspect 16:9.

The embedded Layout-v6.json snapshot supplies the existing prop crops, sizes,
foot coordinates, pivots, horizontal facing and player reference. Props are
sampled to their rounded logical dimensions with browser nearest sampling.
Existing explicit zIndex values are used; other layers follow the approved
preview formula 1000 + round(foot_y * 10). This keeps the mirror behind the
Golden Light shaft. The saved GoldenGround and GoldenRay PNGs are static
previews of the original materials, not newly authored effects.

Controls: props, player, candidate 896 x 504 logical sampling, full-source
candidate display, fit/native room scale, three matched detail regions and
a background-only opacity alignment slider. Both views use identical scale.
The source original stays in its full-detail sampling mode for comparison.
Detail regions are displayed at exactly 3.84 CSS pixels per logical pixel:
1920 / 1500 * 3, matching the 1920-wide gameplay camera view at 100% browser
zoom. Narrow panels scroll horizontally rather than reducing this scale.
An optional boundary overlay uses the unchanged FLOOR_SOURCE and STATIC_SOURCE
traces from Scripts/build_asymmetric_lobby_layout.py. It marks the floor and
five masonry contacts; it does not claim a generated image passes alignment.

All image operations occur on browser canvases for display only. No image
source is edited or exported. The candidate remains unchanged. A dimension
warning appears when it differs from 1672 x 941; the review maps it to the
existing logical frame without claiming exact alignment.

Static art review only. It is not an engine render, camera certification,
implementation, approval, or proof of runtime lighting/occlusion correctness.
