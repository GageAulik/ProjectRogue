"""Original geometric blockouts: approved orthographic -50 pitch / -45 yaw.

No source artwork is read or changed. Coordinates below describe solid geometry;
the renderer projects each face with the same basis as RogueWorldProjection.
Cell order: portal, three-bowl shrine, tomb, low balustrade.
"""
from pathlib import Path
import math
import sys

sys.path.insert(0, 'B:/Rogue/.tools/art')
from PIL import Image, ImageDraw
import numpy as np

OUT = Path(__file__).with_name('Perspective-Geometry-Guide.png')
PITCH = math.radians(50)
S = math.sqrt(.5)
UP = (math.sin(PITCH)*S, -math.sin(PITCH)*S, math.cos(PITCH))
TOWARD = (-math.cos(PITCH)*S, math.cos(PITCH)*S, math.sin(PITCH))
SIZE, CELL = 2048, 1024
BACKGROUND = (236, 235, 229)


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def project(p):
    x, y, z = p
    return S*(x+y), -dot(p, UP)


def box(faces, x0, y0, z0, x1, y1, z1, shade=1):
    # Only the three camera-facing sides contribute to these opaque blockouts.
    # Top, negative-X front, and positive-Y right are visible from this camera.
    specs = [
        ([(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)], 193),
        ([(x0,y0,z0),(x0,y1,z0),(x0,y1,z1),(x0,y0,z1)], 141),
        ([(x0,y1,z0),(x1,y1,z0),(x1,y1,z1),(x0,y1,z1)], 111),
    ]
    for pts, value in specs:
        v = int(value*shade)
        faces.append((pts, (v,v,v)))


def cylinder(faces, x, y, z, radius, height, sides=12):
    ring = [(x+radius*math.cos(i*2*math.pi/sides),
             y+radius*math.sin(i*2*math.pi/sides)) for i in range(sides)]
    faces.append(([(a,b,z+height) for a,b in ring], (190,190,190)))
    for i in range(sides):
        j=(i+1)%sides
        a,b=ring[i];c,d=ring[j]
        normal=(math.cos((i+.5)*2*math.pi/sides),math.sin((i+.5)*2*math.pi/sides),0)
        if dot(normal,TOWARD)<=0:
            continue
        value=int(127+25*dot(normal,(-S,-S,0)))
        faces.append(([(a,b,z),(c,d,z),(c,d,z+height),(a,b,z+height)],(value,)*3))


def bowl(faces, x, y, z, radius):
    # The exposed basin has a broad polygonal rim and a dark recessed interior.
    cylinder(faces,x,y,z-radius*.45,radius*.42,radius*.22)
    sides=16
    outer=[(x+radius*math.cos(i*2*math.pi/sides),y+radius*math.sin(i*2*math.pi/sides),z) for i in range(sides)]
    lower=[(x+radius*.45*math.cos(i*2*math.pi/sides),y+radius*.45*math.sin(i*2*math.pi/sides),z-radius*.35) for i in range(sides)]
    inner=[(x+radius*.82*math.cos(i*2*math.pi/sides),y+radius*.82*math.sin(i*2*math.pi/sides),z-.8) for i in range(sides)]
    for i in range(sides):
        j=(i+1)%sides
        faces.append(([outer[i],outer[j],lower[j],lower[i]],(133,133,133)))
        faces.append(([outer[i],outer[j],inner[j],inner[i]],(202,202,202)))
    faces.append((inner,(89,89,89)))


def portal():
    f=[]
    for i in range(3):
        box(f,-115+i*22,-155+i*9,i*13,65,155-i*9,(i+1)*13)
    for y in (-111,111):
        box(f,-36,y-34,39,36,y+34,59)
        box(f,-27,y-25,59,27,y+25,254)
        box(f,-37,y-35,254,37,y+35,278)
    box(f,-35,-148,254,35,148,279)
    return f


def shrine():
    f=[]
    box(f,-138,-145,0,118,145,15)
    box(f,-119,-130,15,106,130,29)
    box(f,-91,-61,29,2,61,105)
    box(f,-99,-67,105,10,67,119)
    for y in (-93,93):
        box(f,28,y-26,29,80,y+26,49)
        box(f,33,y-21,49,75,y+21,193)
        box(f,25,y-30,193,84,y+30,211)
        bowl(f,54,y,229,29)
    bowl(f,-44,0,145,61)
    return f


def tomb():
    f=[]
    box(f,-82,-169,0,82,169,15)
    box(f,-65,-151,15,65,151,99)
    box(f,-78,-165,99,78,165,120)
    # A shallow inset suggests the front panel without changing its plane.
    box(f,-68,-111,31,-65,111,81,.86)
    return f


def balustrade():
    f=[]
    box(f,-36,-178,0,36,178,17)
    for y in (-147,147):
        box(f,-35,y-30,17,35,y+30,37)
        box(f,-27,y-22,37,27,y+22,133)
        box(f,-36,y-31,133,36,y+31,151)
    for y in (-87,-29,29,87):
        box(f,-19,y-18,17,19,y+18,30)
        cylinder(f,0,y,30,10,90)
        box(f,-18,y-17,120,18,y+17,132)
    box(f,-25,-148,129,25,148,146)
    return f


def render():
    pixels=np.zeros((SIZE,SIZE,3),dtype=np.uint8)
    pixels[:]=BACKGROUND
    depths=np.full((SIZE,SIZE),-np.inf)
    outlines=[]

    def triangle(vertices,color):
        (ax,ay,az),(bx,by,bz),(cx,cy,cz)=vertices
        x0=max(0,int(math.floor(min(ax,bx,cx))));x1=min(SIZE-1,int(math.ceil(max(ax,bx,cx))))
        y0=max(0,int(math.floor(min(ay,by,cy))));y1=min(SIZE-1,int(math.ceil(max(ay,by,cy))))
        divisor=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy)
        if abs(divisor)<1e-8:return
        yy,xx=np.mgrid[y0:y1+1,x0:x1+1]
        wa=((by-cy)*(xx-cx)+(cx-bx)*(yy-cy))/divisor
        wb=((cy-ay)*(xx-cx)+(ax-cx)*(yy-cy))/divisor
        wc=1-wa-wb
        z=wa*az+wb*bz+wc*cz
        view=depths[y0:y1+1,x0:x1+1]
        keep=(wa>=-1e-5)&(wb>=-1e-5)&(wc>=-1e-5)&(z>=view)
        view[keep]=z[keep]
        pixels[y0:y1+1,x0:x1+1][keep]=color
    for cell,faces in enumerate((portal(),shrine(),tomb(),balustrade())):
        points=[project(p) for pts,_ in faces for p in pts]
        x0,x1=min(p[0] for p in points),max(p[0] for p in points)
        y0,y1=min(p[1] for p in points),max(p[1] for p in points)
        # Uniform scaling preserves the exact projected angle in every cell.
        scale=min(790/(x1-x0),800/(y1-y0))
        ox=(cell%2)*CELL+CELL/2-(x0+x1)*scale/2
        oy=(cell//2)*CELL+CELL/2-(y0+y1)*scale/2
        for pts,color in faces:
            vertices=[(ox+project(p)[0]*scale,oy+project(p)[1]*scale,dot(p,TOWARD)) for p in pts]
            for i in range(1,len(vertices)-1):triangle([vertices[0],vertices[i],vertices[i+1]],color)
            outlines.extend(zip(vertices,vertices[1:]+vertices[:1]))
    # Depth-test thin edge lines as well, so far-side pedestals never draw
    # through a broad top face or nearer pillar.
    for a,b in outlines:
        count=max(2,int(math.hypot(b[0]-a[0],b[1]-a[1])*2))
        for t in np.linspace(0,1,count):
            x,y,z=(a[i]*(1-t)+b[i]*t for i in range(3));ix,iy=round(x),round(y)
            for dy,dx in ((0,0),(0,1),(1,0)):
                xx,yy=ix+dx,iy+dy
                if 0<=xx<SIZE and 0<=yy<SIZE and z>=depths[yy,xx]-.9:
                    pixels[yy,xx]=(78,78,78)
    Image.fromarray(pixels).save(OUT)
    print(OUT)
    print('Projected ground edge angle:',math.degrees(math.atan(math.sin(PITCH))))


if __name__=='__main__':
    render()
