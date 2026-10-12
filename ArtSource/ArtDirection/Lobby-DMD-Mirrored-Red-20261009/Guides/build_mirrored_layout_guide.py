"""Analytic camera/layout drawing, not an edit of reference art or a production asset.

Mirrors measured screen-plane station offsets about the dial. The cavern boundary
is a manually observed topology approximation. Rigid geometry uses the game's
actual -50 pitch / -45 yaw orthographic projection. Run with Pillow available.
"""
from pathlib import Path
import math, json
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent
W,H = 1672,941
S,C,Q = math.sin(math.radians(50)),math.cos(math.radians(50)),math.sqrt(.5)
ORIGIN=(940.,430.)
SCALE=.72
ANGLE=math.degrees(math.atan(S))
EDGES=[]

def project(p):
    x,y,z=p
    return ORIGIN[0]+Q*(x+y),ORIGIN[1]+S*Q*(-x+y)-C*z

def at(x,y):
    dx,dy=x-ORIGIN[0],y-ORIGIN[1]
    return ((dx-dy/S)/(2*Q),(dx+dy/S)/(2*Q),0.)

def add(p,x=0,y=0,z=0): return p[0]+x,p[1]+y,p[2]+z
def px(points): return [project(p) for p in points]
def shade(c,f): return tuple(max(0,min(255,round(v*f))) for v in c)
def face(d,pts,color,line=(118,125,138)):
    q=px(pts);d.polygon(q,fill=color);d.line(q+[q[0]],fill=line,width=2)

def box(d,p,w,depth,h,color,name):
    a=add(p,-w/2,-depth/2);b=add(p,w/2,-depth/2)
    c=add(p,w/2,depth/2);e=add(p,-w/2,depth/2)
    low=[a,b,c,e];top=[add(v,z=h) for v in low]
    face(d,[a,e,top[3],top[0]],shade(color,.58))
    face(d,[e,c,top[2],top[3]],shade(color,.78))
    face(d,top,shade(color,1.15))
    for i,j in [(0,1),(1,2),(2,3),(3,0)]:
        EDGES.append(dict(station=name,type='ground_axis',screen=px([top[i],top[j]])))
    EDGES.append(dict(station=name,type='vertical',screen=px([e,top[3]])))

# Native-source offsets supplied from serialized placement and observed source
# pixels. Origin is the central dial. Reflection is screen-horizontal, then a
# uniform .72 overview scale is applied; the camera itself is not mirrored.
OFFSETS={
    'achievements':(-337,-224),'dealer':(-121,-217),
    'spectral_recess':(238,-120),'merchant':(420,107),
    'stash':(599,92),'library':(779,27),'armory':(897,42),
    'campfire':(239,347),'southeast_entrance':(-795,409),
}
STATIONS={k:(ORIGIN[0]-x*SCALE,ORIGIN[1]+y*SCALE) for k,(x,y) in OFFSETS.items()}

# Approximate visible floor boundary traced by observation of the actual ground
# reference at its displayed 1919x1312 size. Do not treat it as a collision mesh.
REFERENCE_OBSERVATION=[(570,343),(716,335),(860,396),(1000,410),
    (1076,483),(1235,600),(1320,550),(1405,483),(1510,497),
    (1552,554),(1450,605),(1432,663),(1290,727),(1180,799),
    (1100,834),(942,825),(934,781),(911,735),(865,771),
    (797,772),(775,710),(721,655),(640,687),(591,694),
    (577,744),(448,768),(401,806),(263,852),(216,844),
    (238,810),(365,750),(429,703),(486,681),(554,629),
    (610,567),(602,513),(555,488)]
T=2771/1919*SCALE
FLOOR=[(ORIGIN[0]-(x-841)*T,ORIGIN[1]+(y-528)*T) for x,y in REFERENCE_OBSERVATION]

def font(size):
    path=Path('C:/Windows/Fonts/segoeui.ttf')
    return ImageFont.truetype(str(path),size) if path.exists() else ImageFont.load_default()

def circle(p,r,n=240):
    return [add(p,r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n)) for i in range(n)]

im=Image.new('RGB',(W,H),(10,13,20))
d=ImageDraw.Draw(im)
mask=Image.new('L',(W,H));ImageDraw.Draw(mask).polygon(FLOOR,fill=255)
floor=Image.new('RGB',(W,H),(42,46,58));fd=ImageDraw.Draw(floor)
for x in range(-2300,2301,65):
    fd.line(px([(x,-2300,0),(x,2300,0)]),fill=(65,69,81),width=1)
for y in range(-2300,2301,65):
    fd.line(px([(-2300,y,0),(2300,y,0)]),fill=(65,69,81),width=1)
im.paste(floor,(0,0),mask)
d.line(FLOOR+[FLOOR[0]],fill=(94,100,119),width=3)

# Continuous high rear cavern wall spans the separate bays. Organic boundary
# points are not certified ground-axis geometry and are intentionally irregular.
for i in range(10):
    p,q=at(*FLOOR[i]),at(*FLOOR[i+1])
    face(d,[p,q,add(q,z=140+20*((i+1)%3)),add(p,z=140+20*(i%3))],
         (24+2*(i%3),29+2*(i%3),39+2*(i%3)),(65,73,88))

# Correct world-circle projection: 324 pixels wide, 248.198 pixels tall.
ring=at(*ORIGIN);radius=450*SCALE/2
face(d,circle(ring,radius),(50,59,76),(128,139,158))
for ratio in [.91,.74,.62,.24]:
    pts=px(circle(ring,radius*ratio));d.line(pts+[pts[0]],fill=(106,118,142),width=3)
for theta in [i*math.pi/4 for i in range(8)]:
    p=add(ring,radius*.81*math.cos(theta),radius*.81*math.sin(theta))
    face(d,circle(p,19),(51,59,74),(118,126,142))

# Integrated monument: thick coherent frame, never freestanding spare columns.
p=at(*STATIONS['achievements']);w=138;depth=32;h=172
box(d,p,w,depth,15,(69,67,71),'achievements_plinth')
box(d,add(p,0,0,15),w*.82,depth*.55,h-30,(105,71,53),'achievements_relief')
for dx in [-w/2+10,w/2-10]:box(d,add(p,dx,0,15),20,depth,h-15,(71,73,83),'achievements_jamb')
box(d,add(p,0,0,h),w+10,depth+10,19,(77,81,94),'achievements_lintel')

# Dealer canopy support/table traces; cloth remains a free curved perimeter.
p=at(*STATIONS['dealer']);w=145;depth=95;h=148
box(d,add(p,0,0,0),105,50,52,(107,77,52),'dealer_counter')
roof=[]
for dx,dy in [(-w/2,-depth/2),(w/2,-depth/2),(w/2,depth/2),(-w/2,depth/2)]:
    box(d,add(p,dx,dy),9,9,h,(76,68,60),'dealer_support')
    roof.append(project(add(p,dx,dy,h)))
# Soft scalloped cloth has no cuboid analytic assertion.
r0,r1,r2,r3=roof
poly=[r0,((r0[0]+r1[0])/2,(r0[1]+r1[1])/2+12),r1,r2,
      ((r2[0]+r3[0])/2,(r2[1]+r3[1])/2+16),r3]
d.polygon(poly,fill=(102,37,48));d.line(poly+[poly[0]],fill=(152,74,75),width=2)

# Spectral niche is set in wall, crimson glow contained within its opening.
p=at(*STATIONS['spectral_recess']);w=75;h=131;depth=27
face(d,[add(p,-w/2),add(p,w/2),add(p,w/2,z=h),add(p,-w/2,z=h)],(76,17,35),(156,41,57))
for dx in [-w/2-8,w/2+8]:box(d,add(p,dx),16,depth,h+15,(55,58,71),'spectral_jamb')
box(d,add(p,z=h+2),w+34,depth,18,(62,65,78),'spectral_lintel')

# West service wing: measured independent positions, no compressed stacked row.
for key,w,dep,h,color in [
    ('armory',100,32,109,(64,59,60)),('library',104,37,123,(88,65,47)),
    ('stash',63,42,43,(99,73,48)),('merchant',125,77,54,(110,72,44))]:
    p=at(*STATIONS[key]);box(d,p,w,dep,h,color,key)
    if key=='merchant':
        for dx,dy in [(-w/2,-dep/2),(w/2,-dep/2)]:
            box(d,add(p,dx,dy),9,9,110,(81,65,49),'merchant_post')
        pts=px([add(p,-w/2-8,-dep/2-9,110),add(p,w/2+8,-dep/2-9,110),
                add(p,w/2+8,dep/2+9,95),add(p,-w/2-8,dep/2+9,95)])
        d.polygon(pts,fill=(116,43,44));d.line(pts+[pts[0]],fill=(160,76,67),width=2)

# Natural flame marker and broad same-level walking apron; no fire pedestal.
fire=STATIONS['campfire'];p=at(*fire)
pts=px(circle(p,46));d.line(pts+[pts[0]],fill=(107,84,58),width=2)
x,y=fire
for a in range(0,360,45):
    xx=x+24*math.cos(math.radians(a));yy=y+18*math.sin(math.radians(a))
    d.ellipse((xx-6,yy-5,xx+6,yy+5),fill=(98,92,84),outline=(142,138,129))
d.polygon([(x-14,y),(x-18,y-23),(x-6,y-19),(x-1,y-57),(x+7,y-36),(x+10,y-43),(x+20,y-16),(x+12,y+1)],fill=(213,83,25))
d.polygon([(x-7,y),(x-3,y-33),(x+9,y-13),(x+8,y)],fill=(255,182,53))

im.save(OUT/'Lobby-Camera-Layout-Guide.png')

# A separate labeled overlay keeps clean guide free of diagram words.
diagnostic=im.copy();dd=ImageDraw.Draw(diagnostic)
dd.text((34,24),'MIRRORED DEATH MUST DIE  /  CAMERA CONSTRUCTION',font=font(23),fill=(222,223,228))
dd.text((34,59),'Pitch -50 / yaw -45 / rigid axes +/-37.45372 degrees / world circle H:W = 0.766044',font=font(17),fill=(154,169,190))
for key,(x,y) in STATIONS.items():
    label=key.replace('_',' ').upper()
    dd.ellipse((x-4,y-4,x+4,y+4),fill=(255,213,123))
    dd.text((x+9,y+10),label,font=font(15),fill=(255,218,153),stroke_width=2,stroke_fill=(15,18,25))
for e in EDGES:
    a,b=e['screen'];dx,dy=b[0]-a[0],b[1]-a[1]
    e['absolute_angle_degrees']=math.degrees(math.atan2(abs(dy),abs(dx)))
    expected=90 if e['type']=='vertical' else ANGLE
    e['deviation_degrees']=abs(e['absolute_angle_degrees']-expected)
    assert e['deviation_degrees']<1e-9
    dd.line([a,b],fill=(88,217,209) if e['type']=='ground_axis' else (206,164,255),width=1)
dd.text((34,886),f'{len(EDGES)} analytic rigid edges verified. Cavern boundary and cloth are organic schematic forms.',font=font(17),fill=(163,180,199))
dd.text((34,911),'Topology guide only: no generated-painting accuracy, production geometry, collision or final art approval is implied.',font=font(15),fill=(143,153,172))
diagnostic.save(OUT/'Lobby-Camera-Layout-Diagnostic.png')

record=dict(
    description='Fresh concept-only construction guide for horizontally mirrored Death Must Die lobby.',
    canvas=[W,H],camera=dict(pitch=-50,yaw=-45,roll=0,orthographic=True,
    rigid_ground_axis_degrees=ANGLE,circle_height_width=S),
    dial=dict(screen_center=ORIGIN,source_native_width=450,overview_width=450*SCALE,
    overview_height=450*SCALE*S),native_offset_scale=SCALE,
    stations={k:dict(original_native_offset=OFFSETS[k],mirrored_screen_position=STATIONS[k]) for k in OFFSETS},
    cavern_boundary=dict(kind='manual observed topology approximation, not collision',screen_points=FLOOR),
    rigid_edges=EDGES,analytic_edge_count=len(EDGES),maximum_analytic_error_degrees=max(e['deviation_degrees'] for e in EDGES),
    limitations=['Organic cavern boundary is observational and approximate.',
    'Station native offsets mix serialized anchors and observed source-pixel anchors; see reference records.',
    'Mirrored station locations are exact to supplied offsets; final generated artwork requires separate review.',
    'Only guide structural edges are analytically verified. Cloth, flame and cavern silhouettes are not rigid boxes.'],
    sources=['Source/ProjectRogue/RogueWorldProjection.h','B:/Rogue/tmp/lobby-prompt-reference-20261008/DeathMustDie-MeasuredLobbySpecification.md',
    'B:/Rogue/tmp/lobby-prompt-reference-20261008/DeathMustDie-CavernGround-reference-inspection-only.png'])
(OUT/'Lobby-Camera-Layout-Geometry.json').write_text(json.dumps(record,indent=2),encoding='utf-8')
print(json.dumps(dict(guide=str(OUT/'Lobby-Camera-Layout-Guide.png'),rigid_edges=len(EDGES),max_error=record['maximum_analytic_error_degrees'])))
