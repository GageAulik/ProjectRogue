# Approved concept native structural surfaces

These new surfaces are authored directly on their production pixel grids by
[approved_concept_native_geometry.py](../../../Scripts/approved_concept_native_geometry.py).
The script reads only scalar color samples from the unchanged approved concept;
it does not crop, repaint or reduce that generated artwork into production.
No reference-game pixels are used. Existing fire source/atlas hashes are checked
before and after every run.

[Native-Art-Manifest.json](Native-Art-Manifest.json) records native dimensions,
hashes, palette samples, physical UVs and the import contract:

| Texture asset under `/Game/Art/LobbyRestart/ApprovedConcept` | Native size | Physical mapping |
|---|---:|---|
| `T_ApprovedPaving64` | 64 × 64 | Wrap on a 150-world-unit square tile |
| `T_ApprovedStoneFaces64` | 64 × 64 | Wrap on physical mesh face coordinates |
| `T_ApprovedMosaic192` | 192 × 192 | Clamp on a flush 398-world-unit square |
| `T_ApprovedMosaicMask192` | 192 × 192 | Clamp on the same square; white inlay / black paving |

Use `AtlasTexture`, nearest filtering, no mipmaps, retained sRGB for color and
opaque physical structure. The mask uses `InlayMaskTexture`, binary 0/255 values
and sRGB disabled. The native source palette is dark; runtime material grading
and actual directional face values are owned by the implementation and require
real screenshot comparison. Geometry supplies wall depth, stair rises, column bases and the
floor footprint. These face textures contain no painted isometric perspective.

Revision 02 follows review of actual FullArt02 screenshots. Paving uses larger
worn blue slate slabs. StoneFaces64 contains broad monolithic patches, coarse
chips and sparse cracks, with no repeated painted brick courses across shafts.
The trident and organic paired laurels are approximately 32% larger than the
first texture revision. The thinner, quieter meander border retains square
physical alignment. Surface chips do not represent structural edge traces.

The mosaic's native base is authored as large blue paving rather than a black
micro-tesserae carpet. To preserve exact in-game floor phase and grade, the
material must sample the actual world-XY paving background with its floor
grading and local illumination wherever the inlay mask is black. Only white
mask pixels use the quieter mosaic art and its separate inlay grading. Do not
multiply the blue floor background by the dimmer ornament emission value.

Mosaic UVs are `U=worldX/side+0.5`, `V=0.5-worldY/side`, relative to its center.
The square mesh stays at world yaw zero. Its three-pronged trident points along
positive U and V in the raw top-down texture, which projects upward under the
retained camera. Laurel branches and Greek-key tesserae remain flat color inlay.
The 398/192 mosaic texel pitch is recorded separately from the common 2.34375
billboard/paving density; there is no anisotropic stretch.

[Native-Geometry-Specification.json](Native-Geometry-Specification.json) supplies
the analytic -50-degree/-45-degree camera basis and geometry conventions.
[Rigid-Prop-Calibration192x224.png](Rigid-Prop-Calibration192x224.png) is a true
alpha construction guide for generator input, not a production prop. Its
[coordinates and ground anchor](Rigid-Prop-Calibration192x224.json) distinguish
the ground center from the projected front-base alpha bottom.

Review output is under
`Saved/Validation/ApprovedConcept-20261009/NativeSurfaces02`: native contact sheet,
clean projected mosaic, separate traces and scalar/UV validation. Guide
projection and endpoint rounding are mathematical construction evidence, not
manual measurements of generated artwork or in-engine acceptance. Fresh runtime
camera, lighting, footprint and walking verification remain required.
The previous textures, generator and manifest are retained in that evidence
folder's `Before` directory. No reference or generated artwork was repainted;
production drawing occurs directly at 64/192 native pixels.
