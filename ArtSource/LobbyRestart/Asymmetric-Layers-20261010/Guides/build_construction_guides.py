"""Create mathematical structure guides only; never reads or changes source art.

The SVG and PNG share the same projected vertices. PNG rasterization introduces
subpixel sampling, while SVG coordinates retain the analytic construction.
"""
from __future__ import annotations

import json
import math
from pathlib import Path
from xml.sax.saxutils import escape

from PIL import Image, ImageDraw


OUT = Path(__file__).resolve().parent
CANVAS = 1280
MARGIN = 100
GROUND = math.sin(math.radians(50.0))
BACKGROUND = "#14181f"
OUTLINE = "#d3d7dc"


def projected(p):
    x, y, z = p
    return (x - y, GROUND * (x + y) - z)


def depth(p):
    return p[0] + p[1] + 2 * GROUND * p[2]


class Guide:
    def __init__(self, name):
        self.name = name
        self.faces = []
        self.edges = []
        self.box_count = 0

    def face(self, points, color, bias=0.0, stroke=OUTLINE):
        self.faces.append({"points": points, "color": color,
                           "depth": sum(map(depth, points)) / len(points) + bias,
                           "stroke": stroke})

    def box(self, x0, y0, z0, x1, y1, z1, shades=None):
        """Visible positive-X/positive-Y faces and top of an axis-aligned cuboid."""
        shades = shades or ("#707780", "#515963", "#929aa4")
        self.box_count += 1
        self.face([(x1,y0,z0),(x1,y1,z0),(x1,y1,z1),(x1,y0,z1)], shades[0])
        self.face([(x0,y1,z0),(x1,y1,z0),(x1,y1,z1),(x0,y1,z1)], shades[1])
        self.face([(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)], shades[2])
        for z in (z0, z1):
            self.edges.extend([
                ((x0,y0,z),(x1,y0,z)), ((x0,y1,z),(x1,y1,z)),
                ((x0,y0,z),(x0,y1,z)), ((x1,y0,z),(x1,y1,z))])

    def save(self):
        projected_faces = [[projected(p) for p in f["points"]] for f in self.faces]
        all_points = [p for poly in projected_faces for p in poly]
        min_x = min(p[0] for p in all_points)
        max_x = max(p[0] for p in all_points)
        min_y = min(p[1] for p in all_points)
        max_y = max(p[1] for p in all_points)
        scale = min((CANVAS-2*MARGIN)/(max_x-min_x),
                    (CANVAS-2*MARGIN)/(max_y-min_y))
        offset_x = CANVAS/2 - scale*(min_x+max_x)/2
        offset_y = CANVAS/2 - scale*(min_y+max_y)/2

        def screen(p):
            a, b = projected(p)
            return (offset_x+scale*a, offset_y+scale*b)

        # Deliberate assembly order is used instead of centroid-depth sorting:
        # broad back panels and tabletops otherwise hide only portions of posts.
        ordered = self.faces
        svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{CANVAS}" height="{CANVAS}" viewBox="0 0 {CANVAS} {CANVAS}">',
               f'<title>{escape(self.name)} exact orthographic construction guide</title>',
               '<desc>Ground basis (1,sin50),(-1,sin50); vertical (0,-1). No stairs or platforms.</desc>',
               f'<rect width="{CANVAS}" height="{CANVAS}" fill="{BACKGROUND}"/>']
        raster = Image.new("RGB", (CANVAS*2, CANVAS*2), BACKGROUND)
        draw = ImageDraw.Draw(raster)
        for face in ordered:
            poly = [screen(p) for p in face["points"]]
            coords = " ".join(f"{x:.8f},{y:.8f}" for x,y in poly)
            svg.append(f'<polygon points="{coords}" fill="{face["color"]}" stroke="{face["stroke"]}" stroke-width="3" stroke-linejoin="round"/>')
            hi = [(round(2*x),round(2*y)) for x,y in poly]
            draw.polygon(hi, fill=face["color"])
            draw.line(hi+[hi[0]], fill=face["stroke"], width=6, joint="curve")
        svg.append('</svg>')
        (OUT/f"{self.name}-Construction.svg").write_text("\n".join(svg), encoding="utf-8")
        raster.resize((CANVAS,CANVAS), Image.Resampling.LANCZOS).save(OUT/f"{self.name}-Construction.png")

        target = math.degrees(math.atan(GROUND))
        max_error = 0.0
        for a,b in self.edges:
            ax,ay=screen(a)
            bx,by=screen(b)
            angle=math.degrees(math.atan2(abs(by-ay),abs(bx-ax)))
            max_error=max(max_error,abs(angle-target))
        return {"name":self.name, "cuboids":self.box_count,
                "audited_world_horizontal_edges":len(self.edges),
                "maximum_analytic_angle_error_degrees":max_error,
                "guide_object_bounds":[offset_x+scale*min_x, offset_y+scale*min_y,
                                       offset_x+scale*max_x, offset_y+scale*max_y],
                "stairs":0, "floor_platforms":0}


def rack():
    g=Guide("Rack")
    # A thin back panel, two posts, one projecting low shelf, simple long feet.
    g.box(-2.0,-0.18,0.58,2.0,0.04,2.68, ("#555d66","#424a54","#89929d"))
    for x in (-2.18,1.96):
        g.box(x,-0.25,0.0,x+0.22,0.32,3.00)
        g.box(x-0.10,-0.46,0.0,x+0.32,0.90,0.17)
        g.box(x-0.04,-0.29,3.00,x+0.26,0.36,3.16)
    g.box(-1.96,0.04,0.52,1.96,0.94,0.69)
    # Thin front rail establishes the same rigid axis across the back plane.
    g.box(-1.96,0.04,2.51,1.96,0.15,2.67)
    return g


def library():
    g=Guide("Library")
    # One cabinet with two upper shelf compartments and two lower doors.
    g.box(-1.10,-0.06,0.10,1.10,0.08,4.42,("#505863","#3b434d","#848d98"))
    g.box(-1.10,0.08,0.10,-0.94,1.00,4.42)
    g.box(-1.10,0.08,0.10,1.10,1.00,1.56)
    for left,right in ((-0.92,-0.04),(0.04,0.92)):
        g.face([(left,1.012,0.22),(right,1.012,0.22),
                (right,1.012,1.44),(left,1.012,1.44)],"#666e79",0.02)
    for z in (1.56,2.93):
        g.box(-0.94,0.08,z,0.94,1.00,z+0.13)
    g.box(0.94,0.08,0.10,1.10,1.00,4.42)
    g.box(-1.14,-0.09,4.42,1.14,1.04,4.59)
    return g


def canopy():
    g=Guide("Canopy")
    # Four structural posts; the roof's boundary remains an exact horizontal plane.
    x0,x1,y0,y1=-2.60,2.60,-1.90,1.90
    for x in (x0,x1):
        for y in (y0,y1):
            if x==x1 and y==y1:
                continue
            g.box(x-0.095,y-0.095,0,x+0.095,y+0.095,3.08)
    # Counter runs along world Y, matching the current rising-right front edge.
    for x in (1.39,2.14):
        for y in (-1.39,1.32):
            g.box(x,y,0,x+0.13,y+0.13,1.03)
    g.box(2.18,-1.42,0.16,2.31,1.44,0.99,("#535b65","#454e59","#89939e"))
    g.box(1.30,-1.52,1.03,2.33,1.53,1.21)
    # A simple cloth plane, split only by diagonal folds; no invented elevation.
    corners=[(x0-.15,y0-.15,2.97),(x1+.15,y0-.15,2.97),
             (x1+.15,y1+.15,2.97),(x0-.15,y1+.15,2.97)]
    center=(0,0,3.16)
    colors=["#84909e","#707d8d","#5b697a","#788697"]
    for i in range(4):
        g.face([corners[i],corners[(i+1)%4],center],colors[i])
    # Two hanging front cloth edges, deliberately vertical drapes.
    a,b,c,d=corners
    for p,q in ((b,c),(c,d)):
        g.face([p,q,(q[0],q[1],2.64),(p[0],p[1],2.64)],"#4c5b6e")
    g.box(x1-0.095,y1-0.095,0,x1+0.095,y1+0.095,3.08)
    return g


def forge():
    g=Guide("Forge")
    g.box(-1.10,-0.70,0,1.10,0.90,2.34)
    g.box(-0.61,-0.55,2.34,0.61,0.45,3.72)
    # Chimney top opening, on the same mathematical top plane.
    g.face([(-.38,-.32,3.725),(.38,-.32,3.725),
            (.38,.22,3.725),(-.38,.22,3.725)],"#222934",0.02)
    # Front furnace opening: an inset, not a protruding staircase/plinth.
    g.face([(-.65,.914,.65),(.65,.914,.65),
            (.65,.914,1.78),(-.65,.914,1.78)],"#242c38",0.02)
    # A waist-height workbench in the front-left of the composition.
    for x in (-1.21,1.15):
        for y in (2.09,3.13):
            g.box(x,y,0,x+.17,y+.17,1.08)
    g.box(-1.30,2.00,1.08,1.40,3.40,1.25)
    # Smaller anvil block/stump at the front-right; no shared floor platform.
    g.box(3.18,-0.42,0,4.21,0.49,0.80)
    g.box(3.40,-0.21,0.80,3.98,0.28,1.13)
    g.box(2.98,-0.33,1.13,4.49,0.40,1.31)
    return g


def portal():
    g=Guide("Portal")
    # World-Y-aligned lintel rises to screen right; positive-Y jamb is lower-left.
    # A flat energy plane identifies the opening without changing its geometry.
    g.face([(0.025,-1.16,0.02),(0.025,1.16,0.02),
            (0.025,1.16,4.48),(0.025,-1.16,4.48)],"#526b6b",-0.02)
    for y in (-1.50,1.16):
        g.box(-0.21,y,0,0.21,y+0.34,4.82)
    g.box(-0.25,-1.56,4.48,0.25,1.56,4.98)
    return g


if __name__ == "__main__":
    OUT.mkdir(parents=True,exist_ok=True)
    reports=[guide.save() for guide in (rack(),library(),canopy(),forge(),portal())]
    report={"canvas":[CANVAS,CANVAS], "purpose":"Analytic structural image-generation guides; not production art",
            "projection":{"world_x":[1,GROUND],"world_y":[-1,GROUND],"vertical":[0,-1],
                          "ground_axis_angle_degrees":math.degrees(math.atan(GROUND))},
            "raster_note":"SVG preserves exact vertices; PNG samples the same polygons at 2x then downsamples.",
            "sources_read":[], "existing_images_modified":False,"guides":reports}
    (OUT/"Construction-Audit.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(report,indent=2))
