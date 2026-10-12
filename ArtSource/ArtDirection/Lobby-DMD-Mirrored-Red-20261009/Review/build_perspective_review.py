"""Separate vector analysis over an unmodified generated PNG; no art pixels edited."""
from pathlib import Path
import json, math, base64, hashlib, html
from PIL import Image

OUT=Path(__file__).resolve().parent
SOURCE=OUT.parent/'Lobby-Overview.png'
GUIDE=OUT.parent/'Guides'/'Lobby-Camera-Layout-Geometry.json'
W,H=Image.open(SOURCE).size
raw=SOURCE.read_bytes()
TARGET=math.degrees(math.atan(math.sin(math.radians(50))))
RATIO=math.sin(math.radians(50))
POINT_ERROR=3
edges=[
    ('Dealer counter long rim',(1012,272),(1095,224),'ground_axis'),
    ('Dealer counter return rim',(976,251),(1012,272),'ground_axis'),
    ('Monument plinth front',(1185,362),(1334,451),'ground_axis'),
    ('Monument plinth return',(1334,451),(1384,421),'ground_axis'),
    ('Merchant-side chest top',(476,473),(506,491),'ground_axis'),
    ('Dealer front post',(1012,237),(1012,319),'vertical'),
]
records=[];lines=[]
for i,(label,a,b,kind) in enumerate(edges,1):
    dx,dy=b[0]-a[0],b[1]-a[1]
    angle=math.degrees(math.atan2(abs(dy),abs(dx)))
    expected=90 if kind=='vertical' else TARGET
    bound=2*POINT_ERROR
    low=math.degrees(math.atan2(max(0,abs(dy)-bound),abs(dx)+bound))
    high=math.degrees(math.atan2(abs(dy)+bound,max(0,abs(dx)-bound)))
    target_b=b if kind=='vertical' else (b[0],a[1]+(1 if dy>=0 else -1)*abs(dx)*math.tan(math.radians(TARGET)))
    records.append(dict(id=i,label=label,kind=kind,observed_endpoints=[a,b],target_endpoint=target_b,
       observed_absolute_angle=angle,target_absolute_angle=expected,deviation_degrees=angle-expected,
       manual_endpoint_uncertainty_pixels=POINT_ERROR,conservative_angle_interval=[low,high]))
    lines.append(f'<g class="observed"><line x1="{a[0]}" y1="{a[1]}" x2="{b[0]}" y2="{b[1]}" stroke="#52f4ed" stroke-width="3"/><circle cx="{a[0]}" cy="{a[1]}" r="3" fill="#52f4ed"/><circle cx="{b[0]}" cy="{b[1]}" r="3" fill="#52f4ed"/></g>')
    lines.append(f'<g class="target"><line x1="{a[0]}" y1="{a[1]}" x2="{target_b[0]}" y2="{target_b[1]}" stroke="#ff83d4" stroke-width="3" stroke-dasharray="8 5"/></g>')
    lx=a[0]-17;ly=a[1]-16
    lines.append(f'<g class="observed"><circle cx="{lx}" cy="{ly}" r="12" fill="#101621" stroke="#52f4ed"/><text x="{lx}" y="{ly+5}" text-anchor="middle" fill="white" font-family="Arial" font-size="14">{i}</text></g>')

bounds=[772,301,1110,559]
cx=(bounds[0]+bounds[2])/2;cy=(bounds[1]+bounds[3])/2
rw=bounds[2]-bounds[0];rh=bounds[3]-bounds[1]
ring=dict(estimated_outer_bounds=bounds,center=[cx,cy],width=rw,height=rh,
          observed_height_width=rh/rw,target_height_width=RATIO,
          required_height_at_observed_width=rw*RATIO,
          boundary_uncertainty_pixels=3,
          conservative_ratio_interval=[(rh-6)/(rw+6),(rh+6)/(rw-6)])
lines.append(f'<g class="circle"><ellipse cx="{cx}" cy="{cy}" rx="{rw/2}" ry="{rh/2}" fill="none" stroke="#ffd76d" stroke-width="2"/><ellipse cx="{cx}" cy="{cy}" rx="{rw/2}" ry="{rw*RATIO/2}" fill="none" stroke="#ff83d4" stroke-width="2" stroke-dasharray="8 5"/></g>')

guide=json.loads(GUIDE.read_text(encoding='utf-8'))
landmarks=[]
for key,observed,error in [('achievements',(1290,382),25),('campfire',(710,720),8)]:
    target=guide['stations'][key]['mirrored_screen_position']
    landmarks.append(dict(station=key,approximate_ground_anchor=observed,
        guide_anchor=target,screen_delta=[observed[0]-target[0],observed[1]-target[1]],
        observed_anchor_uncertainty_pixels=error))
    x,y=target;ox,oy=observed
    lines.append(f'<g class="landmarks"><line x1="{x}" y1="{y}" x2="{ox}" y2="{oy}" stroke="#ffd76d" stroke-width="2" stroke-dasharray="5 5"/><path d="M{x-7},{y} h14 M{x},{y-7} v14" stroke="#ffd76d" stroke-width="3"/><circle cx="{ox}" cy="{oy}" r="9" stroke="#ffd76d" fill="none" stroke-width="2"/></g>')

data=dict(source_png=str(SOURCE),source_sha256=hashlib.sha256(raw).hexdigest(),canvas=[W,H],
    measurement_method='Manual visual endpoint selection on the original full-size image; approximate and selective, not automated line fitting.',
    camera=dict(pitch=-50,yaw=-45,roll=0,ground_axis_target_degrees=TARGET,circle_ratio_target=RATIO),
    sampled_edges=records,ring=ring,landmarks=landmarks,
    guide_precision=dict(analytic_edge_count=guide['analytic_edge_count'],maximum_analytic_error_degrees=guide['maximum_analytic_error_degrees']),
    topology='Mirrored relationships retained: northwest spectral recess, northeast dealer/achievement, western services, southwest campfire, southeast entrance.',
    limitations=['A concept illustration is not exact 1:1 scene geometry.',
    'Selected ground edges remain shallower than the requested camera; upright verticals and circle ratio are stronger matches.',
    'Short edges have large angular uncertainty; the long monument edge is the clearer mismatch.',
    'Circle extrema are approximate because the outline is chipped and overlaps material highlights.',
    'Landmark anchor deltas are approximate compositional checks, not measured world-space placements.',
    'Floor routes, collision, native pixel density, and game implementation were not tested by this review.'])
(OUT/'Perspective-Measurements.json').write_text(json.dumps(data,indent=2),encoding='utf-8')

svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}"><image width="{W}" height="{H}" href="data:image/png;base64,{base64.b64encode(raw).decode()}"/>'+''.join(lines)+'</svg>'
(OUT/'Perspective-Traces.svg').write_text(svg,encoding='utf-8')
rows=''.join(f'<tr><td>{r["id"]}. {html.escape(r["label"])}</td><td>{r["observed_absolute_angle"]:.1f}°</td><td>{r["target_absolute_angle"]:.2f}°</td><td>{r["deviation_degrees"]:+.1f}°</td><td>{r["conservative_angle_interval"][0]:.1f}–{r["conservative_angle_interval"][1]:.1f}°</td></tr>' for r in records)
doc='''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Mirrored red lobby — perspective trace review</title>
<style>body{margin:0;background:#10131b;color:#dce4ef;font:16px/1.55 system-ui,sans-serif}main{max-width:1450px;margin:auto;padding:28px}h1{font-size:29px;line-height:1.2}h2{font-size:22px;margin-top:30px}p{max-width:1050px}.muted{color:#aab6c9}.controls{display:flex;gap:20px;flex-wrap:wrap;background:#202735;padding:12px;border-radius:8px}.stage{margin-top:12px;border:1px solid #3b465c;overflow:auto}.stage svg{display:block;width:100%;height:auto;min-width:980px}table{border-collapse:collapse;width:100%;margin-top:15px}td,th{padding:10px;text-align:left;border-bottom:1px solid #384152}th{color:#acbdd5}.note{background:#242633;padding:15px;border-left:4px solid #eab967}code{overflow-wrap:anywhere}button{background:#37465e;color:white;border:0;border-radius:5px;padding:8px 12px;cursor:pointer}</style><main>
<h1>Mirrored red lobby: perspective trace review</h1>
<p>The mirrored arrangement is recognizable, and the central circle closely follows the requested camera. Several sampled rigid edges still lean toward a shallower isometric angle. This is a concept review, not exact angle or 1:1 layout certification.</p>
<div class="controls"><label><input type="checkbox" checked data-group="observed"> Cyan: sampled painted edges</label><label><input type="checkbox" checked data-group="target"> Pink dashed: required edge direction</label><label><input type="checkbox" checked data-group="circle"> Circle comparison</label><label><input type="checkbox" checked data-group="landmarks"> Yellow: guide-to-art anchor displacement</label></div>
<div class="stage">'''+svg+'''</div>
<p class="muted">Each pink line shares its cyan line’s start and horizontal span. Their divergence makes the angle difference visible. Yellow crosses are guide anchors; yellow circles are approximate painted ground anchors. The image bytes are embedded unchanged; all marks are separate SVG vectors.</p>
<h2>Selected straight edges</h2><p>Original game camera: pitch −50°, yaw −45°, roll 0°. Required ground directions: ±37.45372°. Vertical supports remain upright. Endpoints were selected visually with ±3 output-pixel uncertainty; the intervals below conservatively allow each endpoint to vary by that amount in both axes.</p>
<table><thead><tr><th>Sample</th><th>Observed</th><th>Target</th><th>Difference</th><th>Uncertainty interval</th></tr></thead><tbody>'''+rows+'''</tbody></table>
<p class="note">The longer monument plinth edge is the strongest evidence of a remaining angle mismatch. Short counter and chest edges have wider measurement uncertainty. Do not force cloth, fire, or natural cavern contours onto these straight-edge directions.</p>
<h2>Circle and layout</h2>'''+f'<p>Estimated outer circle bounds: ({bounds[0]}, {bounds[1]}) to ({bounds[2]}, {bounds[3]}), approximately <b>{rw} × {rh} px</b>. Observed height/width <b>{rh/rw:.3f}</b>; required <b>{RATIO:.6f}</b>. At that width the exact projected height would be {rw*RATIO:.1f} px, only {rw*RATIO-rh:.1f} px from the visual estimate. With ±3 px boundary uncertainty, this supports a close circle match rather than an exact measurement.</p>'+'''
<p>The spectral recess is northwest, dealer and monument northeast, services west, fire southwest, and entrance southeast. The monument remains larger and farther east/south than the analytic guide; its approximate ground anchor is displaced +107 px right and +113 px down, with roughly ±25 px anchor ambiguity. The fire is approximately 58 px left and 40 px down from its guide anchor, with roughly ±8 px uncertainty. These are compositional differences, not world-space measurements.</p>
<h2>What the construction guide verifies</h2><p>The separate analytic guide verifies 95 rigid edges against the actual game projection. Its maximum numerical deviation is below 0.000000001°. That precision applies only to the code-drawn guide and must not be transferred to this generated painting. The guide’s cavern boundary is an observational approximation.</p>
<p class="muted">This review does not validate walkability, collision, native pixel density, game geometry, or production integration. Source image: Lobby-Overview.png, '''+f'{W} × {H} px. SHA-256: <code>{data["source_sha256"]}</code>.</p>'+'''
<p><a href="Perspective-Measurements.json" style="color:#8ddedb">Measurement data</a> · <a href="Perspective-Traces.svg" style="color:#8ddedb">Standalone vector trace image</a></p></main>
<script>document.querySelectorAll('[data-group]').forEach(c=>c.addEventListener('change',()=>document.querySelectorAll('svg .'+c.dataset.group).forEach(g=>g.style.display=c.checked?'':'none')));</script></html>'''
close_source=OUT.parent/'Lobby-Gameplay-Closeup.png'
if close_source.exists():
    close_raw=close_source.read_bytes();cw,ch=Image.open(close_source).size
    close_bounds=[490,418,1155,884]
    ccx=(close_bounds[0]+close_bounds[2])/2;ccy=(close_bounds[1]+close_bounds[3])/2
    crw=close_bounds[2]-close_bounds[0];crh=close_bounds[3]-close_bounds[1]
    close_lines=[];close_records=[]
    for i,(label,a,b,kind) in enumerate([
        ('Dealer counter long rim',(980,350),(1124,273),'ground_axis'),
        ('Dealer front support',(959,295),(959,445),'vertical')],1):
        dx,dy=b[0]-a[0],b[1]-a[1]
        angle=math.degrees(math.atan2(abs(dy),abs(dx)))
        expected=90 if kind=='vertical' else TARGET
        target_b=b if kind=='vertical' else (b[0],a[1]+(1 if dy>=0 else -1)*abs(dx)*math.tan(math.radians(TARGET)))
        low=math.degrees(math.atan2(max(0,abs(dy)-6),abs(dx)+6))
        high=math.degrees(math.atan2(abs(dy)+6,max(0,abs(dx)-6)))
        close_records.append(dict(id=i,label=label,kind=kind,observed_endpoints=[a,b],
            observed_absolute_angle=angle,target_absolute_angle=expected,
            deviation_degrees=angle-expected,manual_endpoint_uncertainty_pixels=3,
            conservative_angle_interval=[low,high]))
        close_lines.append(f'<g class="observed"><line x1="{a[0]}" y1="{a[1]}" x2="{b[0]}" y2="{b[1]}" stroke="#52f4ed" stroke-width="4"/><circle cx="{a[0]-15}" cy="{a[1]-12}" r="13" fill="#101621" stroke="#52f4ed"/><text x="{a[0]-15}" y="{a[1]-7}" text-anchor="middle" fill="white" font-family="Arial" font-size="14">{i}</text></g><g class="target"><line x1="{a[0]}" y1="{a[1]}" x2="{target_b[0]}" y2="{target_b[1]}" stroke="#ff83d4" stroke-width="4" stroke-dasharray="9 6"/></g>')
    close_lines.append(f'<g class="circle"><ellipse cx="{ccx}" cy="{ccy}" rx="{crw/2}" ry="{crh/2}" fill="none" stroke="#ffd76d" stroke-width="3"/><ellipse cx="{ccx}" cy="{ccy}" rx="{crw/2}" ry="{crw*RATIO/2}" fill="none" stroke="#ff83d4" stroke-width="3" stroke-dasharray="9 6"/></g>')
    close_svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{cw}" height="{ch}" viewBox="0 0 {cw} {ch}"><image width="{cw}" height="{ch}" href="data:image/png;base64,{base64.b64encode(close_raw).decode()}"/>'+''.join(close_lines)+'</svg>'
    (OUT/'Closeup-Perspective-Traces.svg').write_text(close_svg,encoding='utf-8')
    data['closeup']=dict(source_png=str(close_source),source_sha256=hashlib.sha256(close_raw).hexdigest(),
        canvas=[cw,ch],view_type='Generated reframing, not a literal uniform crop of the overview.',
        sampled_edges=close_records,ring=dict(estimated_outer_bounds=close_bounds,width=crw,height=crh,
        observed_height_width=crh/crw,target_height_width=RATIO,
        required_height_at_observed_width=crw*RATIO,boundary_uncertainty_pixels=4,
        conservative_ratio_interval=[(crh-8)/(crw+8),(crh+8)/(crw-8)]),
        conclusion='Circle is materially shallower than the required projection; counter edge also remains shallower. Vertical support is upright. Geometry correction remains required before production.')
    close_table=''.join(f'<tr><td>{r["id"]}. {html.escape(r["label"])}</td><td>{r["observed_absolute_angle"]:.1f}°</td><td>{r["target_absolute_angle"]:.2f}°</td><td>{r["deviation_degrees"]:+.1f}°</td><td>{r["conservative_angle_interval"][0]:.1f}–{r["conservative_angle_interval"][1]:.1f}°</td></tr>' for r in close_records)
    section='<h2>Close-up: separate projection check</h2><p>This image is a generated reframing of the concept, not a literal uniform crop of the overview. Its geometry must be assessed independently.</p><div class="stage">'+close_svg+'</div>'
    section+=f'<p>Estimated mosaic bounds: ({close_bounds[0]}, {close_bounds[1]}) to ({close_bounds[2]}, {close_bounds[3]}), about <b>{crw} × {crh} px</b>. Height/width is <b>{crh/crw:.3f}</b>, below the required <b>{RATIO:.6f}</b>. At the observed width, an exact world-circle projection would be {crw*RATIO:.1f} px tall, approximately <b>{crw*RATIO-crh:.1f} px taller</b>. Even allowing ±4 px per boundary, the ratio interval is {(crh-8)/(crw+8):.3f}–{(crh+8)/(crw-8):.3f}; the mismatch is larger than this measurement uncertainty.</p>'
    section+='<table><thead><tr><th>Close-up sample</th><th>Observed</th><th>Target</th><th>Difference</th><th>Uncertainty interval</th></tr></thead><tbody>'+close_table+'</tbody></table><p class="note">The close-up has additional projection drift. Its circle and counter direction need correction before becoming a production construction reference. Use the analytic guide as the geometry authority; retain this image as an art and materials concept.</p><p><a href="Closeup-Perspective-Traces.svg" style="color:#8ddedb">Standalone close-up trace image</a></p>'
    doc=doc.replace('</main>',section+'</main>')
    (OUT/'Perspective-Measurements.json').write_text(json.dumps(data,indent=2),encoding='utf-8')
(OUT/'Perspective-Trace-Review.html').write_text(doc,encoding='utf-8')
print(json.dumps(dict(html=str(OUT/'Perspective-Trace-Review.html'),svg=str(OUT/'Perspective-Traces.svg'),edges=[round(e['observed_absolute_angle'],2) for e in records],ring_ratio=rh/rw)))
