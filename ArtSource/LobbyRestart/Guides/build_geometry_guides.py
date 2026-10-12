"""Reproducible inspection/generation scaffolds, never production game art.

Requires Pillow and NumPy. Writes only beside this script. World coordinates use
the live lobby camera basis; fitting to a transparent canvas uses one scale for
both screen axes. No perspective, hand-drawn convergence, or anisotropic resize.
"""
from __future__ import annotations

import hashlib
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parent
SQRT_HALF = math.sqrt(0.5)
SIN50 = math.sin(math.radians(50))
COS50 = math.cos(math.radians(50))
RIGHT = np.array([SQRT_HALF, SQRT_HALF, 0.0])
DOWN = np.array([-SIN50 * SQRT_HALF, SIN50 * SQRT_HALF, -COS50])
TOWARD_CAMERA = np.cross(RIGHT, DOWN)
GROUND_ANGLE = math.degrees(math.atan(SIN50))
PALETTES = {
    "stone": {"top": (130, 146, 166), "front": (57, 69, 86), "side": (30, 38, 52)},
    "wood": {"top": (123, 104, 82), "front": (62, 49, 40), "side": (36, 31, 29)},
    "cloth": {"top": (71, 101, 106), "front": (38, 63, 70), "side": (24, 42, 49)},
    "recess": {"top": (25, 40, 44), "front": (13, 23, 28), "side": (9, 16, 21)},
}


def projected(points):
    points = np.asarray(points, dtype=float)
    return np.column_stack((points @ RIGHT, points @ DOWN))


class Model:
    def __init__(self, name):
        self.name, self.faces, self.parts = name, [], []

    def face(self, name, vertices, color):
        self.faces.append({"name": name, "vertices_world": vertices, "color_rgb": color})

    def box(self, name, x0, y0, z0, x1, y1, z1, material="stone"):
        assert x1 > x0 and y1 > y0 and z1 > z0
        p = PALETTES[material]
        self.parts.append({"name": name, "kind": "axis_aligned_cuboid", "minimum": [x0,y0,z0], "maximum": [x1,y1,z1]})
        # The camera sees X-min, Y-max, and Z-max. Depth-tested rendering below
        # resolves occlusion without distorting any face corner.
        self.face(name+"/X-min", [[x0,y0,z0],[x0,y1,z0],[x0,y1,z1],[x0,y0,z1]], p["side"])
        self.face(name+"/Y-max", [[x0,y1,z0],[x1,y1,z0],[x1,y1,z1],[x0,y1,z1]], p["front"])
        self.face(name+"/Z-max", [[x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1]], p["top"])

    def wedge(self, name, profile_xz, y0, y1, material="stone"):
        """Convex broken stone/cloth prism; diagonal fracture edges are intentional."""
        p = PALETTES[material]
        self.parts.append({"name": name, "kind": "extruded_convex_profile", "profile_xz": profile_xz, "depth_y": [y0,y1]})
        self.face(name+"/front", [[x,y1,z] for x,z in profile_xz], p["front"])
        for i, (x,z) in enumerate(profile_xz):
            nx,nz = profile_xz[(i+1) % len(profile_xz)]
            a = np.array([x,y0,z]); b = np.array([nx,y0,nz]); c = np.array([nx,y1,nz])
            normal = np.cross(c-a,b-a)
            if normal @ TOWARD_CAMERA > 0:
                color = p["top"] if normal[2] > abs(normal[0]) else p["side"]
                self.face(name+f"/edge-{i}", [a.tolist(),b.tolist(),c.tolist(),[x,y1,z]], color)


def pillar():
    m=Model("Pillar")
    for n, width, z0, z1 in [("base-plinth",140,0,30),("base-block",120,30,135),("base-trim",140,135,160),("base-step",112,160,182)]:
        m.box(n,-width/2,-width/2,z0,width/2,width/2,z1)
    m.box("tall-shaft",-43,-43,182,43,43,875)
    for i,(a,b) in enumerate([(-43,-33),(33,43)]):
        m.box(f"front-upright-{i}",a,43,182,b,51,875)
    for i,z in enumerate([185,510,858]):m.box(f"shaft-trim-{i}",-49,-49,z,49,49,z+13)
    m.box("capital-trim",-59,-59,875,59,59,900)
    m.box("broken-head-body",-46,-46,900,46,46,950)
    m.wedge("pointed-fractured-head",[(-46,950),(46,950),(37,1055),(-12,997)],-46,46)
    return m


def library():
    m=Model("Library")
    m.box("recessed-back-wall",0,-32,25,430,-18,285,"recess")
    for label,a,b in [("left",-45,0),("right",430,475)]:
        m.box(label+"-foot",a-8,-42,0,b+8,44,20)
        m.box(label+"-pillar",a,-30,20,b,30,293)
        m.box(label+"-cap",a-7,-37,293,b+7,37,310)
        m.box(label+"-cap-step",a-2,-32,310,b+2,32,320)
    for i,z in enumerate([35,84,133,182,231]):
        m.box(f"rigid-parallel-shelf-{i+1}",0,0,z,430,22,z+11,"wood")
    m.box("continuous-top-board",0,0,280,430,24,293,"wood")
    for x in [86,345]:m.box(f"table-leg-{x}",x,60,0,x+20,127,78,"wood")
    m.box("table-front-panel",73,120,8,382,136,72,"wood")
    m.box("table-top",62,45,78,392,143,94,"wood")
    return m


def stash():
    m=Model("Stash")
    m.box("weapon-wall",0,-35,20,310,-15,237)
    for i,(a,b,h) in enumerate([(-8,30,190),(30,70,230),(70,145,292),(145,217,265),(217,285,230),(285,330,185)]):
        m.box(f"stepped-wall-cap-{i}",a,-42,145,b,0,h)
    for i,x in enumerate([74,125,189,239]):
        m.box(f"weapon-upright-placeholder-{i}",x,1,80,x+6,11,265-i*14,"wood")
    for i,z in enumerate([68,145]):m.box(f"weapon-wall-crossbar-{i}",45,0,z,275,12,z+8,"wood")
    m.box("central-chest",34,21,0,280,154,103,"wood")
    m.box("chest-lid",29,16,103,285,159,122,"wood")
    for i,x in enumerate([64,229]):m.box(f"chest-band-{i}",x,15,104,x+12,160,125)
    m.box("left-crate",-68,76,0,22,166,78,"wood")
    m.box("left-crate-lid",-71,73,78,25,169,88,"wood")
    m.box("right-crate",294,33,0,375,112,67,"wood")
    m.box("right-small-box",300,35,67,365,105,97,"wood")
    return m


def shop():
    m=Model("Shop")
    m.box("wide-wagon-bed",0,-65,30,480,60,68,"wood")
    m.box("rear-display-counter",15,-53,68,464,-18,102,"wood")
    m.box("wide-front-counter-body",25,54,10,459,112,89,"wood")
    m.box("front-counter-top",13,43,89,470,126,102,"wood")
    for i,(x,y) in enumerate([(0,-67),(463,-67),(0,55),(463,55)]):
        m.box(f"canopy-post-{i+1}",x,y,15,x+17,y+17,251,"wood")
        m.box(f"post-cap-{i+1}",x-3,y-3,251,x+20,y+20,262,"wood")
    # A rigid planar canopy is deliberate: ornament may soften the cloth edge,
    # but generation must retain these four exact world-space corners.
    m.box("planar-canopy-roof",-21,-88,245,504,89,254,"wood")
    m.box("left-front-crate",-51,58,0,16,124,59,"wood")
    m.box("right-front-crate",479,71,0,542,138,66,"wood")
    m.box("left-axle-support",-13,-44,0,21,-2,46,"wood")
    m.box("right-axle-support",453,-44,0,492,-2,46,"wood")
    return m


def tent():
    m=Model("Tent")
    for side,x,h in [("tall",-12,296),("short",270,213)]:
        m.box(side+"-stone-foot",x-11,-30,0,x+42,39,23)
        m.box(side+"-stone-post",x,-21,23,x+30,24,h-27)
        m.box(side+"-stone-cap",x-9,-30,h-27,x+39,33,h)
    m.box("rear-mast",40,-83,0,49,-74,372,"wood")
    m.box("dark-inner-recess",29,-42,18,270,-27,220,"recess")
    ridge=[44,-77,333];left_eave=[18,35,246];right_eave=[280,35,185];rear_right=[280,-66,227]
    m.face("cloth-roof-left-triangle",[ridge,left_eave,right_eave],PALETTES["cloth"]["top"])
    m.face("cloth-roof-right-triangle",[ridge,right_eave,rear_right],PALETTES["cloth"]["front"])
    m.face("left-hanging-cloth",[[18,35,246],[76,35,217],[57,35,28],[29,35,18]],PALETTES["cloth"]["front"])
    m.face("right-hanging-cloth",[[252,35,194],[280,35,185],[280,35,4],[246,35,19]],PALETTES["cloth"]["side"])
    m.box("table-pedestal",119,40,0,160,78,66,"wood")
    m.box("table-top",86,24,66,191,99,77,"wood")
    m.box("small-left-crate",34,44,0,78,89,43,"wood")
    m.box("small-right-crate",229,45,0,266,82,39,"wood")
    return m


def grotto():
    m=Model("Grotto")
    # This convex dark silhouette suggests the irregular recess; structural
    # squared feet and cap corners below remain the geometry reference.
    profile=[(-111,86),(114,86),(108,319),(65,411),(13,490),(-52,438),(-104,326)]
    m.face("irregular-dark-recess",[[x,0,z] for x,z in profile],PALETTES["recess"]["front"])
    for label,a,b in [("left",-137,-86),("right",92,145)]:
        m.box(label+"-squared-foot",a-10,-39,0,b+10,48,28)
        m.box(label+"-foot-trim",a-5,-34,28,b+5,43,46)
        m.box(label+"-lower-jamb",a,-25,46,b,28,190)
        m.box(label+"-jamb-trim",a-7,-32,183,b+7,35,203)
        m.box(label+"-upper-jamb",a+5,-25,203,b-5,28,317)
        m.box(label+"-cap-block",a-3,-30,304,b+3,33,334)
    m.box("upper-left-shoulder",-104,-25,317,-55,28,414)
    m.box("upper-right-shoulder",57,-25,317,106,28,402)
    m.box("squared-stone-cap",-66,-30,414,70,33,440)
    m.box("cap-step",-40,-24,440,43,27,462)
    m.wedge("broken-cap-spire",[(-35,462),(36,462),(13,503)],-18,21)
    m.box("front-threshold",-85,17,0,93,61,21)
    return m


def rasterize(model):
    raw=np.concatenate([projected(f["vertices_world"]) for f in model.faces])
    low,high=raw.min(axis=0),raw.max(axis=0)
    gutter=64
    scale=(1536-2*gutter)/max(high-low)
    size=np.ceil((high-low)*scale+2*gutter).astype(int)
    rgba=np.zeros((size[1],size[0],4),dtype=np.uint8)
    depth=np.full((size[1],size[0]),-np.inf)
    geometry=[]
    edges=[]
    # Ordered far to near; per-pixel camera depth handles adjacent tall objects
    # and overlapping shelves without painter-order corner failures.
    faces=sorted(model.faces,key=lambda f:np.asarray(f["vertices_world"]).mean(axis=0)@TOWARD_CAMERA)
    for face in faces:
        world=np.asarray(face["vertices_world"],dtype=float)
        points=(projected(world)-low)*scale+gutter
        depths=world@TOWARD_CAMERA
        for i in range(1,len(points)-1):
            indices=[0,i,i+1];tri=points[indices];zs=depths[indices]
            x0,y0=np.maximum(np.floor(tri.min(axis=0)).astype(int),[0,0])
            x1,y1=np.minimum(np.ceil(tri.max(axis=0)).astype(int),size-1)
            if x1<x0 or y1<y0:continue
            yy,xx=np.mgrid[y0:y1+1,x0:x1+1];xx=xx+0.5;yy=yy+0.5
            a,b,c=tri
            denom=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
            if abs(denom)<1e-9:continue
            wa=((b[1]-c[1])*(xx-c[0])+(c[0]-b[0])*(yy-c[1]))/denom
            wb=((c[1]-a[1])*(xx-c[0])+(a[0]-c[0])*(yy-c[1]))/denom
            wc=1-wa-wb
            z=wa*zs[0]+wb*zs[1]+wc*zs[2]
            current=depth[y0:y1+1,x0:x1+1]
            mask=(wa>=-1e-8)&(wb>=-1e-8)&(wc>=-1e-8)&(z>=current-1e-8)
            current[mask]=z[mask]
            rgba[y0:y1+1,x0:x1+1][mask]=[*face["color_rgb"],255]
        entry=dict(face);entry["vertices_screen_raw"]=projected(world).tolist();entry["vertices_png"]=points.tolist()
        geometry.append(entry)
        for i,a in enumerate(world):
            b=world[(i+1)%len(world)];delta=b-a
            axes=np.flatnonzero(abs(delta)>1e-7)
            if len(axes)!=1:continue
            axis=int(axes[0]);dp=projected([b])[0]-projected([a])[0]
            angle=math.degrees(math.atan2(dp[1],dp[0]))
            acute=math.degrees(math.atan2(abs(dp[1]),abs(dp[0])))
            expected=90.0 if axis==2 else GROUND_ANGLE
            assert abs(acute-expected)<1e-6,(model.name,face["name"],acute)
            edges.append({"face":face["name"],"world_axis":"XYZ"[axis],"vertices_world":[a.tolist(),b.tolist()],"angle_screen_y_down_degrees":angle,"absolute_acute_angle_degrees":acute})
    image=Image.fromarray(rgba)
    bbox=image.getchannel("A").getbbox()
    assert bbox and min(bbox[0],bbox[1],size[0]-bbox[2],size[1]-bbox[3])>=gutter-2
    image.save(OUT/(model.name+"-GeometryGuide.png"))
    source=ROOT/(model.name+"-Source.png")
    record={"asset":model.name,"role":"inspection_generation_scaffold_not_production_art","source_style_reference":str(source),"source_style_reference_sha256":hashlib.sha256(source.read_bytes()).hexdigest(),"canvas_pixels":size.tolist(),"alpha_bounds_pixels":list(bbox),"transparent_gutter_minimum_pixels":gutter-2,"uniform_world_to_pixel_scale":float(scale),"projection_translation_raw":(-low).tolist(),"parts":model.parts,"visible_depth_tested_faces":geometry,"verified_axis_edges":edges,"axis_edge_count":len(edges)}
    if model.name=="Grotto":
        record["production_status"]="rejected_by_user_preserve_natural_grotto"
        record["production_rejection_reason"]="Do not box organic cavern/stone silhouettes; only straight architectural edges follow the camera."
    (OUT/(model.name+"-Geometry.json")).write_text(json.dumps(record,indent=2)+"\n",encoding="utf-8")
    item={"name":model.name,"png":model.name+"-GeometryGuide.png","geometry":model.name+"-Geometry.json","canvas":size.tolist(),"axis_edges":len(edges)}
    if model.name=="Grotto":item["production_status"]="rejected_by_user_preserve_natural_grotto"
    return item


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    models=[pillar(),stash(),library(),shop(),tent(),grotto()]
    manifest={"purpose":"Deterministic inspection/generation geometry only; no production image is edited.","camera_pitch_yaw_degrees":[-50,-45],"screen_x_formula":"sqrt(0.5)*(X+Y)","screen_y_formula":"sin(50deg)*sqrt(0.5)*(-X+Y)-cos(50deg)*Z","screen_y_down":True,"right_basis":RIGHT.tolist(),"down_basis":DOWN.tolist(),"toward_camera_basis":TOWARD_CAMERA.tolist(),"world_ground_axis_absolute_acute_angle_degrees":GROUND_ANGLE,"world_vertical_axis_absolute_acute_angle_degrees":90,"raster_method":"Flat face colors, transparent RGBA, uniform canvas fit, orthographic triangle depth test, no texture/no text/no perspective.","guides":[rasterize(m) for m in models]}
    manifest["production_rejected_experiments"]=["Campfire","Grotto"]
    manifest["production_scope"]="Straight architectural edges follow the camera; natural organic silhouettes must not be boxed."
    (OUT/"Geometry-Manifest.json").write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({"guides":manifest["guides"],"ground_angle":GROUND_ANGLE}))


if __name__=="__main__":main()
