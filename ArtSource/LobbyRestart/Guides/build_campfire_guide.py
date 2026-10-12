"""Rejected historical campfire experiment; writes guides only, never game art."""
import hashlib
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image

from build_geometry_guides import Model, projected, RIGHT, DOWN, TOWARD_CAMERA, SIN50, GROUND_ANGLE

OUT=Path(__file__).resolve().parent
CELL=512
BASELINE=448


def base_model():
    m=Model("Campfire")
    centers=[]
    for i in range(12):
        theta=math.radians(45+i*30)
        x,y=.7*math.cos(theta),.7*math.sin(theta)
        centers.append([x,y,0])
        m.box(f"ring-stone-{i:02d}",x-.1,y-.1,0,x+.1,y+.1,.12)
    # Each rigid log is exactly length .85, width .16, height .14.
    m.box("rigid-world-X-log",-.425,-.08,.12,.425,.08,.26,"wood")
    m.box("rigid-world-Y-log",-.08,-.425,.26,.08,.425,.40,"wood")
    return m,centers


def flame_faces(index):
    heights=[1.95,2.18,2.04,2.32,2.10,2.40,2.01,2.25]
    shifts=[-.11,.08,-.03,.13,-.08,.04,.12,-.13]
    h,s=heights[index],shifts[index]
    outer=[(-.18,.32),(-.30,.69),(-.13,1.08),(-.19,1.39),(s,h),(.18,1.46),(.13,1.07),(.29,.73),(.18,.32)]
    middle=[(-.12,.33),(-.19,.72),(-.07,1.12),(s*.5,h*.76),(.12,1.05),(.18,.72),(.12,.33)]
    inner=[(-.08,.34),(-.12,.64),(s*.25,1.21+.02*(index%3)),(.11,.64),(.08,.34)]
    faces=[]
    for layer,(profile,color) in enumerate([(outer,(245,101,29)),(middle,(255,167,42)),(inner,(255,223,104))]):
        vertices=[(RIGHT*u+np.array([0,0,z])+TOWARD_CAMERA*layer*.005).tolist() for u,z in profile]
        faces.append({"name":f"flame-{layer}","vertices_world":vertices,"color_rgb":color})
    return faces


def render(faces,scale,origin):
    rgba=np.zeros((CELL,CELL,4),dtype=np.uint8)
    depth=np.full((CELL,CELL),-np.inf)
    evidence=[]
    for face in sorted(faces,key=lambda f:np.asarray(f["vertices_world"]).mean(axis=0)@TOWARD_CAMERA):
        world=np.asarray(face["vertices_world"],dtype=float)
        points=projected(world)*scale+origin
        depths=world@TOWARD_CAMERA
        for i in range(1,len(points)-1):
            ids=[0,i,i+1];tri=points[ids];zs=depths[ids]
            x0,y0=np.maximum(np.floor(tri.min(axis=0)).astype(int),[0,0])
            x1,y1=np.minimum(np.ceil(tri.max(axis=0)).astype(int),[CELL-1,CELL-1])
            if x1<x0 or y1<y0:continue
            yy,xx=np.mgrid[y0:y1+1,x0:x1+1];xx=xx+.5;yy=yy+.5
            a,b,c=tri;den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
            if abs(den)<1e-9:continue
            wa=((b[1]-c[1])*(xx-c[0])+(c[0]-b[0])*(yy-c[1]))/den
            wb=((c[1]-a[1])*(xx-c[0])+(a[0]-c[0])*(yy-c[1]))/den
            wc=1-wa-wb;z=wa*zs[0]+wb*zs[1]+wc*zs[2]
            current=depth[y0:y1+1,x0:x1+1]
            mask=(wa>=-1e-8)&(wb>=-1e-8)&(wc>=-1e-8)&(z>=current-1e-8)
            current[mask]=z[mask];rgba[y0:y1+1,x0:x1+1][mask]=[*face["color_rgb"],255]
        evidence.append({**face,"vertices_screen_raw":projected(world).tolist(),"vertices_cell_pixels":points.tolist()})
    return rgba,evidence


def main():
    base,centers=base_model()
    flames=[flame_faces(i) for i in range(8)]
    raw=np.concatenate([projected(f["vertices_world"]) for f in base.faces+sum(flames,[])])
    low,high=raw.min(axis=0),raw.max(axis=0)
    scale=min((CELL-96)/(high[0]-low[0]),(BASELINE-48)/(high[1]-low[1]))
    foot_raw=np.concatenate([projected(f["vertices_world"]) for f in base.faces])
    origin=np.array([CELL/2,BASELINE-foot_raw[:,1].max()*scale])
    foot,foot_evidence=render(base.faces,scale,origin)
    foot_mask=foot[:,:,3]>0
    foot_digest=hashlib.sha256(foot.tobytes()).hexdigest()
    atlas=Image.new("RGBA",(CELL*4,CELL*2))
    frames=[]
    for i in range(8):
        rgba,geometry=render(flames[i],scale,origin)
        # Guide-only compositing pins every structural foot pixel across poses.
        # The generator should animate only flame above this frozen stone/log base.
        rgba[foot_mask]=foot[foot_mask]
        assert np.array_equal(rgba[foot_mask],foot[foot_mask])
        pose=Image.fromarray(rgba)
        bbox=pose.getchannel("A").getbbox()
        assert bbox and min(bbox[0],bbox[1],CELL-bbox[2],CELL-bbox[3])>=46
        atlas.paste(pose,((i%4)*CELL,(i//4)*CELL))
        frames.append({"index":i,"cell_xy":[i%4,i//4],"alpha_bounds_cell_pixels":list(bbox),"origin_anchor_cell_pixels":origin.tolist(),"foot_bottom_baseline_pixels":BASELINE,"foot_sha256":foot_digest,"pose_sha256":hashlib.sha256(rgba.tobytes()).hexdigest(),"flame_faces":geometry})
    assert len({f["pose_sha256"] for f in frames})==8
    ring=np.asarray(centers)
    assert np.allclose(np.linalg.norm(ring[:,:2],axis=1),.7)
    ring_screen=projected(ring)
    ratio=np.ptp(ring_screen[:,1])/np.ptp(ring_screen[:,0])
    assert abs(ratio-SIN50)<1e-12
    axis_edges=[]
    for face in base.faces:
        vertices=np.asarray(face["vertices_world"])
        for i,a in enumerate(vertices):
            b=vertices[(i+1)%len(vertices)];delta=b-a;axes=np.flatnonzero(abs(delta)>1e-8)
            assert len(axes)==1
            axis=int(axes[0]);p=projected([b])[0]-projected([a])[0]
            angle=math.degrees(math.atan2(abs(p[1]),abs(p[0])))
            expected=90 if axis==2 else GROUND_ANGLE
            assert abs(angle-expected)<1e-6
            axis_edges.append({"face":face["name"],"world_axis":"XYZ"[axis],"absolute_acute_angle_degrees":angle})
    atlas.save(OUT/"Campfire-GeometryGuide-4x2.png")
    geometry={"role":"inspection_generation_scaffold_not_production_art","production_status":"rejected_by_user_preserve_original_fire","production_rejection_reason":"The original fire was fine; do not box or restyle organic flame and stones.","grid":[4,2],"cell_dimensions_pixels":[CELL,CELL],"atlas_dimensions_pixels":list(atlas.size),"camera_pitch_yaw_degrees":[-50,-45],"right_basis":RIGHT.tolist(),"down_basis":DOWN.tolist(),"uniform_world_to_pixel_scale":scale,"shared_origin_anchor_cell_pixels":origin.tolist(),"shared_foot_bottom_baseline_pixels":BASELINE,"transparent_gutter_minimum_pixels":46,"ring_center_world":[0,0,0],"ring_stone_center_radius_world":.7,"ring_stone_centers_world":centers,"ring_stone_centers_screen_raw":ring_screen.tolist(),"projected_circle_height_over_width":ratio,"expected_projected_circle_height_over_width":SIN50,"parts":base.parts,"frozen_foot_faces":foot_evidence,"frozen_foot_sha256":foot_digest,"all_foot_pixels_identical":True,"verified_axis_edges":axis_edges,"frames":frames}
    (OUT/"Campfire-Geometry.json").write_text(json.dumps(geometry,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({"guide":"Campfire-GeometryGuide-4x2.png","grid":[4,2],"cell":[CELL,CELL],"ring_ratio":ratio,"axis_edges":len(axis_edges),"distinct_poses":8,"foot_identical":True}))


if __name__=="__main__":main()
