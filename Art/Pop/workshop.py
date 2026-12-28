"""Tiny Disaster Pop. Blender 4.0, background. Positions in game units.
Blender +Y faces the back of the alcove, UE +X runs along the bench.
"""
from pathlib import Path
import sys,random
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'Gear'))
import parts
from parts import *
parts.export_dir=here
parts.tile_scale=4.0
rng=random.Random(4715)
nap_only='--nap-only' in sys.argv
if nap_only:parts.args.append('preview')

def stock(name,src,tint,tile):
    palette[name]=palette[src][:4]+[tile/parts.tile_scale]
    mats[name]=mats[src].copy()
    mats[name].name=name
    mats[name].diffuse_color=(*tint,1)
    for node in mats[name].node_tree.nodes:
        if node.type=='MIX_RGB':node.inputs[2].default_value=(*tint,1)
stock('Kraft','Wood',(.72,.45,.23),1224)
stock('Teal','Tape',(.047,.19,.18),100)
stock('Vermilion','Tape',(.71,.135,.049),100)
stock('Beacon','Gold',(1,.52,.19),100)
stock('Azure','Gold',(.03,.81,.77),100)
stock('Moss','Cloth',(.14,.3,.092),140)
stock('Ivory','Oat',(.99,.83,.60),300)
stock('Night','Tape',(.025,.046,.075),84)
stock('Cork','Wood',(.51,.26,.13),900)
stock('Indigo','Cloth',(.14,.154,.178),110)
stock('Sky','Cloth',(.42,.57,.66),110)
stock('Palm','Cloth',(.02,.18,.196),110)
stock('Ocean','Cloth',(.07,.36,.34),110)
stock('Coral','Cloth',(.796,.28,.10),110)
stock('Sun','Cloth',(.965,.66,.245),110)
stock('Sand','Cloth',(.93,.85,.67),110)
for key in ['AmberNap','CharcoalNap','NaturalNap']:
    stock(key,'Oat',(.32,.28,.24),460)

def R(theta):return Matrix.Rotation(theta,3,'Z')
def tilt(theta):return Matrix.Rotation(theta,3,'Y')
def label(s,p,size,mat='Ivory',rot=rx):
    t=bpy.data.curves.new('Inlay','FONT')
    t.body=s;t.size=size;t.align_x='CENTER';t.align_y='CENTER'
    t.resolution_u=3;t.extrude=.18
    ob=bpy.data.objects.new(s,t)
    sc.collection.objects.link(ob)
    mesh=ob.to_mesh()
    g.add(mat,[Vector(p)+rot@v.co for v in mesh.vertices], [tuple(f.vertices) for f in mesh.polygons],False)
    ob.to_mesh_clear()
    bpy.data.objects.remove(ob,do_unlink=True)

def disc(m,p,r,depth=3,rot=rx,n=36):
    lathe(m,p,[(.04,-depth*.5),(r*.94,-depth*.5),(r,-depth*.3),(r,depth*.3),(r*.93,depth*.5),(.04,depth*.5)],rot,n)
def rivet(x,y,z,r=3):
    disc('Honey',(x,y,z),r,1.8,n=12)
    pad('Tape',(x,y-1,z),(r*1.4,.5,.55),0,tilt(rng.uniform(-1,1)))

# A salvaged parcel with a second exit left under the armrest. Corrugated
# liners have a real rolled lip. The dark skirting leaves floor height intact.
pad('Kraft',(0,515,4.5),(1548,1055,9),2)
pad('Kraft',(0,1040,211),(1548,16,416),3)
for left in (True,False):
    side=-763 if left else 763
    for lo,hi in ([(0,105),(341,1044)] if left else [(0,1044)]):
        pad('Kraft',(side,(lo+hi)/2,210),(17,hi-lo,418),2)
        pad('Hide',(side,(lo+hi)/2,15),(23,hi-lo,19),2)
    if left:
        pad('Kraft',(side,223,329),(17,236,179),3)
        pad('Hide',(side+8,223,247),(23,246,22),3)
        label('EXIT  02',(side+11,223,284),18,'Tape',R(pi/2)@rx)
    for s in (-1,1):pad('Fold',(side+s*7,-1,210),(2,8,418),.8)
    sweep('Kraft',[(side+6.2*cos(i*pi/2),-3,5+i*3.7) for i in range(112)],.86,5)
    pad('Hide',(side,522,412),(21,1044,20),3)
    pad('Wood',(side*.967,1015,210),(38,37,414),3)
    for i in range(7):rivet(side*.967,996,39+i*57)
    for z in (38,147,280,392):
        sweep('Tape',[(side*.974,998,z),(side*.974,960,z)],3)
for z in [16,410]:pad('Wood',(0,1026,z),(1490,20,19),3)

# Knit throw made from muted teal, warm ivory and brick yarn. Flat, walkable surface.
pad('Cloth',(15,325,12),(900,483,7),3)
for i in (-1,1):
    for offset,width,m in [(6,5,'Oat'),(17,9,'Reed'),(25,3,'Oat'),(39,9,'Trim'),(56,3,'Reed')]:
        pad(m,(15,325+i*(241-offset),15.92),(892,width,.94),.2)
    for k in range(46):
        x=-423+19*k
        for j in (-1,1):pad('Oat',(x,325+i*201,16.5),(3,13,1),.1,R(j*.76),1)
    for k in range(95):
        y=93+4.9*k
        sweep('Twine',[(15+i*447,y,12),(15+i*452,y,12),(15+i*466,y+rng.uniform(-1,1.6),10)],1.1,5)
for k in range(8):
    x=-343+100*k
    for j,m in [(31,'Reed'),(22,'Oat'),(14,'Oxide')]:
        sweep(m,[(x+j,325,16.7),(x,325+j*1.7,16.7),(x-j,325,16.7),(x,325-j*1.7,16.7)],1.5,5,True)

# Distinct layers of worn timber, brass fastenings and a support crossbar.
for i in range(4):
    pad('Wood',(-7,812+58*i,115),(835,57.5,16.6),2.3)
for x in [-367,346]:
    for y in (817,970):
        pad('Wood',(x,y,60),(29,31,102),3)
        pad('Honey',(x,y,17),(32,34,14),3)
        disc('Wire',(x,y,123),3,2,identity,12)
    pad('Wood',(x,897,96),(42,229,26),3)
    sweep('Tape',[(x-17,810,91),(x-17,922,30),(x-17,981,91)],2.6)
pad('Wood',(-7,970,43),(740,21,24),3)
pad('Hide',(-7,802,95),(772,21,25),2)
for i in range(12):rivet(-349+i*62,791,94,3.2)
# Sliding brass-handle drawers with a half-open stationery drawer.
for i,top in enumerate([218,113]):
    y=804-21*i
    pad('Teal',(top,888,67),(100,167,66),6)
    for j in (0,1):
        z=50+32*j
        pad('Wood',(top,y,z),(96,8,29),2)
        if i:pad('Wood',(top,y+11,z),(92,22,24),2)
        sweep('Honey',[(top-16,y-4,z),(top-16,y-11,z),(top+16,y-11,z),(top+16,y-4,z)],1.76)
        for side in (-1,1):rivet(top+35*side,y-4,z,1.9)
# Transparent space between the field coils. The moving rotor and active cells
# are separate meshes so progress can be read directly from the altar.
x=-49;y=901;z=249
pad('Tape',(x,y,134),(269,136,21),7)
pad('Teal',(x,y,152),(260,131,31),7)
pad('Honey',(x,y,166),(262,130,4),1.6)
pad('Tape',(x,y-66,151),(241,3,20),1)
label('P O P   /   0 1',(x-57,y-68,151),10,'Fold')
for i in range(3):
    at=x+18+36*i
    pad('Honey',(at,y-69,151),(28,4,14),1.8)
    pad('Teal',(at,y-71,151),(24,2,10),.7)
for side in (-1,1):
    sx=x+side*102
    pad('Honey',(sx,y,200),(14,38,70),3)
    pad('Teal',(sx,y,201),(22,29,72),3)
    disc('Wire',(sx,y-15,220),7,5)
    rivet(sx,y-18,220,3)
for r,d,m in [(105,6,'Tape'),(100,2,'Wire'),(96,5,'Honey'),(87,3,'Teal'),(80,1.5,'Azure')]:
    ring(m,(x,y,z),r,d,rx,80,8)
for j in range(8):
    a=j*tau/8
    point=Vector((x+96*sin(a),y,z+96*cos(a)))
    pad('Teal',point,(40,28,24),4,tilt(a))
    for i in range(8):
        center=point+tilt(a)@Vector((-13+3.65*i,0,0))
        contour('Honey',center,31,27,6,1.52,tilt(a),3)
for k in [-1,1]:
    disc('Tape',(x+k*111,y,249),14,25,ry)
    disc('Honey',(x+k*118,y,249),12,26,ry)
    pad('Wire',(x+k*108,y,225),(9,12,38),2)
for j in range(54):
    a=tau*j/54
    pad('Ivory' if j%3==0 else 'Honey',(x+89*sin(a),y-19,z+89*cos(a)),(1.7,2.4,6 if j%3==0 else 3.5),.2,tilt(a),1)
# Motor from a transistor radio, salvaged terminal blocks and two leads.
pad('Teal',(-269,907,154),(151,144,61),7)
pad('Honey',(-269,907,179),(152,145,5),2)
pad('Tape',(-269,833,152),(127,6,38),3)
for i in (-1,1):
    disc('Wire',(-269+i*40,826,152),11,11)
    disc('Vermilion' if i>0 else 'Tape',(-269+i*40,821,152),9,11)
disc('Night',(-269,826,152),17,8)
disc('Ivory',(-269,821,152),13,3)
sweep('Tape',[(-269,819,147),(-261,819,160)],.72)
for zz in [183,270]:
    disc('Wire',(-269,907,zz),54,10,identity)
disc('Tape',(-269,907,234),43,87,identity)
for k in range(5):ring('Honey',(-269,907,276+4*k),40,1.6)
for i in (-1,1):sweep('Vermilion' if i>0 else 'Tape',[(-269+i*27,907,294),(-269+i*27,905,307),
    (-191+i*5,903,307),(-178+i*5,883,282),(-178+i*5,879,259),(-158,897,249)],3.4,10)
# A hand-scribed ruler marks the unwanted height of the experiment.
pad('Wood',(-179,1020,244),(37,9,258),3)
for j in range(27):
    pad('Tape',(-190+3*(j%5==0),1015,127+j*9),(9+7*(j%5==0),2,1.1),0)
label('5',(-171,1014,306),15,'Tape')
pad('Cloth',(222,891,125),(240,187,3),2)
for j in range(9):
    pad('Oat',(118+j*25,891,126.8),(.75,183,.4),0)
    pad('Oat',(222,813+j*20,126.8),(232,.75,.4),0)
# Angle lamp, stamped steel rim, tension spring, braided cable and warm diffuser.
lx=339;ly=957
disc('Teal',(lx,ly,130),30,9,identity)
sweep('Teal',[(lx,ly,134),(lx,ly,151),(lx+33,ly,236),(lx-53,ly-33,302),(lx-68,ly-33,287)],5)
sweep('Honey',[(lx-10,ly,148),(lx+23,ly,233),(lx-59,ly-33,295)],2)
for px,py,pz in [(lx,ly,150),(lx+29,ly,235),(lx-54,ly-33,298)]:
    disc('Honey',(px,py,pz),9,14)
    rivet(px,py-8,pz,5)
angle=tilt(.47)
shade=(lx-67,ly-33,286)
lathe('Teal',shade,[(11,12),(15,7),(17,-7),(41,-26),(45,-35),(45,-39),(41,-39),(13,-5),(9,9)],angle)
ring('Honey',Vector(shade)+angle@Vector((0,0,-38)),44,1.7,angle)
disc('Beacon',Vector(shade)+angle@Vector((0,0,-36)),39,4,angle)
sweep('Tape',[(345,954,131),(357,965,132),(377,992,125),(381,1007,74),(371,1021,25),(100,1022,25)],2.1)
# Nest of matchboxes. A few match sticks in one open drawer.
for x in [-647,-504]:
    for k in range(4):
        z=36+k*49; y=870-23*(k==1 and x==-504)
        pad('Kraft',(x,890,z),(140,236,49),3)
        pad('Fold',(x,y-105,z),(131,17,43),3)
        pad('Oxide',(x,y-114,z),(118,5,34),2)
        pad('Ivory',(x,y-117,z),(80,2,22),.7)
        label(['01','02','03','04'][k],(x,y-118,z),14,'Tape')
        for side in (-1,1):rivet(x+50*side,y-117,z,2)
        if y<870:
            pad('Wood',(x,y-84,z-19),(128,39,6),1)
            for j in range(12):
                xx=x-50+9*j
                sweep('Fold',[(xx,y-94,z-11),(xx+2,y-55,z-11)],2.8,6)
                disc('Vermilion',(xx,y-94,z-11),4,13,n=10)
# Repurposed jam tin with trailing plant, curved two-face leaves and central veins.
px=-634;py=866
lathe('Wire',(px,py,207),[(1,0),(54,0),(54,89),(51,89),(51,5),(1,5)])
for i in range(10):ring('Wire',(px,py,214+i*8.8),53.8,1.75,n=32)
disc('Hide',(px,py,287),50,5,identity)
for i in range(19):
    a=2.4*i
    d=Vector((cos(a),sin(a),0));side=Vector((-sin(a),cos(a),0))
    p=Vector((px,py,286))
    root=p+d*rng.uniform(17,53)+Vector((0,0,rng.uniform(11,65)))
    sweep('Moss',[p,root],1.6,6)
    v=[];faces=[]
    for j in range(10):
        t=j/9
        mid=root+77*t*d+Vector((0,0,42*sin(2.1*t)-48*t*t))
        w=(.04+sin(t*pi)**.7)*22
        v.extend([mid-side*w,mid+Vector((0,0,5*sin(t*pi))),mid+side*w])
        if j:
            for k in range(2):
                n=(j-1)*3+k
                faces.append((n,n+3,n+4,n+1))
    g.add('Moss',v,faces)
    sweep('Ocean',v[1::3],.72,4)
# Component tray with three cradles. Success lights are linked to replicated progress.
pad('Cloth',(585,835,77),(257,322,137),17)
pad('Tape',(585,835,147),(263,336,21),7)
for dx in (-124,124):pad('Teal',(585+dx,835,175),(13,321,43),4)
for dy in (-157,157):
    pad('Teal',(585,835+dy,175),(261,14,43),4)
    pad('Honey',(585,835+dy,197),(261,14,5),2)
for i in [-1,0,1]:
    pad('Hide',(585+71*i,835,160),(65,260,6),2)
    pad('Honey',(585+71*i,671,85),(23,12,97),3)
    for zz in [46,114]:rivet(585+71*i,664,zz)
    pad('Tape',(585+71*i,661,83),(35,10,21),3)
    pad('Beacon',(585+71*i,655,83),(17,3,5),1)
label('I N P U T',(585,669,178),15)
# Instruments on the right hand board. A laboratory wiring plan engraved in relief.
RR=R(-pi/2)@rx
pad('Wood',(742,462,243),(25,491,278),5)
pad('Cloth',(727,462,243),(8,471,260),2)
label('P O P      /      0 1',(721,462,342),30,'Ivory',RR)
for i,s in enumerate(['AA','IC','36T']):
    y=462+(1-i)*137
    pad('Fold',(722,y,233),(5,121,149),2)
    disc('Honey',(716,y,297),7,6,ry)
    label(s,(718,y,183),17,'Tape',RR)
    if i==0:
        pad('Tape',(718,y,240),(5,30,67),1)
        pad('Honey',(718,y,267),(5,30,15),1)
        pad('Tape',(718,y,277),(5,13,6),1)
    if i==1:
        pad('Night',(718,y,240),(5,47,48),1)
        for j in (-1,1):
            for k in range(5):
                pad('Honey',(716,y+30*j,220+10*k),(5,12,4),1)
    if i==2:
        ring('Night',(715,y,240),23,4,ry)
        for j in range(10):
            a=tau*j/10
            pad('Night',(715,y+28*cos(a),240+28*sin(a)),(6,14,6),1,Matrix.Rotation(a,3,'X'))
for j in (-1,1):sweep('Oat',[(713,462+j*91,238),(713,462+j*51,238)],1)
# Garland. Cable with smooth sag and fluted amber shades.
for i in range(9):
    x=-693+173*i
    if i<8:
        sweep('Tape',[(x+173*k/16,853,412-20*sin(pi*k/16)) for k in range(17)],2.25)
    disc('Honey',(x,853,400),8,16,identity)
    lathe('Beacon',(x,853,384),[(1,-12),(9,-9),(12,-2),(11,5),(7,11),(1,11)],identity,16)
    ring('Honey',(x,853,395),11,1.3,n=20)
    sweep('Tape',[(x,853,411),(x,853,415),(x,1024,415)],1.8,6)
# Hidden service path and explorer's workshop number.
label('47',(729,130,136),48,'Gold',RR)
g.save('Den')

# A rotating aperture, each segment is a brass bracket holding a glass tube.
for j in range(6):
    for k in range(2):
        r=64+k*6
        sweep('Azure' if k==0 else 'Wire',[(r*sin(tau*(j+t/16*.82)/6),0,r*cos(tau*(j+t/16*.82)/6)) for t in range(17)],2.25)
    a=tau*j/6
    pad('Honey',(69*sin(a),0,69*cos(a)),(11,13,18),1.7,tilt(a))
    disc('Wire',(70*sin(a),-7,70*cos(a)),3,3,n=12)
g.save('Iris')
pad('Azure',(0,0,0),(22,2,8),.8)
g.save('Cell')

# The edge is woven in narrow bands. Distinct seams and bicolour twine loops.
for i in range(4):
    ang=i*pi/2
    rot=R(ang)
    w,d=(3402,3906) if i%2==0 else (3906,3402)
    for z,m,r,t in [(33,'Indigo',26,17),(33,'Oat',45,4),(33,'Reed',62,9),(33,'Indigo',93,49),
                    (33.5,'Oxide',120,7),(33,'Oat',140,12),(33,'Indigo',163,5)]:
        pad(m,rot@Vector((0,d-r,z)),(2*(w-r),t,1.5),.35,rot,1)
    count=int((2*w-226)/71)
    for b in range(count):
        x=(w-130)*(2*b/(count-1)-1)
        sweep('Oat', [rot@Vector((x+30*cos(t*pi/2),d-92+17*sin(t*pi/2),34.3)) for t in range(4)],1.45,4,True)
        pad('Reed',rot@Vector((x,d-92,34.1)),(11,11,1.7),.18,R(ang+.785),1)
    for k in range(2):
        n=int((2*w-30)/4)
        sweep('Trim' if k==0 else 'Reed',[rot@Vector((-(w-13)*(2*j/n-1),d-13+3*sin(j*.77+k*pi),26+4*cos(j*.77+k*pi))) for j in range(n+1)],3.85,5)
g.save('Selvage')

# Continuous short-pile wool. One periodic height patch is reused in all
# 10 cm tiles. Warp and weft change direction on alternating rows. Fine
# surface detail comes from two world-aligned scans in the UE material.
v=[];f=[]
steps=88
for k in range(steps+1):
    for j in range(steps+1):
        a=tau*j/steps
        b=tau*k/steps
        u=22*a+.56*sin(4*b+2*a)+.28*sin(7*b+6*a)
        w=18*b+.6*sin(3*a+5*b)+.14*sin(5*a-6*b)
        wool=.81*sin(u+.95*cos(9*b))+.48*cos(w+sin(u))+.24*sin(8*a-13*b)
        fluff=.15*cos(31*a+29*b)+.23*sin(28*a-31*b)
        v.append((360*(j/steps-.5),360*(k/steps-.5),2.87+wool+fluff))
        if k and j:
            q=len(v)-1
            f.append((q-steps-2,q-steps-1,q,q-1))
g.add('NaturalNap',v,f,True)
if nap_only:parts.args.remove('preview')
g.save('Nap')
if nap_only:parts.args.append('preview')

# Three original screenprint-style relief posters hang in the frames over the sofa.
# The narrow panorama traces a continuous estuary at dawn. Keep this print's
# sample offset stable as the number of stitches on the rug changes.
rng=random.Random(4715)
for _ in range(5898):rng.random()
def cut(m,pairs,depth,dx):
    g.add(m,[(x+dx,-depth,z) for x,z in pairs],[tuple(range(len(pairs)))],False)
def foliage(dx,x,z,a,L,W,depth,m):
    # Fine contrasting central veins and slightly asymmetric tips.
    p=Vector((x,z))
    d=Vector((cos(a),sin(a)))
    n=Vector((-d.y,d.x))
    points=[]
    for b in range(17):
        t=b/16
        mid=p+d*L*t+n*W*.41*sin(pi*t)
        points.extend([mid+n*(.05+W*sin(t*pi)**.88),mid-n*(.05+W*.71*sin(t*pi)**.88)])
    g.add(m,[(dx+u,-depth,v) for u,v in points],[(j,j+1,j+3,j+2) for j in range(0,32,2)],False)
    sweep('Sand',[(dx+p.x+d.x*L*t+n.x*W*.41*sin(pi*t),-depth-2,p.y+d.y*L*t+n.y*W*.41*sin(pi*t)) for t in [j/12 for j in range(11)]],3.6,5)
for i,anchor in enumerate([-.741,-.077,.584]):
    dx=anchor*3600
    pad('Sand',(dx,0,0),(1615,6,2494),1)
    disc('Sun' if i!=1 else 'Coral',(dx+[338,-57,-290][i],-9,567),[245,372,238][i],7,n=72)
    for s,m in enumerate(['Sky','Ocean','Palm','Indigo']):
        coords=[]
        for u in range(71):
            x=-805+1610*u/70
            q=(x+dx)/645
            h=238-304*s+160*sin(q*1.61+s)+38*sin(q*3.28+s*5)+27*cos(q*10.26+s)
            coords.extend([(x+dx,-20-s*5,h),(x+dx,-20-s*5,-1242)])
        g.add(m, coords,[(j,j+1,j+3,j+2) for j in range(0,140,2)],False)
    for j in range(23):
        xp=[385,-88,-270][i]+rng.uniform(-85,85)
        pad('Sun' if j%4 else 'Sand',(dx+xp,-41,-242-j*20),(rng.uniform(26,318),3,6),1,n=1)
    for j in range(4):
        x=dx+[-566,315,259][i]+rng.uniform(-167,166)
        z=588+rng.uniform(-40,435)
        f=rng.uniform(23,68)
        sweep('Indigo',[(x-f,-47,z+16),(x-f*.45,-47,z+11),(x,-47,z-6),(x+.45*f,-47,z+16),(x+f,-47,z+21)],5.5,6)
    for j in range(3):
        side=-1 if i==0 or i==1 and j==2 else 1
        root=Vector((side*(595+j*75),-1240))
        stem=[]
        for k in range(9):
            t=k/8
            p=root+Vector((-side*(509-j*178)*t*t,t*(764+j*309)))
            stem.append((dx+p.x,-49,p.y))
            if k%2==0 and k>0:
                a=1.57+side*(.61+.43*sin(k+j))
                foliage(dx,p.x,p.y,a,rng.uniform(188,373),rng.uniform(59,104),53+3*k+j,'Palm' if j%2==0 else 'Ocean')
        sweep('Indigo',stem,10,5)
g.save('Estuary')

# Separate the models for editing in Blender after exporting their own pivots.
objects['Iris'].location=Vector((-49,901,249))/3600
objects['Cell'].location=Vector((-31,829,151))/3600
objects['Estuary'].location.y=1.95
objects['Selvage'].location.y=-1.27
objects['Nap'].location.x=.31
for image in bpy.data.images:
    if image.filepath and image.users:image.filepath='//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
bpy.ops.wm.save_as_mainfile(filepath=str(here/'Workshop.blend'),compress=True)
print('POP_SET_EXPORT_SUCCESS',len(objects))
