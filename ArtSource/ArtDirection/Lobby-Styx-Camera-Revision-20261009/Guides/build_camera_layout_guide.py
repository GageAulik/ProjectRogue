"""Deterministic construction diagram, not production art or an edited image."""
from pathlib import Path
import json, math
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent
W, H = 1672, 941
S = math.sin(math.radians(50))
C = math.cos(math.radians(50))
Q = math.sqrt(.5)
ORIGIN = (835.0, 530.0)
RIGHT = (Q, Q, 0.0)
DOWN = (-S*Q, S*Q, -C)
UP = tuple(-v for v in DOWN)
FORWARD = (C*Q, -C*Q, -S)

def project(p):
    x, y, z = p
    return (ORIGIN[0] + Q*(x+y), ORIGIN[1] + S*Q*(-x+y)-C*z)

def ground_at(x, y):
    sx, sy = x-ORIGIN[0], y-ORIGIN[1]
    return ((sx-sy/S)/(2*Q), (sx+sy/S)/(2*Q), 0.0)

def offset(p, x=0, y=0, z=0):
    return (p[0]+x, p[1]+y, p[2]+z)

FLOOR_SCREEN = [(208,365),(328,337),(375,300),(530,276),(580,240),
    (780,235),(832,275),(961,276),(1033,301),(1290,340),(1405,373),
    (1534,453),(1550,560),(1490,621),(1380,690),(1250,710),(1175,688),
    (1085,769),(950,805),(845,772),(770,810),(640,805),(530,755),
    (430,834),(282,834),(207,765),(240,677),(286,635),(292,551),
    (207,510),(190,423)]
FLOOR = [ground_at(*p) for p in FLOOR_SCREEN]
MOSAIC_CENTER = ground_at(754,536)
MOSAIC_RADIUS = 213.0
STATIONS = [
    dict(id="memorial", label="Rear-wall Greek memorial", at=(421,369), dims=(206,39,190), color="#515970"),
    dict(id="dealer", label="Wall-attached teal awning", at=(720,321), dims=(227,141,181), color="#397177"),
    dict(id="spirit_door", label="Doorway within north wall", at=(1041,345), dims=(181,45,192), color="#447c79"),
    dict(id="library", label="Eastern service alcove", at=(1341,462), dims=(188,69,146), color="#77604c"),
    dict(id="armory", label="Wall-attached armory", at=(1450,548), dims=(145,50,145), color="#6b6470"),
    dict(id="merchant", label="Open wall-side merchant counter", at=(1190,614), dims=(165,87,78), color="#856140"),
]

def font(size=20):
    for path in ("C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf"):
        if Path(path).exists():
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()

def rgb(color):
    return tuple(int(color.lstrip("#")[i:i+2],16) for i in (0,2,4))

def shade(color, amount):
    return tuple(min(255, int(v*amount)) for v in rgb(color))

def poly(draw, points, fill, outline="#8791a2", width=2):
    points = [project(p) for p in points]
    draw.polygon(points, fill=fill)
    draw.line(points+[points[0]], fill=outline, width=width, joint="curve")

all_edges = []
def cuboid(draw, center, width, depth, height, color, record=None):
    a = offset(center,-width/2,-depth/2)
    b = offset(center,width/2,-depth/2)
    c = offset(center,width/2,depth/2)
    d = offset(center,-width/2,depth/2)
    top = [offset(p,z=height) for p in (a,b,c,d)]
    poly(draw,[a,d,top[3],top[0]],shade(color,.64))
    poly(draw,[d,c,top[2],top[3]],shade(color,.8))
    poly(draw,top,shade(color,1.2))
    if record:
        for i,j in ((0,1),(1,2),(2,3),(3,0)):
            all_edges.append(dict(station=record,kind="ground_axis",world=[top[i],top[j]],screen=[project(top[i]),project(top[j])]))
        all_edges.append(dict(station=record,kind="vertical",world=[d,top[3]],screen=[project(d),project(top[3])]))

def draw_station(draw, station, record=False):
    p = ground_at(*station["at"])
    w,d,h = station["dims"]
    color = station["color"]
    name = station["id"] if record else None
    if station["id"] == "dealer":
        # Rear supports connect to the wall; thin horizontal overhead awning,
        # plus a grounded substantial counter. No freestanding temple columns.
        # This grounded footprint is fully within the roof footprint. Compared
        # with the first draft it projects 65 px upward, clearing the mosaic.
        counter_x = -4.0
        counter_y = d/2+13-65/(S*Q)+counter_x
        assert abs(counter_x)+w*.82/2 <= w/2
        assert abs(counter_y)+59/2 <= d/2
        cuboid(draw,offset(p,counter_x,counter_y),w*.82,59,67,"#675643",name)
        for dx in (-w/2+12,w/2-12):
            cuboid(draw,offset(p,dx,-d/2+10),15,15,h,color)
        cuboid(draw,offset(p,0,0,h-8),w,d,8,color,name)
    elif station["id"] == "spirit_door":
        # Side jambs and lintel bound one doorway opening; no flanking statues.
        poly(draw,[offset(p,-w/2+22),offset(p,w/2-22),offset(p,w/2-22,z=h-28),offset(p,-w/2+22,z=h-28)],"#1d5557","#72aba0")
        for dx in (-w/2+12,w/2-12):
            cuboid(draw,offset(p,dx),24,d,h,"#4b576c",name)
        cuboid(draw,offset(p,0,0,h-24),w,d,24,"#4b576c",name)
    else:
        cuboid(draw,p,w,d,h,color,name)

def circle_points(center,r,n=240):
    return [offset(center,r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n)) for i in range(n)]

def render(diagnostic):
    image = Image.new("RGB",(W,H),"#101824")
    draw = ImageDraw.Draw(image)
    mask = Image.new("L",(W,H)); ImageDraw.Draw(mask).polygon(FLOOR_SCREEN,fill=255)
    grid = Image.new("RGB",(W,H),"#2e3b50")
    gd = ImageDraw.Draw(grid)
    for x in range(-1800,1801,90):
        gd.line([project((x,-1800,0)),project((x,1800,0))],fill="#43506a",width=1)
    for y in range(-1800,1801,90):
        gd.line([project((-1800,y,0)),project((1800,y,0))],fill="#43506a",width=1)
    image.paste(grid,(0,0),mask)
    draw.line(FLOOR_SCREEN+[FLOOR_SCREEN[0]],fill="#718098",width=4,joint="curve")
    # Solid back-wall strip has real vertical depth and connects every bay.
    for i in range(12):
        a,b = FLOOR[i],FLOOR[i+1]
        za,zb = 115+12*(i%3),115+12*((i+1)%3)
        poly(draw,[a,b,offset(b,z=zb),offset(a,z=za)],"#202b3b","#536079",2)
    poly(draw,circle_points(MOSAIC_CENTER,MOSAIC_RADIUS),"#384761","#9aa9c2",3)
    for r in (194,170,70):
        pts=[project(p) for p in circle_points(MOSAIC_CENTER,r)]
        draw.line(pts+[pts[0]],fill="#687e9e",width=3)
    for i in range(12):
        a=2*math.pi*i/12
        line=[project(offset(MOSAIC_CENTER,r*math.cos(a),r*math.sin(a))) for r in (173,193)]
        draw.line(line,fill="#91a1b6",width=4)
    # Broad abstract river ribbon belongs to the floor, not an elevated platform.
    for t in range(-80,81):
        p=offset(MOSAIC_CENTER,t,17*math.sin(t/25))
        s=project(p); draw.ellipse((s[0]-4,s[1]-3,s[0]+4,s[1]+3),fill="#789d9b")
    for station in STATIONS:
        draw_station(draw,station,record=not diagnostic)
    fire=ground_at(878,718)
    poly(draw,circle_points(fire,34),"#815336","#ca9452",3)
    flame=[project(offset(fire,-13,0)),project(offset(fire,13,0)),project(offset(fire,z=64))]
    draw.polygon(flame,fill="#dbac61")
    # Both service wing and entry remain connected without level changes.
    if diagnostic:
        draw.rectangle((30,23,W-31,82),fill="#121b29")
        draw.text((46,34),"CAMERA CONSTRUCTION: pitch -50 deg / yaw -45 deg / roll 0 / orthographic",font=font(24),fill="#e5e8ed")
        draw.text((48,862),"All floor Z=0. No stairs. No isolated columns. Thin grid follows world X/Y. Organic wall outlines are unconstrained.",font=font(19),fill="#c9d1dd")
        draw.text((48,890),"Circle ratio sin(50 deg)=0.76604444. Ground edges +/-37.45372 deg. World Z remains screen-vertical.",font=font(19),fill="#c9d1dd")
        for st in STATIONS:
            x,y=st["at"]
            draw.text((x-90,y+30),st["label"],font=font(16),fill="#ece4ca",stroke_width=2,stroke_fill="#101824")
        cx,cy=project(MOSAIC_CENTER)
        rx=MOSAIC_RADIUS; ry=rx*S
        draw.line([(cx-rx,cy),(cx+rx,cy)],fill="#dfbe83",width=2)
        draw.line([(cx,cy-ry),(cx,cy+ry)],fill="#dfbe83",width=2)
        draw.text((cx-116,cy+ry+17),"True ground circle: 426 x 326.34 px",font=font(18),fill="#ecd6b2")
        draw.text((282,782),"Continuous southwest entry",font=font(17),fill="#ece4ca")
        draw.text((850,771),"Same-level campfire",font=font(17),fill="#ece4ca")
    return image

render(False).save(OUT/"Lobby-Camera-Layout-Guide.png")
render(True).save(OUT/"Lobby-Camera-Layout-Diagnostic.png")

slope=math.degrees(math.atan(S))
checks=[]
for edge in all_edges:
    a,b=edge["screen"]
    dx,dy=b[0]-a[0],b[1]-a[1]
    if edge["kind"]=="vertical":
        error=abs(dx); passed=error<1e-9
    else:
        error=abs(abs(dy/dx)-S); passed=error<1e-9
    checks.append(dict(station=edge["station"],kind=edge["kind"],error=error,passed=passed))
assert all(c["passed"] for c in checks)
for p,s in zip(FLOOR,FLOOR_SCREEN):
    assert max(abs(a-b) for a,b in zip(project(p),s))<1e-9
assert all(p[2]==0 for p in FLOOR)
data=dict(purpose="New deterministic concept-construction diagram, not production artwork or rendered-game validation",canvas=[W,H],camera=dict(pitch=-50,yaw=-45,roll=0,projection="orthographic",basis_right=RIGHT,basis_down=DOWN,basis_up=UP,basis_forward=FORWARD),projection=dict(origin=ORIGIN,pixels_per_world_unit=1,formula="screen=(835+(X+Y)/sqrt(2),530+sin(50)*(Y-X)/sqrt(2)-cos(50)*Z)",ground_axis_angle_degrees=slope,ground_circle_minor_major_ratio=S),floor=dict(world_vertices=FLOOR,screen_vertices=FLOOR_SCREEN,z=0,stairs=0,isolated_columns=0),mosaic=dict(world_center=MOSAIC_CENTER,radius=MOSAIC_RADIUS,screen_width=2*MOSAIC_RADIUS,screen_height=2*MOSAIC_RADIUS*S),stations=[dict(**s,world_center=ground_at(*s["at"])) for s in STATIONS],fire=dict(world_center=ground_at(878,718),radius=34),structural_edges=all_edges,analytic_checks=checks)
(OUT/"Lobby-Camera-Layout-Geometry.json").write_text(json.dumps(data,indent=2),encoding="utf-8")
print(json.dumps(dict(outputs=[str(OUT/n) for n in ("Lobby-Camera-Layout-Guide.png","Lobby-Camera-Layout-Diagnostic.png","Lobby-Camera-Layout-Geometry.json")],angle=slope,circle_ratio=S,edges=len(checks),all_checks_passed=True)))
