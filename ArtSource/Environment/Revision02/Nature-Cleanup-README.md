# Foliage correction, revision 02

The user's latest instruction is to darken or remove **any white pixels** in the
affected trees and brush. This supersedes the earlier preservation of pale
interior highlights for these seven foliage cells. The final pass darkens white,
pale cream and bright neutral paint across the whole affected sprite, not only
the border. It retains color ratios and local brightness variation, with no
alpha pixels removed. Darkening intentionally includes pale interior paint.

Only cells 0, 1, 6, 10, 11, 12 and 13 change. The other nine cells, including
grasses, reeds, flowers and separate stone assets, remain byte-identical. Original
atlas dimensions, UVs and anchors are unchanged. Four pixels of color padding
retain zero alpha and prevent filtering from reintroducing a matte fringe.

`Nature-Clean.png` is the final atlas. `Nature-Tree-Final-00.png` and `01.png` show
only the corrected trees; `Nature-Tree-Final-Zoom-00.png` and `01.png` are 4x
nearest-neighbor detail crops. The JSON report records the exact thresholds,
changed cells, remaining pale pixels and hashes. Earlier comparison images are
development evidence, not the final artwork.
