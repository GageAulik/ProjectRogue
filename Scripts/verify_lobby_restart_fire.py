"""Read-only PNG/atlas validation; writes JSON evidence, never edits an image."""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path

from PIL import Image

PROJECT=Path(__file__).resolve().parents[1]
ART=PROJECT/'ArtSource/LobbyRestart'
ORIGINAL_FIRE_SHA256='fa3dd706a978584a76d918137c5efa266cf42c66f8aced713a09d36c83f97581'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def connected_components(points):
    """Eight-connected hot pixels; isolated ember sprites cannot pool their area."""
    remaining=set(points)
    components=[]
    while remaining:
        first=remaining.pop()
        pending=[first]
        members=[first]
        while pending:
            x,y=pending.pop()
            for dy in (-1,0,1):
                for dx in (-1,0,1):
                    neighbor=(x+dx,y+dy)
                    if neighbor in remaining:
                        remaining.remove(neighbor)
                        pending.append(neighbor)
                        members.append(neighbor)
        xs,ys=zip(*members)
        bounds=[min(xs),min(ys),max(xs)+1,max(ys)+1]
        components.append({'area_pixels':len(members),'vertical_span_pixels':bounds[3]-bounds[1],
                           'horizontal_span_pixels':bounds[2]-bounds[0],
                           'bounds_pixels_exclusive_right_bottom':bounds})
    return sorted(components,key=lambda item:(-item['area_pixels'],item['bounds_pixels_exclusive_right_bottom']))


def verify(capture):
    checks=[]
    inputs={}
    result={'passed':False,'verification_version':'connected_flame_body_v2',
            'scope':'Connected visible flame body plus original source/native atlas integrity; this does not establish full prop/art acceptance; no image edits',
            'capture':str(capture),'checks':checks,'input_hashes':inputs}

    def check(passed,description):
        checks.append({'passed':bool(passed),'description':description})

    def read_input(label,path,json_input=False):
        inputs[label]={'path':str(path),'sha256':sha256(path)}
        return json.loads(path.read_text(encoding='utf-8-sig')) if json_input else path

    try:
        source=read_input('original_source',ART/'Campfire-Source.png')
        manifest=read_input('native_manifest',ART/'LobbyRestart-Manifest.json',True)
        layout=read_input('layout_manifest',ART/'Layout-Manifest.json',True)
        report=read_input('capture_report',capture/'Report.json',True)
        png=read_input('captured_campfire_view',capture/'Views/04-Campfire.png')
        production=read_input('native_fire_atlas',ART/'Campfire.png')
        entry=next(item for item in manifest['textures'] if item['name']=='Campfire')
        source_hash=inputs['original_source']['sha256']
        check(source_hash==ORIGINAL_FIRE_SHA256,'The approved original fire source retains its exact SHA256')
        check(entry['source']=='Campfire-Source.png' and entry['source_sha256']==source_hash,'Manifest source identity matches the preserved original')
        check(entry['production']=='Campfire.png' and entry['production_sha256']==inputs['native_fire_atlas']['sha256'],'Manifest production identity matches the actual atlas PNG')
        check(entry['native_frame']==[48,48],'The native fire frames are48 by48 pixels')
        check(len(entry['frames'])==8 and sorted(frame['index'] for frame in entry['frames'])==list(range(8)),'Manifest contains all eight indexed poses')
        check(len({frame['sha256'] for frame in entry['frames']})==8,'Manifest records eight distinct poses')
        with Image.open(production) as image:
            atlas=image.convert('RGBA')
        check(atlas.size==(192,96),'The actual native atlas is a four-by-two grid of48-pixel cells')
        actual_frames=[]
        for index in range(8):
            pose=atlas.crop((index%4*48,index//4*48,(index%4+1)*48,(index//4+1)*48))
            actual_frames.append(hashlib.sha256(pose.tobytes()).hexdigest())
        check(len(set(actual_frames))==8,'The actual atlas retains eight distinct48-pixel poses')
        expected_frames={frame['index']:frame['sha256'] for frame in entry['frames']}
        check(all(expected_frames.get(i)==digest for i,digest in enumerate(actual_frames)),'All eight actual frame hashes match the manifest')
        check(math.isclose(entry['anchor'][0],.5,abs_tol=1e-8) and math.isclose(entry['anchor'][1],44/48,abs_tol=1e-8),'The native fire anchor is fixed at(.5,44/48)')
        check(report['passed'] is True,'The capture report passes its own stated review scope')
        check((report['width'],report['height'])==(1920,1080),'The capture report describes the required1920 by1080 frame')
        camera=report.get('camera_angle_evidence',{})
        rotation=camera.get('active_camera_rotation_pitch_yaw_roll',[])
        camera_valid=(camera.get('projection_mode')=='Orthographic' and
                      math.isclose(camera.get('active_camera_orthographic_width',0),1500,abs_tol=.01) and
                      math.isclose(camera.get('active_camera_aspect_ratio',0),16/9,abs_tol=.0001) and
                      camera.get('active_camera_constrains_aspect_ratio') is True and len(rotation)==3 and
                      abs(rotation[0]+50)<.05 and abs(rotation[1]+45)<.05 and abs(rotation[2])<.05)
        check(camera_valid,'Actual report camera agrees with fixed1500 width,16:9 frame and-50/-45 projection')
        station=next(item for item in layout['stations'] if item['index']==3)
        foot,approach=station['foot_plan'],station['approach_plan']
        scale=1920/1500
        foot_screen=[960+(foot[0]-approach[0])*scale,
                     540+(foot[1]-approach[1])*math.sin(math.radians(50))*scale]
        canvas=112.5*scale
        safety=12
        roi=[math.floor(foot_screen[0]-.5*canvas-safety),
             math.floor(foot_screen[1]-(44/48)*canvas-safety),
             math.ceil(foot_screen[0]+.5*canvas+safety),
             math.ceil(foot_screen[1]+(1-44/48)*canvas+safety)]
        result.update(expected_fire_foot_screen_xy=foot_screen,station_foot_plan=foot,station_approach_plan=approach,
                      camera_orthographic_width_world=1500,camera_aspect_ratio=[16,9],ground_screen_scale=math.sin(math.radians(50)),
                      fire_canvas_world=[112.5,112.5],fire_canvas_pixels=[canvas,canvas],native_anchor=[.5,44/48],
                      safety_gutter_pixels=safety,roi_pixels_exclusive_right_bottom=roi,
                      geometry_note='Station approach is the camera-centered Campfire view; billboard is fully camera-facing. Its2-world-unit Z clearance shifts pixels upward1.65px, within the12px gutter.')
        with Image.open(png) as image:
            view=image.convert('RGB')
        result['captured_dimensions']=list(view.size)
        check(view.size==(1920,1080),'The actual renderer PNG is1920 by1080 pixels')
        inside=0<=roi[0]<roi[2]<=view.width and 0<=roi[1]<roi[3]<=view.height
        check(inside,'The complete fire-canvas ROI and gutter remain inside the screenshot')
        hot_points=set()
        if inside:
            pixels=view.load()
            for y in range(roi[1],roi[3]):
                for x in range(roi[0],roi[2]):
                    r,g,b=pixels[x,y]
                    if r>180 and g>90 and r>1.1*g and b<.65*r:
                        hot_points.add((x,y))
        hot=len(hot_points)
        components=connected_components(hot_points)
        # Conservative flame-body extent in this144-pixel canvas: a component
        # must span at least1/6 of its height. Area must also exceed sparse
        # particle clusters. Controls: real flame792px/66high; embers49px/7high.
        qualified=[item for item in components if item['area_pixels']>=120 and item['vertical_span_pixels']>=24]
        result['flame_threshold']={'red_greater_than':180,'green_greater_than':90,
                                  'red_over_green_greater_than':1.1,'blue_less_than_red_times':.65,
                                  'minimum_matching_pixels':30,'connectivity':8,
                                  'minimum_connected_component_area_pixels':120,
                                  'minimum_connected_component_vertical_span_pixels':24,
                                  'calibration':'SecondGame01 real flame: largest792px/66high. FinalIntegrationMotion03 particles: largest49px/7high. FireCompareD3D12:0px.',
                                  'scope':'One connected flame body must meet BOTH area and height; separate particles cannot combine; no UI outside the projected fire ROI is counted'}
        result['hot_orange_pixel_count']=int(hot)
        result['hot_orange_connected_components']=components
        result['largest_component_area_pixels']=components[0]['area_pixels'] if components else 0
        result['largest_component_vertical_span_pixels']=components[0]['vertical_span_pixels'] if components else 0
        result['qualifying_flame_components']=qualified
        result['rendered_fire_visible']=inside and hot>=30 and bool(qualified)
        result['actual_native_frame_sha256']=actual_frames
        check(result['rendered_fire_visible'],'The actual renderer contains a connected flame body of at least120 hot pixels and24-pixel vertical span in the fire ROI')
    except (OSError,ValueError,KeyError,TypeError,StopIteration) as error:
        result['verification_error']=str(error)
        check(False,'Required renderer/source/manifest evidence is incomplete or invalid')
    result['passed']=bool(checks) and all(item['passed'] for item in checks)
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--capture',required=True,type=Path,help='Directory containing Report.json and Views/04-Campfire.png')
    parser.add_argument('--output',required=True,type=Path,help='New JSON evidence path under project Saved/Validation')
    args=parser.parse_args()
    output=args.output.resolve()
    if not output.is_relative_to((PROJECT/'Saved/Validation').resolve()):
        parser.error('Output must remain under this project Saved/Validation')
    if output.exists():
        parser.error('Choose a new output path to preserve previous evidence')
    result=verify(args.capture.resolve())
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'passed':result['passed'],'hot_orange_pixels':result.get('hot_orange_pixel_count'),'output':str(output)}))
    return 0 if result['passed'] else 1


if __name__=='__main__':
    raise SystemExit(main())
