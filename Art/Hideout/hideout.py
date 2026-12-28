"""The Hideout / original station models for Blender 4.0.
Run in background with --factory-startup --addons blender_mcp --python-exit-code 1.
Dimensions in UE cm. Local -Y is the front, becoming +Y in Unreal.
"""
from pathlib import Path
import sys, random

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'Gear'))
import parts
from parts import *
parts.export_dir=here
parts.tile_scale=3.3
rng=random.Random(4147)

def yaw(t):return Matrix.Rotation(t,3,'Z')
def tilt(t):return Matrix.Rotation(t,3,'Y')

def wheel(m,p,r,depth=3,rot=rx,n=24):
    # Rolled edges, not flat disks.
    lathe(m,p,[(.05,-depth/2),(r*.91,-depth/2),(r,-depth*.29),
               (r,depth*.29),(r*.91,depth/2),(.05,depth/2)],rot,n)

def bolt(x,y,z,r=2.75):
    wheel('Honey',(x,y,z),r,2.3,n=10)
    pad('Tape',(x,y-1.2,z),(r*1.3,.48,.68),0,tilt(rng.uniform(-1,1)))

def edge(m,p,w,h,r,t):
    contour(m,p,w,h,r,t,rz,4)

def rail(m,x,y,z,w,t):
    sweep(m,[(x-w*.5,y,z),(x-w*.5,y-6,z),(x-w*.5+4,y-11,z),
             (x+w*.5-4,y-11,z),(x+w*.5,y-6,z),(x+w*.5,y,z)],t,8)
    for sign in [-1,1]:wheel(m,(x+sign*w*.5,y,z),t*2.2,3,n=12)

def foot(x,y):
    wheel('Tape',(x,y,5),11,10,identity,16)
    wheel('Honey',(x,y,11),10,5,identity,16)

def dial(x,y,z,r):
    wheel('Honey',(x,y,z),r,7)
    wheel('Leaf',(x,y-4,z),r*.85,3)
    for i in range(13):
        a=(i-6)*.32
        pad('Tape' if i<10 else 'Oxide',(x+r*.62*sin(a),y-5.48,z+r*.62*cos(a)),
            (1.1,.8,3.+(i%3==0)*2),0,tilt(a))
    sweep('Oxide',[(x-r*.11,y-6,z-r*.15),(x+r*.32,y-6,z+r*.5)],1.2)
    wheel('Tape',(x,y-6,z),2.55,2,n=10)

def cord(m,r,points):
    # Smooth hand-bent cable around each control point.
    path=[points[0]]
    for a,b,c in zip(points,points[1:],points[2:]):
        a,b,c=map(Vector,(a,b,c))
        p=b.lerp(a,.31)
        q=b.lerp(c,.31)
        path.extend([p.lerp(b,i/4).lerp(b.lerp(q,i/4),i/4) for i in range(5)])
    sweep(m,path+[points[-1]],r)

def inlay(m,points,y,depth=1.):
    # Simple cut paper silhouette. Face the front of the cabinet.
    front=[(x,y,z) for x,z in points]
    back=[(x,y+depth,z) for x,z in points]
    n=len(points)
    g.add(m,front+back,[list(range(n)),list(reversed(range(n,2*n)))]+
          [((i+1)%n,i,i+n,(i+1)%n+n) for i in range(n)],False)

def star(x,y,z,r,m='Gold'):
    inlay(m,[(x+(r if i%2==0 else r*.48)*sin(-i*pi/5),
              z+(r if i%2==0 else r*.48)*cos(i*pi/5)) for i in range(10)],y,2)

def cap(x,y,z,w,h,material):
    pad('Wood',(x,y,z),(w,11,h),4)
    pad(material,(x,y-6,z),(w-8,5,h-8),3)
    edge('Honey',(x,y-9,z),w-9,h-9,4,1.8)
    for s in [-1,1]:bolt(x+s*(w/2-13),y-9,z)

def spin(m,x,y,z,r,w,count=8):
    ring(m,(x,y,z),r,w,rx,28)
    ring(m,(x,y,z),r*.37,w*.63,rx,14)
    for i in range(count):
        a=tau*i/count
        pad(m,(x+(r+w)*sin(a),y,z+(r+w)*cos(a)),(w*2.1,w*1.9,w*2.2),.55,tilt(a),1)

# 01 / A filing cabinet built out of miniature matchbox sleeves.
pad('Wood',(0,0,47),(322,154,94),4)
pad('Tape',(0,-76,47),(313,6,86),2)
for i in range(3):
    x=(i-1)*104
    for j in range(2):
        z=27+j*40
        m='Cloth' if i!=1 else 'Oxide'
        pad(m,(x,-80,z),(100,9,37),3)
        edge('Honey',(x,-85,z),92,29,4,1.05)
        rail('Honey',x,-85,z-4,36,2)
        for sign in [-1,1]:bolt(x+sign*33,-85,z,2.3)
        # Colour code and slot number marked with punched dots.
        for k in range(i+1):wheel('Fold',(x+5*(k-i*.5),-85,z+7),1.4,1.6,n=9)
for sign in [-1,1]:
    pad('Hide',(sign*159,0,48),(6,157,93),3)
    for z in [8,86]:bolt(sign*159,-78,z)
g.save('ToolChest')

# 02 / Postage-scale counter in a reclaimed wall cabinet with canvas
# awning. Actual brass weights, punch-tape till and loose coins.
for x in (-102,102):
    for y in (-48,48):foot(x,y)
    pad('Wood',(x,53,149),(14,17,278),3)
    pad('Honey',(x,53,253),(17,20,28),2)
    sweep('Honey',[(x,53,210),(x,-54,270)],3)
    sweep('Honey',[(x,53,284),(x,-59,272)],3)
pad('Wood',(0,62,192),(214,11,173),2.8)
pad('Cloth',(0,55,186),(188,7,141),2)
for z in (136,203):
    pad('Wood',(0,33,z),(195,48,6),2)
    pad('Honey',(0,10,z),(194,4,5),1.1)
# Spools and thread.
for i in range(4):
    x=-69+i*45
    m=['Oxide','Gold','Twine','Tape'][i]
    for z in [209,240]:wheel('Wood',(x,33,z),17,5,identity,18)
    wheel(m,(x,33,224),13.1,30,identity,18)
    for j in range(7):ring(m,(x,33,213+j*3.65),13,1.65,n=16,seg=5)
for i in range(7):
    x=-78+i*26
    m=['Hide','Tape','Gold','Oxide','Fold'][i%5]
    pad(m,(x,35,164),(23,29,45),2)
    pad('Fold',(x,20,168),(18,2,17),.4)
    for j in range(3):pad('Tape',(x,18,171-j*3),(11-j,1,1),0)
# Scallops cut in the edge, with the weave alternating per panel.
for k in range(9):
    color='Fold' if k%2 else 'Oxide'
    x=(k-4)*26
    pad(color,(x,0,279),(26.05,133,5),1.1,Matrix.Rotation(.13,3,'X'))
    inlay(color,[(x-13,-0+272),(x-13,254)]+
          [(x-13*cos(j*pi/12),254-12*sin(j*pi/12)) for j in range(1,13)]
          +[(x+13,272)],-68,3)
sweep('Honey',[(-119,-65,273),(119,-65,273)],2.6)
pad('Cloth',(0,0,60),(230,124,93),5)
pad('Wood',(0,0,112),(239,137,14),3)
for x in range(-100,101,25):pad('Wood',(x,-61,60),(18,6,78),2)
for z in (19,96):pad('Hide',(0,-64,z),(227,7,10),2)
cap(0,-71,60,111,61,'Tape')
for i in range(3):
    x=(i-1)*23
    wheel('Gold',(x,-81,60+(i==1)*7),12.3,3)
    ring('Honey',(x,-83,60+(i==1)*7),9.1,1,rx,16,5)
pad('Tape',(-49,-23,129),(76,57,20),5)
wheel('Honey',(-49,-23,153),9,37,identity)
dial(-49,-44,151,24)
lathe('Honey',(-49,-23,175),[(.2,0),(12,0),(32,9),(32,12),(12,3),(.2,3)],identity,28)
for x,h in [(20,4),(44,7),(68,3)]:
    for k in range(h):
        wheel('Gold',(x,-14,121+3.3*k),11,3.2,identity,18)
        if k==h-1:ring('Honey',(x,-14,123+3.3*k),8,.86,n=16,seg=5)
for x in [85,100]:
    lathe('Honey',(x,-41,119),[(.2,0),(7,0),(6,15),(3,16),(3,21),(5,21),(5,24),(.2,24)],n=14)
g.save('Outfitter')

# 03 / Hinges and inspection hatch on the front of the existing receiving
# bin. Stay below the stock tray so deposited items are never obscured.
pad('Tape',(0,0,0),(230,12,97),6)
edge('Honey',(0,-7,0),222,90,6,2.4)
for k,m in enumerate(('Gold','Wire','Lens')):
    x=(k-1)*70
    pad('Cloth',(x,-9,0),(64,9,72),4)
    edge('Honey',(x,-14,0),59,66,5,1.6)
    if k==0:
        for h in range(3):pad(m,(x-4+4*h,-15,-6+h*8),(28,5,6),2)
    elif k==1:spin(m,x,-16,4,13,3)
    else:
        pad('Honey',(x,-16,4),(28,3,28),1,tilt(pi/4))
        pad('Tape',(x,-18,4),(23,3,23),1,tilt(pi/4))
        pad(m,(x,-20,4),(14,3,14),1,tilt(pi/4))
    rail('Honey',x,-14,-22,26,1.55)
    for side in (-1,1):bolt(x+side*22,-14,25,2.1)
g.save('Vault')

# 04 / Pocket dispensary. A rolled bandage, spring-loaded latch, gauze
# jars, tablet pots, carrying handle and an enamel medical sign.
for x in (-67,67):
    for y in (-47,47):foot(x,y)
pad('Fold',(0,0,68),(162,118,111),10,n=5)
for z in (23,96):pad('Oxide',(0,0,z),(167,122,14),4)
for x in (-57,57):
    pad('Honey',(x,-61,89),(20,5,36),3)
    pad('Wire',(x,-64,82),(13,6,13),2)
    bolt(x,-67,82,3)
pad('Oxide',(0,-59,60),(64,7,49),5)
for w,h in [(13,36),(36,13)]:pad('Fold',(0,-64,60),(w,4,h),1)
pad('Cloth',(0,53,190),(165,13,142),3)
for x in (-77,77):pad('Wood',(x,17,193),(11,82,151),3)
for z in (128,187,263):
    pad('Wood',(0,10,z),(169,103,10),3)
    pad('Honey',(0,-42,z),(165,4,5),1)
for i in range(4):
    x=-53+i*35
    m='Oxide' if i%2 else 'Cloth'
    lathe('Leaf',(x,12,133),[(.1,0),(12,0),(14,4),(14,27),(9,32),(9,38),(.1,38)],n=18)
    wheel(m,(x,12,172),11,9,identity,18)
    pad(m,(x,-1,149),(16,3,16),2)
    for w,h in [(4,11),(11,4)]:pad('Fold',(x,-3,149),(w,1,h),0)
for i in range(3):
    x=(i-1)*47
    wheel('Twine',(x,4,215),23,64,n=20)
    for j in range(4):ring('Oat',(x,-29,215),6+j*4.5,2,rx,22,6)
    wheel('Hide',(x,-30,215),6,3,n=16)
    ring('Oxide',(x,-9,215),23,2.5,rx,22,6)
cap(0,-38,273,137,51,'Cloth')
for w,h in [(13,32),(32,13)]:pad('Lens',(0,-48,273),(w,3,h),1)
g.save('Clinic')

# 05 / Cut-paper atlas over the old single-contract sign. Pin trail follows
# furniture silhouettes across the floor plan, with three stamps at right.
pad('Wood',(0,0,0),(460,10,256),5)
pad('Hide',(0,-6,0),(449,7,243),5)
edge('Honey',(0,-10,0),446,240,6,2.5)
for x in (-213,213):
    for z in (-110,110):bolt(x,-10,z,4)
pad('Leaf',(-64,-11,0),(270,4,196),2,tilt(-.036))
for i in range(8):
    pad('Oat',(-180+i*32,-13.4,1),(.86,.96,177),0)
for j in range(6):
    pad('Oat',(-65,-13.4,-77+30*j),(252,.96,.86),0)
edge('Tape',(-65,-14,0),241,164,2,1.6)
for x,z,w,h in [(-133,-59,86,36),(-111,52,66,44),(-39,0,49,91),(32,11,38,81)]:
    pad('Wood',(x,-15,z),(w,2,h),2)
    edge('Hide',(x,-17,z),w,h,3,1)
# Compass rose.
for a in range(4):
    t=a*pi/2
    pts=[]
    for x,z in [(0,28),(-6,0),(6,0)]:
        pts.append((25+x*cos(t)+z*sin(t),-50+z*cos(t)-x*sin(t)))
    inlay('Oxide' if not a else 'Tape',pts,-17,1.4)
ring('Honey',(25,-18,-50),18,1.4,rx,32)
path=[(-140,-54),(-167,28),(-106,46),(-82,-16),(-38,15),(26,33)]
for i,(x,z) in enumerate(path):
    wheel('Honey',(x,-21,z),3,13,n=12)
    wheel('Oxide' if i else 'Cloth',(x,-28,z),6,6,n=16)
sweep('Oxide',[(x,-24,z) for x,z in path],1.92,7)
for j,m in enumerate(['Cloth','Oxide','Gold']):
    z=71-j*70
    pad('Fold',(140,-13,z),(108,4,58),2,tilt(.04*(-1)**j))
    pad(m,(119,-16,z),(46,2,46),2)
    for k in range(3):pad('Hide',(165-k,-16,z+8-k*8),(29-3*k,2,2),0)
    wheel('Honey',(135,-21,z+22),4.6,9,n=12)
    if j==0:spin('Fold',119,-19,z,11,2.6)
    if j==1:
        for w,h in [(9,35),(35,9)]:pad('Fold',(119,-19,z),(w,3,h),1)
    if j==2:star(119,-19,z,18,'Tape')
for s in [-1,1]:
    for k in range(2):pad('Twine',(-64+s*130,-16,87*(1-2*k)),(38,3,13),1,tilt(s*(1-2*k)*.72))
g.save('AtlasBoard')

# 06 / The damaged scale converter. The broken outer winding exposes
# the failed terminal on the right, waiting for the diagnostic gimbal.
pad('Tape',(0,0,10),(199,48,20),5)
pad('Cloth',(0,0,23),(192,47,20),4)
pad('Honey',(0,0,30),(196,49,4),1.5)
for s in [-1,1]:
    x=s*83
    pad('Cloth',(x,0,68),(18,35,79),4)
    pad('Honey',(x,0,65),(21,26,71),3)
    pad('Tape',(x,0,64),(24,18,69),2)
    for z in [43,68,99]:bolt(x,-19,z)
    wheel('Honey',(x,0,110),14,33,n=20)
    wheel('Tape',(x,-17,110),10,5,n=20)
    bolt(x,-21,110,5)
for r,w,m in [(82,6,'Tape'),(76,3,'Honey'),(70,3.5,'Cloth'),(65,1.4,'Wire')]:
    ring(m,(0,0,110),r,w,rx,64)
for k in range(12):
    a=tau*k/12
    p=Vector((77*sin(a),0,110+77*cos(a)))
    if k==2:
        for s in [-1,1]:
            path=[p+tilt(a)@Vector((s*u,-y,z)) for u,y,z in
                 [(17,0,2),(11,4,10),(8,8,21),(4,12,22)]]
            sweep('Oxide',path,2.6)
            sweep('Honey',[path[-1],path[-1]+Vector((2,-2,-2*s))],1.6)
        continue
    pad('Tape',p,(24,23,20),3,tilt(a))
    for i in range(5):
        contour('Honey',p+tilt(a)@Vector((-8+i*4,0,0)),25,21,5,1.62,tilt(a),3)
    wheel('Gold' if k%3 else 'Lens',(p.x,-14,p.z),3,4,n=12)
for i in range(56):
    a=tau*i/56
    pad('Fold' if i%7==0 else 'Honey',(62*sin(a),-5,110+62*cos(a)),
        (1.65,2,7 if i%7==0 else 3),.4,tilt(a),1)
for i in range(3):
    x=(i-1)*31
    pad('Tape',(x,-24,17),(25,5,9),2)
    pad('Oxide' if i else 'Lens',(x,-27,17),(20,2,5),1)
for s in [-1,1]:
    x=s*71
    for j in range(3):pad('Gold',(x+j*6-6,-25,18),(3,2.5,14),.4,tilt(-.32))
for j,m in enumerate(('Tape','Oxide')):
    x=-86+j*12
    cord(m,2.8,[(x,11,27),(x,22,44),(x,36,73),(x-6,45,108),(x-22,69,134),
                (x-36,85,136),(x-37,99,119),(x-32,99,90)])
g.save('Resizer')

# 07 / Canvas travelling trunk, moulded drawer fronts, hanging clothes
# and one pair of folding hangers made from bent paper clips.
for x in (-108,108):
    for y in (-48,48):foot(x,y)
pad('Cloth',(0,60,150),(260,13,277),5)
for s in (-1,1):
    x=124*s
    pad('Wood',(x,0,150),(15,132,281),3)
    for z in (31,269):
        pad('Hide',(x,0,z),(19,137,29),2)
        bolt(x,-68,z,3.5)
for z in (18,95,285):pad('Wood',(0,0,z),(263,132,14),4)
for s in [-1,1]:
    x=s*58
    pad('Cloth',(x,0,56),(112,118,58),4)
    edge('Honey',(x,-60,56),102,48,5,1.5)
    rail('Honey',x,-61,57,44,2.1)
    for k in [-1,1]:bolt(x+k*41,-60,56)
sweep('Wire',[(-122,5,251),(122,5,251)],4.2,12)
for i,m in enumerate(('Oxide','Gold','Cloth')):
    x=-72+i*72
    sweep('Wire',[(x,4,232),(x,4,243)]+
          [(x,5+7*sin(j*pi/9),251-7*cos(j*pi/9)) for j in range(15)],1.66)
    sweep('Honey',[(x,4,232),(x-29,4,210),(x+29,4,210)],2.2,8,True)
    # Padded front, both sleeves, collar and hem binding.
    pad(m,(x,5,168),(47,33,105),6,puff=.72)
    pad('Trim',(x,5,118),(47,33,8),3)
    for s in [-1,1]:
        pad(m,(x+s*25,5,181),(18,29,75),6,tilt(-s*.092),puff=.56)
        pad('Trim',(x+s*28,5,147),(17,29,7),2)
        pad('Oat',(x+s*8,-13,212),(11,5,21),1.3,tilt(s*.75))
        thread('Oat',(x+s*17,-12,132),(x+s*17,-12,192),.66,6)
    for j in range(4):wheel('Honey',(x,-14,193-j*17),2.45,3,n=10)
cap(0,-66,279,113,44,'Cloth')
sweep('Fold',[(0,-77,289),(-25,-77,273),(25,-77,273)],2.2,8,True)
g.save('Locker')

# 08 / Medal case. Empty die-cut ribbon mounts are filled independently.
pad('Wood',(0,35,63),(243,13,123),4)
pad('Cloth',(0,27,63),(229,8,111),4)
for s in [-1,1]:
    pad('Wood',(s*116,0,61),(11,101,118),3)
for z in (6,119):pad('Wood',(0,0,z),(247,113,12),3)
for x in [-73,0,73]:
    pad('Hide',(x,21,66),(65,6,81),4)
    edge('Honey',(x,17,66),62,77,5,1.2)
    ring('Honey',(x,15,61),23,1.6,rx,28)
    sweep('Wire',[(x,20,96),(x,-43,96)],2,10)
    wheel('Honey',(x,-46,96),4,6,n=12)
    pad('Tape',(x,-29,16),(61,37,10),3)
    pad('Honey',(x,-43,20),(56,4,6),1)
for s in [-1,1]:bolt(s*114,-56,119)
star(0,-58,120,9)
g.save('Showcase')

for s in [-1,1]:
    pad('Oxide',(s*7,0,10),(12,4,33),1,tilt(s*.46))
    pad('Fold',(s*7,-2,10),(3,1,32),.3,tilt(s*.46))
wheel('Honey',(0,0,-10),25,7)
wheel('Gold',(0,-4,-10),21,2)
ring('Fold',(0,-6,-10),18,1.1,rx,32)
star(0,-7,-10,16,'Honey')
g.save('Badge')

# Level 2 / sprung brass loupe and wide angle lamp. The spring is real
# winding geometry, with a cable feeding the hood through the knuckle.
wheel('Cloth',(0,0,5),28,10,identity)
ring('Honey',(0,0,8),25,2)
for x,z in [(0,25),(37,125),(-99,178)]:
    wheel('Cloth',(x,0,z),14,27)
    wheel('Honey',(x,-15,z),10,8)
    bolt(x,-20,z,6)
for off in [-6,6]:
    sweep('Honey',[(off,0,25),(37+off,0,125),(-102+off,0,178)],4)
sweep('Tape',[(0,0,8),(0,0,25),(37,0,125),(-99,0,178),(-117,-10,165)],4.6)
sweep('Wire',[(22+12*j/110+5*sin(tau*j/10),5*cos(tau*j/10),40+j*.45) for j in range(111)],1.32,6)
rot=tilt(.44)
lathe('Cloth',(-117,-10,165),[(9,15),(19,11),(21,-5),(47,-26),(50,-34),
                               (50,-39),(46,-39),(14,-7),(8,11)],rot,40)
ring('Honey',Vector((-117,-10,165))+rot@Vector((0,0,-38)),49,2.4,rot)
wheel('Lens',Vector((-117,-10,165))+rot@Vector((0,0,-36)),45,3,rot,32)
cord('Tape',2.3,[(0,16,4),(0,21,12),(56,34,110),(47,25,142),
                (-17,18,168),(-97,16,195),(-114,1,178)])
sweep('Wire',[(0,0,12),(-17,-18,55),(-55,-33,61)],3.2)
ring('Honey',(-85,-33,61),33,4,rx,44)
ring('Wire',(-85,-33,61),28,1.6,rx,44)
g.save('Loupe')

# Level 3 / overhead instrument bus in bent copper pipe, capillary clips,
# voltmeter and eight cone diffusers along the length of the room.
for j,m in enumerate(('Wire','Honey')):
    z=32-j*14
    cord(m,4.55,[(-736,-676,z),(-736,0,z),(736,0,z),(736,-676,z)])
    for s in [-1,1]:
        for y in (-665,-512,-326,-170):wheel('Honey',(s*736,y,z),6.4,12,n=14)
for i in range(8):
    x=-665+i*190
    for z in (18,32):wheel('Honey',(x,0,z),7.6,13,ry,12)
    pad('Cloth',(x,0,21),(25,24,43),3)
    lathe('Cloth',(x,0,-7),[(.3,10),(13,10),(26,-8),(26,-11),(22,-11),(.3,4)],n=22)
    ring('Honey',(x,0,-17),26,2,n=24)
    wheel('Lens',(x,0,-16),22,4,identity,22)
    for s in [-1,1]:bolt(x,-12,19+8*s)
for s in (-1,1):
    for v in (-648,-411,-229):
        pad('Cloth',(s*737,v,18),(22,45,64),3)
        for z in (18,32):wheel('Wire',(s*737,v,z),7,52,n=12)
        wheel('Lens',(s*737,v,-17),8,15,identity,14)
# Power bus hangs from the plywood soffit by pairs of clips.
for i in range(5):
    x=-570+i*285
    sweep('Tape',[(x,-9,53),(x,-9,13),(x,9,13),(x,9,53)],3.6,8)
    pad('Wood',(x,0,51),(25,54,6),1)
    for y in [-19,19]:wheel('Honey',(x,y,47),4,3,identity,12)
pad('Tape',(0,0,1),(156,46,81),9)
edge('Honey',(0,-24,1),146,72,9,2.5)
for s in [-1,1]:dial(34*s,-25,0,30)
g.save('Switchgear')

# Story 4 / hot-plug analyzer with a phosphor trace and banana jacks.
pad('Cloth',(0,0,50),(221,99,99),9)
pad('Honey',(0,-49,50),(212,9,90),5)
pad('Tape',(0,-54,50),(199,7,80),5)
pad('Cloth',(-25,-58,50),(113,8,63),8)
edge('Wire',(-25,-63,50),115,64,8,2.3)
for i in range(9):pad('Trim',(-73+i*12,-62.3,50),(.85,1,53),0)
for i in range(5):pad('Trim',(-25,-62.3,26+12*i),(101,1,.85),0)
sweep('Lens',[(-75+i,-64,50+11*sin(i*.2)+6*cos(i*.47)) for i in range(101)],1.47,6)
for z in [35,67]:
    wheel('Wire',(61,-60,z),14,10)
    wheel('Tape',(61,-65,z),11,7)
    pad('Fold',(61,-69,z+5),(1.75,1,9),.4,tilt(.4))
for x in (-93,93):
    for z in [16,84]:bolt(x,-58,z)
for i,m in enumerate(('Oxide','Tape')):
    x=91-i*10
    wheel('Honey',(x,-55,40+i*19),7,13,n=16)
    cord(m,3.1,[(x,-59,40+i*19),(x,-76,40+i*19),(x+37,-72,32),
                (x+49,-63,26),(x+37,-45,78),(x+23,-34,115),(x,-27,132)])
g.save('Analyzer')

# Independent drive rotates about the optical axis after the experiment.
for i in range(6):
    a=i*tau/6
    for j,m in enumerate(('Lens','Wire')):
        r=44+j*7
        sweep(m,[(r*sin(a+k*.041),0,r*cos(a+k*.041)) for k in range(21)],2.45)
    pad('Honey',(49*sin(a),0,49*cos(a)),(12,14,21),2.6,tilt(a))
    bolt(50*sin(a),-7,50*cos(a),3.8)
g.save('Gimbal')

# Assemble an editable copy with station-local FBX pivots intact.
layout={
    'ToolChest':(-2545,-5730,9,0), 'Outfitter':(-3363,-5390,9,-90),
    'Vault':(-2102,-5499,66,0), 'Clinic':(-1998,-4946,9,90),
    'AtlasBoard':(-1962,-5309,252,90), 'Resizer':(-2890,-5653,124,0),
    'Locker':(-3363,-5012,9,-90), 'Showcase':(-3270,-5695,218,0),
    'Badge':(-3270,-5652,289,0),'Loupe':(-2375,-5654,124,0),
    'Switchgear':(-2690,-5577,351,0),'Analyzer':(-2890,-5673,9,0),
    'Gimbal':(-2890,-5625,234,0)
}
for name,ob in objects.items():
    x,y,z,angle=layout[name]
    ob.location=Vector((x+2690,-y-4850,z))/3600
    ob.rotation_euler.z=radians(-angle)
for sign in (-1,1):
    ob=objects['Badge'].copy()
    ob.location.x+=73*sign/3600
    sc.collection.objects.link(ob)
for img in bpy.data.images:
    if img.filepath and img.users:
        p=Path(img.filepath)
        img.filepath='//../'+p.parent.name+'/'+p.name
bpy.ops.wm.save_as_mainfile(filepath=str(here/'Hideout.blend'),compress=True)
print('TD_HIDEOUT_EXPORT',len(objects),'models', 'MCP' if mcp else 'native')
