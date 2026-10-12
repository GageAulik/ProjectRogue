# Orthographic structural guides

These are inspection and image-generation scaffolds, not production artwork.
`build_geometry_guides.py` recreates six transparent flat-shaded cutouts and their
world-space/projected geometry JSON using the actual lobby camera basis. It
writes only in this directory and does not modify the existing source images.
Requires Pillow and NumPy.

The Campfire and natural Grotto boxing experiments are **rejected for production**
at the user's direction. Preserve the original Campfire artwork. Natural flame,
rock, cavern and other organic silhouettes must retain their natural shapes.
The camera projection requirement applies to straight architectural edges.
The rejected guides remain only as historical inspection experiments.

For the remaining architectural guides, use `*-GeometryGuide.png` as the
**primary image edit target**. Supply the matching
`../*-Source.png` as a secondary reference for materials, carving, books, weapons,
cloth, damage and ornament. Preserve the guide's structural corners and straight
parallel edges. Replace the flat colors with the source's style while retaining
its exact geometry. Do not transfer the secondary reference's shallow perspective.

Ground X and Y axes project to absolute acute angles of **37.45371956 degrees**.
Vertical world edges remain vertical. Equal-height structural edges are parallel;
there is no vanishing point. Cloth triangles and broken stone tips intentionally
have diagonal world-space edges, so those decorative edges have other slopes.
All top/front/side corners come from the same orthographic 3D projection, and
canvas fitting uses one uniform scale. The JSON records the complete visible
face vertices and verifies every edge aligned to a world axis.

Keep the full object and transparent gutter. The plain shape and flat lighting
are structural guidance; they do not prescribe the final texture or palette.

`build_campfire_guide.py` additionally creates a 2048×1024 atlas with eight
512×512 cells. Its stone centers follow a true world-space circle of radius 0.7,
which projects to an ellipse with height/width 0.7660444431. Two crossed log
cuboids follow the world X/Y axes. Every cell has the same exact stone/log pixels,
camera scale and foot anchor; only the eight orange flame silhouettes change.
This atlas experiment is rejected for production; it must not replace or restyle
the approved original Campfire. Its mathematical measurements remain diagnostic.
