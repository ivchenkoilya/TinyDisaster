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
stock('Teal','Tape',(.085,.093,.156),100)
stock('Vermilion','Tape',(.71,.135,.049),100)
stock('Beacon','Gold',(1,.52,.19),100)
stock('Azure','Gold',(.24,.53,.99),100)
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
font=bpy.data.fonts.load(str(Path(bpy.utils.system_resource("DATAFILES"))/"fonts"/"Inter.woff2"))
def label(s,p,size,mat='Ivory',rot=rx):
    t=bpy.data.curves.new('Inlay','FONT')
    t.font=font;t.body=s;t.size=size;t.align_x='CENTER';t.align_y='CENTER'
    t.resolution_u=3;t.extrude=.30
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
        label('ВЫХОД  02',(side+11,223,284),18,'Tape',R(pi/2)@rx)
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
label('ПР-01   /   5 СМ',(x-57,y-68,151),10,'Fold')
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
# Transformer windings terminate on paired porcelain stand-offs. Every
# lead stays above the bench, with strain relief where the braid turns.
for zz in [188,268]:
    disc('Wire',(-269,907,zz),51,8,identity)
    ring('Honey',(-269,907,zz),50,2.1)
disc('Tape',(-269,907,229),34,76,identity)
for k in range(18):ring('Honey',(-269,907,195+3.85*k),38,1.82,n=48)
for i in (-1,1):
    sweep('Wire',[(-269+i*46,907,188),(-269+i*46,907,278)],2.5,10)
    for k in range(4):
        disc('Ivory',(-269+i*24,907,276+k*6),10-k*.7,5,identity,18)
    disc('Honey',(-269+i*24,907,299),7,8,identity,16)
    mat='Vermilion' if i>0 else 'Tape'
    path=[(-269+i*24,907,301),(-269+i*24,907,311),(-262+i*24,907,321),
          (-248+i*18,904,325),(-221+i*9,893,321),(-196+i*7,880,309),
          (-181+i*4,874,287),(-181+i*4,877,265),(-176+i*4,887,253),
          (-173,901+i*3,249)]
    sweep(mat,path,3.4,10)
    for j in range(4):ring('Wire',(-269+i*24,907,302+j*2.3),3.6,.85,n=14)
    for k in range(8):pad('Wire',(-335+3.15*k+(111 if i>0 else 0),834,176),(1.1,3,7),.4)
for k in range(12):
    a=-2.31+k*.42
    pad('Tape',(-269+10*sin(a),818,152+10*cos(a)),(.8,1,3),0,tilt(a))
# Backplane punched with calibrated concentric rings, drive rails, central
# target and sliding sample sled on the optical bench.
for k in (-1,1):
    xx=-49+k*29
    sweep('Wire',[(xx,802,172),(xx,968,172)],3,12)
    for yy in (805,893,963):
        pad('Honey',(xx,yy,168),(12,10,13),1.8)
        rivet(xx,yy-5,169,2.4)
pad('Night',(-49,823,179),(77,59,8),3.5)
pad('Wire',(-49,823,184),(65,49,3),1)
for radius,material in ((19,'Honey'),(13,'Tape'),(6,'Azure')):
    ring(material,(-49,823,186),radius,1.2,n=34)
for k in range(15):pad('Honey',(-49+4*k-28,801,186),(.73,4+(k%5==0)*3,.9),.1)
pad('Night',(-49,977,249),(158,9,156),12)
for r in (17,39,58,68):ring('Wire',(-49,971,249),r,1.1,rx,60)
for k in range(32):
    a=k*tau/32
    pad('Azure' if k%8==0 else 'Honey',(-49+61*sin(a),970,249+61*cos(a)),(2,2,10 if k%4==0 else 4),.4,tilt(a))
for axis in [0,pi/2]:
    pad('Azure',(-49,969,249),(2.2,2,22),.4,tilt(axis))
# Ceramic terminal strip and patch cables run in a shallow chase along
# the rear edge, separated from the timber by brass saddle clips.
for i,m in enumerate(('Vermilion','Tape')):
    points=[(-322,962,151+i*10),(-338,983,153+i*10),(-335,1006,155+i*10),
            (-311,1014,153+i*10),(-245,1014,154+i*10),(-206,1010,152+i*10),
            (-190,990,150+i*10),(-188,960,150+i*10),(-174,947,150+i*10)]
    sweep(m,points,3.1)
# Shelf of spare fuses at the side of the workbench
for i in range(4):
    xx=-401+14*i
    disc('Wire',(xx,917,130),5,13,identity,16)
    disc('Vermilion' if i==0 else 'Indigo',(xx,917,141),5,11,identity,16)
    sweep('Wire',[(xx,917,145),(xx,917,150)],1.5)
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
lx=367;ly=873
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
sweep('Tape',[(384,873,131),(392,878,130),(394,906,129),(394,971,129),(395,1005,129),(395,1019,125),(395,1025,98),(395,1026,58)],2.1)
pad('Ivory',(395,1028,51),(35,8,40),3)
disc('Tape',(395,1024,51),10,9)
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
# Funnel with folded lips around the receiving area. Open front and low
# gate allow throwing in a component, with a status light for each channel.
pad('Night',(585,835,77),(250,322,133),14)
for k in (-1,1):
    pad('Honey',(585+k*118,835,82),(16,324,139),4)
    pad('Teal',(585+k*125,835,105),(9,274,73),4)
    for yy in range(749,939,16):
        pad('Wire',(585+k*130,yy,104),(2,7,47),.9)
pad('Teal',(585,835,147),(263,336,21),7)
for dx in (-124,124):
    pad('Teal',(585+dx,835,175),(13,321,43),4)
    pad('Honey',(585+dx,835,197),(13,321,4),1.2)
    for i in range(12):
        pad('Tape',(585+dx,690+26*i,199.1),(11,14,.6),.22,R(-.37))
pad('Teal',(585,992,175),(261,14,43),4)
pad('Honey',(585,992,197),(261,14,5),2)
for dx,w in [(-81,59),(-21,48),(62,101)]:
    pad('Trim',(585+dx,835,160),(w,260,6),2)
    for yy in (713,954):
        pad('Wire',(585+dx,yy,164),(w-4,7,3),1.4)
# Cable loom enters the side panel clear of the table and timber uprights.
for i,mat in enumerate(('Tape','Vermilion')):
    sweep(mat,[(451,808+i*18,87),(430,808+i*18,87),(418,808+i*18,96),
               (417,808+i*18,147),(410,808+i*18,162),(393,808+i*18,167),
               (377,808+i*18,160),(369,808+i*18,141),(357,808+i*18,137),
               (337,808+i*18,138),(295,808+i*18,146),(227,809+i*18,139),
               (146,810+i*18,142),(115,816+i*18,150),(102,850+i*12,151),(80,857+i*12,151)],3.1)
    disc('Honey',(454,808+i*18,87),8,14,ry)
pad('Wire',(585,671,107),(231,10,81),7)
pad('Night',(585,664,107),(221,6,73),3)

for i in [-1,0,1]:
    pad('Tape',(585+71*i,668,45),(49,13,22),3)
    pad('Honey',(585+71*i,660,45),(39,5,14),1)
    pad('Night',(585+71*i,656,45),(33,4,9),1)
for i in [-1,1]:
    for z in [80,133]:rivet(585+i*103,660,z)
    pad('Wire',(585+i*100,843,17),(34,281,15),3)
# Raised rolled brass edge surrounds a replaceable enamel assembly guide.
# The signs share a print sheet with receiver markings. Text is never
# triangulated, simplified or clipped by the static mesh build.
RR=R(-pi/2)@rx
pad('Wood',(742,418,232),(22,461,286),6)
pad('Honey',(729,418,232),(9,455,278),3)
pad('Tape',(723,418,232),(7,446,268),2.7)
for i in range(3):
    y=418+(1-i)*138
    for side in (-1,1):
        pad('Wire',(717,y+61*side,249),(5,1.9,112),.9)
        pad('Wire',(717,y,249+55.5*side),(5,122,1.8),.84)
    # Each lens is controlled by the same authoritative delivery bit as the tray.
    pad('Honey',(717,y,164),(4,34,9),1.93)
    pad('Tape',(714,y,164),(4,30,6),1.65)
for z in [121,344]:
    for y in [211,625]:
        disc('Honey',(717,y,z),4,4,ry,16)
        pad('Night',(714.8,y,z),(.6,5.5,.91),0,Matrix.Rotation(.35,3,'X'))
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
label('47',(735,130,136),38,'Gold',RR)
g.save('Den')
den_only='--den-only' in sys.argv
if den_only:parts.args.append('preview')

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

# Three individual full-bleed prints with normalized UVs, outside of the
# lighting bake and slightly ahead of the original card stock in the frames.
for i,anchor in enumerate([-.741,-.077,.584]):
    x=anchor*3600
    key='Print'+str(i+1)
    m=bpy.data.materials.new(key)
    m.use_nodes=True
    img=m.node_tree.nodes.new('ShaderNodeTexImage')
    img.image=bpy.data.images.load(str(here/(key+'.png')))
    m.node_tree.links.new(img.outputs['Color'],m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
    mesh=bpy.data.meshes.new(key)
    mesh.from_pydata([(x/3600+u*1615/3600,-.004,v*2494/3600) for u,v in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]],[],[(0,1,2,3)])
    mesh.materials.append(m)
    uv=mesh.uv_layers.new(name='UV0')
    for j,st in enumerate([(0,0),(1,0),(1,1),(0,1)]):uv.data[j].uv=st
    ob=bpy.data.objects.new('SM_'+key,mesh)
    sc.collection.objects.link(ob)
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob
    if not nap_only and not den_only:
        bpy.ops.export_scene.fbx(filepath=str(here/('SM_'+key+'.fbx')),use_selection=True,
            object_types={'MESH'},axis_forward='-Y',axis_up='Z',bake_anim=False,
            mesh_smooth_type='FACE',apply_unit_scale=True,use_triangles=True,add_leaf_bones=False)
    ob.location.y=1.95
# Separate the models for editing in Blender after exporting their own pivots.
objects['Iris'].location=Vector((-49,901,249))/3600
objects['Cell'].location=Vector((-31,829,151))/3600
objects['Selvage'].location.y=-1.27
objects['Nap'].location.x=.31
for image in bpy.data.images:
    if image.filepath and image.users:image.filepath='//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
bpy.ops.wm.save_as_mainfile(filepath=str(here/'Workshop.blend'),compress=True)
print('POP_SET_EXPORT_SUCCESS',len(objects))
