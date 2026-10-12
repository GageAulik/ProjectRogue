"""Read-only perspective overlay on the supplied reference; does not repaint art."""
import base64, html, json, math, pathlib, runpy
OUT=pathlib.Path(__file__).parent
n=runpy.run_path(str(OUT/'Build-Layout.py'))
m=json.loads((OUT/'Layout-Manifest.json').read_text())
project=n['image'];plan=n['plan'];world=n['world'];add=n['add']
def points(seq):return ' '.join(f'{x:.2f},{y:.2f}' for x,y in seq)
def poly(seq,color,width=2,closed=True,dash=''):
    return f'<{"polygon" if closed else "polyline"} points="{points(seq)}" fill="none" stroke="{color}" stroke-width="{width}" stroke-dasharray="{dash}"/>'
def box(center,half):return [project(plan(add(center,(x*half[0],y*half[1])))) for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]]
reference=base64.b64encode(n['REFERENCE'].read_bytes()).decode()
layers=[]
layers.append(poly([project(p) for p in m['floor_outline']],'#39d7a0',3))
layers.append(poly([project(plan(p)) for p in m['mosaic']['corners_world']],'#ffe064',4))
for w in m['walls']:layers.append(poly([project(w['start']),project(w['end'])],'#cba9ff',5,False))
for c in m['columns']:layers.append(poly(box(world(c['foot']),(c['width']*.59,c['depth']*.59)),'#cba9ff',2))
for f in m['furniture']:layers.append(poly(box(add(world(m['stations'][f['station']]['foot']),f['center_offset_world']),f['half_extent_world']),'#ff9d59',2))
for s in m['stations']:
    x,y=project(s['foot']);a,b=project(s['approach'])
    layers.append(f'<path d="M{x},{y} L{a},{b}" stroke="#8ee8ff" stroke-width="2"/><circle cx="{a}" cy="{b}" r="6" fill="#8ee8ff"/><text x="{a+8}" y="{b-8}" fill="white" stroke="#071019" stroke-width="3" paint-order="stroke" font-size="15">{html.escape(s["role"])}</text>')
for r in m['service_routes']:layers.append(poly([project(p) for p in r],'#8ee8ff',1,False,'6 6'))
for s in m.get('entrance_stairs',[]):
    layers.append(poly([project(s['boundary_start']),project(s['boundary_end'])],'#ff718a',6,False))
    center=world(s['threshold']);out=s['outward'];end=plan((center[0]+out[0]*s['run']*s['steps'],center[1]+out[1]*s['run']*s['steps']))
    layers.append(poly([project(s['threshold']),project(end)],'#ff718a',4,False))
edges=[]
paint=[(794,326),(1079,501),(785,663),(505,489)]
for a,b in zip(paint,paint[1:]+paint[:1]):
    angle=math.degrees(math.atan2(abs(b[1]-a[1]),abs(b[0]-a[0])))
    edges.append(dict(start=a,end=b,measured_degrees=angle,target_degrees=m['ground_axis_degrees'],absolute_error=abs(angle-m['ground_axis_degrees']),endpoint_uncertainty_pixels=4))
trace=''.join(layers)
svg=f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1500 930"><rect width="1500" height="930" fill="#101720"/><image href="data:image/png;base64,{reference}" width="1500" height="855"/><g id="traces">{trace}</g><text x="22" y="885" fill="#ffe064" font-size="20">Yellow: exact world-XY square and ±37.45° axes • Green: finite floor • Orange: solid bases</text><text x="22" y="915" fill="#8ee8ff" font-size="18">Cyan: clear service approaches / walking routes • Violet: structural wall courses and bases</text></svg>'
(OUT/'Reference-Perspective-Trace.svg').write_text(svg)
page=f'''<!doctype html><meta charset="utf-8"><title>Arcade sanctuary: reference and exact camera trace</title><style>body{{background:#101720;color:#d9e3ef;font:17px system-ui;margin:24px}}button{{padding:10px 18px;font:inherit}}svg{{display:block;width:100%;max-width:1500px;margin-top:18px}}p{{max-width:1150px;line-height:1.5}}table{{border-collapse:collapse}}td,th{{padding:8px 18px;border-bottom:1px solid #455}}</style><h1>Compact sanctuary — camera and layout trace</h1><p>The original reference remains untouched. The overlay shows the exact geometry used in engine. The fixed camera remains pitch −50°, yaw −45°, gameplay width 1500 WU and16:9. Layout scale is2.2 WU per reference pixel; native authored art density is3 WU per pixel.</p><button onclick="document.getElementById('traces').style.display=document.getElementById('traces').style.display==='none'?'':'none'">Toggle geometry trace</button>{svg}<p>The painted mosaic uses approximately{min(e['measured_degrees'] for e in edges):.1f}–{max(e['measured_degrees'] for e in edges):.1f}° diagonals. The actual camera requires37.45372°. The880-WU square preserves the reference width, while its proper projected depth is433.34 reference pixels. This correction is deliberate; the painted perspective is not treated as exact construction.</p><p>The reference is1500×855, while16:9 at1500 pixels is843.75 high: a11.25-pixel vertical difference. The overview camera is3650WU wide and gameplay remains1500WU, so the whole room appears only in overview. Neither a generated image nor this overlay replaces in-engine screenshot validation.</p><table><tr><th>Service</th><th>Plan foot (WU)</th><th>Clear approach (WU)</th></tr>{''.join('<tr><td>'+s['role']+'</td><td>'+', '.join(f'{v:.2f}' for v in s['foot'])+'</td><td>'+', '.join(f'{v:.2f}' for v in s['approach'])+'</td></tr>' for s in m['stations'])}</table>'''
(OUT/'Reference-Perspective-Review.html').write_text(page,encoding='utf-8')
receipt=dict(reference=str(n['REFERENCE']),reference_raster_modified=False,actual_camera_pitch=-50,actual_camera_yaw=-45,ground_axis_degrees=m['ground_axis_degrees'],sampled_painted_mosaic_edges=edges,source_aspect=1500/855,target_aspect=16/9,source_height_excess_pixels=11.25,world_square_side=880,projected_square_reference_pixels=[880*math.sqrt(2)/2.2,880*math.sqrt(2)*n['K']/2.2],limitation='Hand-traced reference edge endpoints have about4px uncertainty. Raster art is not angle-certified by this overlay.')
(OUT/'Perspective-Trace-Measurements.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
