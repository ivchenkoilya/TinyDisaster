"""Kitchen Chaos. Blender 4.0 --background --factory-startup --python kitchen.py
Author in UE apartment coordinates. Keep the 36x multiplier exclusively at import.
"""
from pathlib import Path
import random, sys, math
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'Gear'))
import parts
from parts import *
parts.export_dir=here
rng=random.Random(5489)
# Shared production PBRs. UV pitch in world units, independent of the object size.
for m,t in dict(Oak=2950,Plaster=3000,Ivory=990,Ceramic=850,Brass=460,Steel=900,
    Screen=600,Glass=710,Walnut=2400,Midnight=1200,Rust=640,Leaf=660,Moss=360,
    Terra=730,Paper=362,Linen=670,Canvas=760,Cardboard=1430,Rubber=270,
    Bulb=300,Blade=620,Sage=3600,Quartz=2300,Stone=2340,Olive=630,
    Pool=440,Glassware=200,Burner=450,Fog=440,Red=410).items():
    mats[m]=bpy.data.materials.new(m) if m not in mats else mats[m]
    palette[m]=[None,None,None,None,t]
for m,t in dict(Tape=550,Wire=470,Cloth=540,Oat=570,Honey=400,Gold=360).items(): palette[m][4]=t
def save(name,p=(0,0,0)):
    for v in g.v:
        v-=Vector(p)
        v.y=-v.y
    for f in g.f:f.reverse()
    g.save(name)
def box(m,x,y,z,w,d,h,r=8,rot=identity,n=3):
    pad(m,(x,y,z),(w,d,h),r,rot,n)
def rod(m,a,b,r=12,n=14):sweep(m,[a,b],r,n)
def rev(m,p,profile,n=48,rot=identity):lathe(m,p,profile,rot,n)
def disk(m,x,y,z,r,h,b=6,n=48):
    b=min(b,h*.45,r*.45)
    rev(m,(x,y,z),[(.03,0),(r-b,0),(r,b),(r,h-b),(r-b,h),(.03,h)],n)
def handle(x,y,z,w=540):
    sweep('Brass',[(x+a*w,y+b,z) for a,b in [(-.5,-5),(-.5,94),(-.48,118),(-.44,125),(.44,125),(.48,118),(.5,94),(.5,-5)]],20,16)
    for s in (-1,1):rod('Brass',(x+s*w/2,y-10,z),(x+s*w/2,y+24,z),39)
def face(x,z,w,h,material='Sage',y=-9970):
    box(material,x,y,z,w,72,h,14)
    for i in [-1,1]:
        box(material,x+(w-108)*i/2,y+43,z,108,24,h-10,7)
        box(material,x,y+43,z+(h-116)*i/2,w-210,24,112,7)
def dish(x,y,z,r=344,m='Ceramic'):
    rev(m,(x,y,z),[(.05,8),(.55*r,8),(.57*r,0),(.61*r,0),(.62*r,10),(.78*r,16),
        (.92*r,41),(r,54),(r,65),(.96*r,66),(.78*r,40),(.63*r,31),(.05,30)],64)
    ring('Brass',(x,y,z+64),r-8,3,n=64)
def mug(x,y,z,m='Rust',r=148):
    rev(m,(x,y,z),[(.05,1),(r*.8,0),(r*.93,19),(r,315),(r-6,324),(r-14,324),(r-18,316),(r*.8,37),(.05,27)])
    sweep(m,[(x+r-14+105*sin(pi*i/20),y,z+182+100*cos(pi*i/20)) for i in range(21)],22,14)
    ring('Ivory',(x,y,z+290),r-1.5,4)
def jar(x,y,z,r=138,h=446,m='Olive'):
    rev('Glassware',(x,y,z),[(.1,0),(r-19,0),(r,18),(r,h-72),(r-13,h-50),(r-14,h-20),(r-26,h-20),(r-18,h-79),(r-15,28),(.1,29)])
    disk(m,x,y,z+14,r-15,h*.74)
    disk('Brass',x,y,z+h-46,r-5,46)
    for k in (0,12,20):ring('Walnut',(x,y,z+h-39+k),r-4,3)
    rev('Paper',(x,y,z),[(r,h*.29),(r+3,h*.29),(r+3,h*.60),(r,h*.60)])
    for i in (-1,0,1):box('Midnight',x,y+r+5,z+h*.45+20*i,114-20*abs(i),5,6,2)
def fruit(x,y,z,r,m):
    rev(m,(x,y,z),[(.1,10),(.4*r,0),(.72*r,.22*r),(.93*r,.58*r),(r,1.09*r),(.86*r,1.6*r),(.55*r,1.75*r),(.26*r,1.72*r),(.1,1.53*r)],30)
    rod('Walnut',(x,y,z+1.49*r),(x+.22*r,y+6,z+2.05*r),max(3,r*.038))
    box('Leaf',x+r*.38,y,z+1.92*r,r*.58,r*.22,6,3,Matrix.Rotation(-.32,3,'Y'))
def plant(x,y,z,scale=1):
    rev('Terra',(x,y,z),[(1,0),(192,0),(240,353),(250,362),(250,399),(227,399),(221,362),(1,342)])
    disk('Walnut',x,y,z+345,228,32)
    for i in range(42):
        a=i*2.39996
        b=Vector((x+75*cos(a),y+75*sin(a),z+365))
        e=b+Vector((rng.uniform(130,390)*cos(a),rng.uniform(130,390)*sin(a),rng.uniform(210,630)))*scale
        rod('Moss',b,b.lerp(e,.85),6,6)
        v=[]
        for j in range(9):
            t=j/8
            mid=b.lerp(e,.38+.62*t)+Vector((0,0,110*sin(pi*t)))
            side=Vector((sin(a),-cos(a),.2))*max(1,92*sin(pi*t))
            v+=[mid-side,mid+Vector((0,0,26*sin(pi*t))),mid+side]
        f=[(j*3+k,j*3+k+1,j*3+k+4,j*3+k+3) for j in range(8) for k in range(2)]
        g.add('Leaf' if i%3 else 'Moss',v,f)
def packet(x,y,z,w,d,h,m):
    box('Cardboard',x,y,z+h/2,w,d,h,12)
    box(m,x,y,z+h*.5,w+4,d+4,h*.57,9)
    for i in range(4):
        box('Paper',x,y+d/2+3,z+h*(.42+i*.066),w*(.42 if i else .65),6,8,2)
    box('Paper',x,y,z+h+2,65,d,7,2)
def fork(x,y,z):
    box('Steel',x,y,z+11,41,464,19,9)
    box('Steel',x,y+253,z+22,86,106,18,8)
    for i in range(4):box('Steel',x-36+24*i,y+366,z+34,12,145,12,5,Matrix.Rotation(.12,3,'X'))
def place(x,y):
    dish(x,y,2701,399)
    fork(x-491,y-65,2700)
    box('Walnut',x+492,y-191,2724,55,351,42,18)
    box('Steel',x+495,y+168,2725,76,403,12,6)
    mug(x-350,y-607,2700,'Sage')
# A cased opening in the shared wall. No lip at the hardwood / tile joint.
box('Brass',-34415,-5508,-53,453,3106,108,2)
for y in [-7056,-3960]:
    box('Oak',-34405,y,3750,510,72,7500,7)
    box('Ivory',-34705,y,3760,114,237,7520,11)
box('Oak',-34400,-5508,7446,501,3070,88,7)
box('Ivory',-34704,-5508,7540,110,3344,174,10)
box('Plaster',-51800,-5600,4680,400,14000,9360,4)
box('Plaster',-43116,-12570,4680,17000,340,9360,4)
box('Plaster',-34450,-10340,4680,364,4170,9360,4)
box('Plaster',-43116,1380,1290,17008,360,2580,4)
box('Plaster',-43116,1380,8900,17008,360,980,4)
for x,w in [(-48925,5350),(-37066,4870)]:
    box('Plaster',x,1380,5490,w,360,5830,5)
box('Ivory',-43116,-5600,9510,17008,13650,300,3)
box('Canvas',-43116,-5600,-86,16968,13600,162,1)
for i in range(8):
    for j in range(7):
        box('Stone',-51600+(i+.5)*2121,-12400+(j+.5)*13600/7,-50,2111,13600/7-10,100,5,n=2)
for x,y,w,d in [(-51562,-5600,76,13600),(-43116,1162,16968,76),(-34670,-9730,76,5340),(-34670,-1370,76,5140)]:
    box('Ivory',x,y,148,w,d,296,15)
for x in (-46250,-44000,-41750,-39500):box('Ivory',x,1290,5500,136,245,5820,12)
for z in (2620,8300):box('Ivory',-42875,1180,z,6850,260,154,20)
box('Oak',-42875,970,2540,7320,780,124,22)
for i in range(15):
    box('Oak',-42875,873,8270-i*154,7180,210,24,7,Matrix.Rotation(-.38,3,'X'))
for x in (-45760,-39990):
    for y in (764,962):rod('Linen',(x,y,5950),(x,y,8320),8)
plant(-45460,804,2603)
plant(-40100,780,2603,.72)
# Oversized courtyard print uses the same source as the lounge windows.
g.add('Glass',[(-46250,1450,2480),(-39500,1450,2480),(-39500,1450,8470),(-46250,1450,8470)],[(0,1,2,3)],False)
# Shadow-gap and brass-trim pendant lights over the oak table.
for x in (-45000,-42200):
    disk('Rubber',x,-2330,9230,320,130)
    rod('Rubber',(x,-2330,9240),(x,-2330,6600),22)
    rev('Brass',(x,-2330,6640),[(.1,0),(105,0),(105,257),(94,299),(.1,299)])
    rev('Midnight',(x,-2330,5930),[(620,0),(661,0),(610,228),(504,439),(320,586),(107,728),(80,698),(292,540),(478,407),(591,206)])
    disk('Bulb',x,-2330,5943,613,53)
    ring('Brass',(x,-2330,5930),656,16,n=64)
save('Galley')
galley=objects['Galley']
mesh=galley.data
for polygon in mesh.polygons:
    if mesh.materials[polygon.material_index].name!='Glass':continue
    for l in polygon.loop_indices:
        v=mesh.vertices[mesh.loops[l].vertex_index].co*3600
        mesh.uv_layers.active.data[l].uv=((v.x+46250)/6750,(v.z-2480)/5990)
bpy.ops.export_scene.fbx(filepath=str(here/'SM_Galley.fbx'),use_selection=True,object_types={'MESH'},
    axis_forward='-Y',axis_up='Z',bake_anim=False,mesh_smooth_type='FACE',apply_unit_scale=True,use_triangles=True,add_leaf_bones=False)
# Rear cabinet run. Recessed toe space is an uninterrupted crawlway beneath three units.
for l,r in [(-48300,-45700),(-45700,-42900),(-42900,-39700),(-39700,-37500),(-37500,-35100)]:
    x=(l+r)/2; w=r-l
    for a in (l+114,r-114):
        for b in (-12050,-10360):
            disk('Rubber',a,b,0,83,462)
            ring('Steel',(a,b,96),83,12)
    for z in ((462,) if x==-44300 else (462,3070)):box('Oak',x,-11230,z,w,2170,84,10)
    for a in (l+44,r-44):box('Walnut',a,-11200,1770,88,2210,2620,6)
    box('Walnut',x,-12318,1810,w,134,2680,12)
    if x==-47000:
        box('Oak',x,-11230,1445,w-155,2200,70)
        box('Oak',x,-11230,2400,w-155,2200,70)
        for a in (-47820,-47500,-46500):jar(a,-11700,1480,138,480,'Rust')
        for i in range(5):dish(-46900,-11400,504+i*73,380)
    elif x==-41300:
        box('Screen',x,-10070,1640,w-81,156,2280,37)
        box('Steel',x,-9960,2822,w-68,146,515,25)
        for a in (-42400,-40200):
            rod('Rubber',(a,-9910,2830),(a,-9780,2830),142,40)
            rod('Steel',(a,-9804,2830),(a,-9768,2830),130,40)
            box('Midnight',a,-9759,2900,13,12,80,4)
        box('Screen',x,-9874,2830,790,22,280,9)
        for i in range(4):
            box('Steel',x-240+i*160,-9860,2830,44,15,95,3)
        box('Glass',x,-9970,1540,2450,73,1420,32)
        for i in range(14):box('Tape',x,-9926,980+i*84,2310,8,16,2)
        handle(x,-9900,2400,2730)
    else:
        for side in (-1,1):
            face(x+side*w*.25,1760,w*.5-19,2597)
            handle(x+side*330,-9880,2730,394)
# Actual cut-out sink with rolled lip and drain.
for x,w in ((-46775,3050),(-39125,8050)):
    box('Quartz',x,-11165,3170,w,2460,140,22,n=5)
for y,d in [(-12112,560),(-10178,484)]:
    box('Quartz',-44200,y,3170,2100,d,140,9)
box('Steel',-44200,-11130,2525,2090,1450,88,41)
for a in (-1,1):
    box('Steel',-44200+1011*a,-11130,2874,70,1430,764,28)
    box('Steel',-44200,-11130+685*a,2874,2080,78,762,27)
disk('Rubber',-44300,-11100,2570,192,11)
for i in range(6):ring('Steel',(-44300,-11100,2581),35+28*i,6)
for i in range(5):
    a=i*pi/5
    rod('Steel',(-44300+178*cos(a),-11100+178*sin(a),2584),(-44300-178*cos(a),-11100-178*sin(a),2584),6,7)
sweep('Steel',[(-44300,-12000,3250),(-44300,-12000,3990)]+[(-44300,-11550-450*cos(i*pi/32),3990+450*sin(i*pi/32)) for i in range(1,32)]+[(-44300,-11100,4050)],67,24)
disk('Steel',-44300,-12000,3240,133,200)
disk('Steel',-43600,-11850,3240,119,280)
rod('Steel',(-43600,-11850,3490),(-43600,-11130,3550),38)
disk('Rubber',-44300,-11100,4012,91,116)
# Mosaic ceramic backsplash with a staggered bond.
for j in range(6):
    for i in range(16):
        box('Ceramic' if (i+j)%4 else 'Ivory',-48000+i*840+(j%2)*420,-12354,3413+j*350,824,85,334,13,n=2)
for i in (0,1,2,4,5):
    x=-47400+i*2250
    box('Oak',x,-11740,6800,2236,1280,3350,15)
    face(x,6810,2204,3280,'Sage',-11067)
    handle(x,-11010,5440)
    box('Bulb',x,-11220,5110,2090,105,37,13)
box('Oak',-40000,-11620,5140,2500,1530,160,16)
box('Oak',-40000,-11620,6890,2500,1530,160,16)
for i in range(4):
    jar(-40900+i*475,-11555,6970,174,685-44*i,['Rust','Olive','Gold','Moss'][i])
for a in (-40870,-39110):mug(a,-11500,5221,'Midnight')
save('Casework')
# Refrigerator, inner shelves open to the room with a full moving gasket door.
for x in (-51230,-48570):box('Steel',x,-11170,3450,140,2400,6800,43)
for z in (330,6750):box('Steel',-49900,-11110,z,2800,2430,340,74)
box('Ivory',-49900,-12300,3500,2580,160,6290,13)
box('Tape',-49900,-11170,128,2540,2200,256,32)
for i in range(18):box('Steel',-51005+i*130,-10062,118,28,44,168,5)
for z in (810,2190,3700,5150):
    box('Glassware',-49900,-11150,z-35,2540,2100,70,16)
    box('Ivory',-49900,-10110,z-35,2550,68,70,14)
    box('Steel',-49900,-10072,z-31,2510,18,18,6)
for i in range(5):jar(-50900+i*467,-11795,2190,178,904-44*i,'Olive')
for i in range(3):packet(-50880+i*612,-11670,5150,560,630,1070,'Midnight' if i==1 else 'Rust')
for i in range(4):fruit(-50780+i*470,-11600,810,196,'Red')
for i in range(5):box('Bulb',-49900,-12195,6270-70*i,1290,23,19,4)
# Induction cooker, ceramic rings and cast iron pan.
box('Screen',-41300,-11170,3254,2960,1975,28,11)
for x,y,r in [(-41200,-10680,439),(-40400,-11630,311),(-42050,-11700,408),(-42235,-10700,328)]:
    ring('Steel',(x,y,3270),r,5,n=68)
    ring('Steel',(x,y,3270),r-55,2,n=68)
    for a in (-1,1):box('Steel',x+27*a,y,3272,20,104,4,2)
rev('Rubber',(-41200,-10680,3290),[(.1,0),(315,0),(350,15),(395,74),(450,196),(442,204),(428,200),(367,75),(317,31),(.1,30)],76)
ring('Steel',(-41200,-10680,3492),440,8,n=80)
rod('Steel',(-40800,-10680,3430),(-40400,-10680,3480),59,22)
box('Walnut',-40180,-10680,3494,675,163,113,53,Matrix.Rotation(-.076,3,'Y'),6)
for i in range(2):disk('Steel',-40344+i*201,-10680,3549+i*15,17,8)
# Retro gooseneck kettle and a separate rocker.
x,y=-38700,-10680
disk('Rubber',x,y,3240,370,78)
rev('Rust',(x,y,3300),[(1,0),(308,0),(347,54),(360,135),(340,398),(272,585),(227,637),(206,646),(.1,641)],64)
for z,r in ((3372,357),(3906,253),(3933,233)):ring('Steel',(x,y,z),r,11)
disk('Steel',x,y,3944,229,25)
disk('Walnut',x,y,3966,80,82)
sweep('Walnut',[(x+282+206*sin(i*pi/24),y,3630+241*cos(i*pi/24)) for i in range(25)],51,16)
sweep('Steel',[(x-282,y,3450),(x-410,y,3520),(x-468,y,3690),(x-521,y,3872),(x-574,y,3925),(x-631,y,3935)],58,24)
rod('Rubber',(x-632,y,3935),(x-637,y,3935),46,20)
sweep('Rubber',[(x+167,y-200,3280),(x+542,y-512,3261),(x+577,-12172,3261),(x+572,-12224,3850)],17,12)
box('Ivory',x+570,-12256,3880,390,110,390,40)
# Microwave, vent slots, keypad and turntable window.
box('Ivory',-36500,-11330,3835,2100,1820,1190,96,n=6)
box('Screen',-36600,-10392,3835,1700,74,1020,45)
box('Glass',-36750,-10345,3845,1200,29,726,72)
for i in range(23):box('Tape',-36750,-10320,3510+30*i,1130,10,6,3)
box('Steel',-36028,-10316,3820,98,141,850,44)
for i in range(3):
    for j in range(4):box('Rubber',-35810+99*i,-10340,3700+102*j,83,77,84,18)
box('Screen',-35700,-10365,4210,343,56,183,16)
for i in range(27):box('Midnight',-37400+31*i,-11460,4432,12,760,6,2)
save('Appliances')

# Dining room. Splayed, turned legs with stretchers. Cloth trails over the far edge.
box('Oak',-43600,-2250,2610,4800,2800,180,71,n=6)
for a in (-1,1):
    box('Walnut',-43600,-2250+a*1150,2420,4210,118,212,32)
    box('Walnut',-43600+a*2090,-2250,2420,120,2294,212,28)
    for b in (-1,1):
        x=-43600+2070*a;y=-2250+b*1140
        rev('Walnut',(x,y,0),[(1,0),(102,0),(103,76),(142,2200),(175,2400),(175,2540),(1,2540)],32)
        ring('Brass',(x,y,129),104,12)
for x,y,ang in [(-43600,-4970,0),(-44970,30,pi),(-47400,-2150,-pi/2)]:
    start=len(g.v)
    box('Walnut',0,0,1410,1505,1557,160,68)
    pad('Cloth',(0,0,1555),(1516,1569,158),74,n=5,puff=6)
    for a in (-1,1):
        for b in (-1,1):
            rod('Oak',(a*749,b*732,60),(a*571,b*591,1390),89)
            disk('Rubber',a*749,b*732,0,92,83)
        rod('Oak',(a*572,-660,1400),(a*652,-856,3190),79)
        rod('Oak',(a*677,680,496),(a*677,-679,496),48)
    for z in (2280,2850):
        for i in range(4):
            sweep('Oak',[(670*t,-803-(z-2270)*.12+134*t*t,z+67*i) for t in [j/9 for j in range(-9,10)]],45)
    for i in range(start,len(g.v)):g.v[i]=Vector((x,y,0))+Matrix.Rotation(ang,3,'Z')@g.v[i]
place(-44990,-1720)
place(-45400,-2970)
dish(-42300,-1630,2702,409,'Sage')
for a in range(5):fruit(-42300+205*cos(a*1.256),-1630+205*sin(a*1.256),2737,114,'Red' if a%2 else 'Olive')
fruit(-42300,-1630,2872,152,'Gold')
mug(-41800,-2590,2700,'Midnight')
# A woven runner and striped tea towel. Matching climbing paths defined in TinyClimb.cpp.
def drape(x,y,h,width,m,side=False):
    start=len(g.v)
    def point(t,z):
        return (t*width, 57+.069*(h-z)+18*sin(21*t+.00052*z)+8*sin(42*t),z+9*sin(11*t))
    rows=[[(t*width,-800,h+8) for t in [i/48-.5 for i in range(49)]]]
    rows+=[[(t*width,-7,h+6) for t in [i/48-.5 for i in range(49)]]]
    for j in range(39):
        rows.append([point(i/48-.5,h-31-j*(h-111)/38) for i in range(49)])
    for j in range(len(rows)-1):
        for i in range(48):
            tint='Oat' if j in (35,37) or i in (3,5,42,44) else m
            g.add(tint,[rows[j][i],rows[j][i+1],rows[j+1][i+1],rows[j+1][i]],[(0,1,2,3)])
    for i in range(49):
        p=Vector(rows[-1][i])
        sweep('Oat',[p,p+Vector((2,2,-28)),p+Vector((rng.uniform(-4,6),5,-61))],4,6)
    for i in range(start,len(g.v)):
        p=g.v[i]
        g.v[i]=Vector((x,y,0))+Vector((p.y,-p.x,p.z) if side else p)
save('Dining')
drape(-41200,-3100,2700,711,'Rust',True)
drape(-37800,-9930,3240,588,'Cloth')
save('Textiles')
# Dry goods, recycling, utility rail and a hidden route through a torn carton.
for i in range(4):packet(-47820+i*550,-11800,3240,504,510,650+i*76,['Rust','Sage','Midnight','Olive'][i])
plant(-48000,-10850,3240,.64)
for i in range(4):dish(-42580,-11750,3240+i*52,340)
jar(-39500,-11900,3240,184,606,'Rust')
jar(-39950,-11900,3240,124,401,'Olive')
rod('Brass',(-47900,-12100,4670),(-43350,-12100,4670),31)
for i in range(6):
    x=-46550+i*380
    ring('Steel',(x,-12060,4610),82,10,rx)
    rod('Walnut',(x,-12060,4565),(x,-12060,4030),32)
    if i%2:
        box('Steel',x,-12060,3950,220,38,327,18)
        for j in (-1,0,1):box('Midnight',x+j*55,-12035,3955,14,8,171,4)
    else:
        for a in range(6):
            sweep('Steel',[(x+115*cos(pi*a/6)*sin(tau*j/28),-12060+115*sin(pi*a/6)*sin(tau*j/28),3850+222*cos(tau*j/28)) for j in range(28)],6,6,True)
# Pedal bin, rolled rim, pivot and hinge.
x,y=-35930,-9010
rev('Steel',(x,y,0),[(1,0),(488,0),(557,55),(568,1275),(549,1406),(525,1399),(512,1320),(505,118),(1,110)],64)
disk('Rubber',x,y,1351,587,72)
disk('Steel',x,y,1423,567,49)
box('Rubber',x,y+577,129,372,345,56,22)
for i in range(5):box('Steel',x,y+542+i*36,163,300,13,12,4)
for i in (-1,1):box('Cardboard',-37800,-1760+i*659,300,1870,26,600,5)
box('Cardboard',-37800,-1760,593,1870,1330,30,6)
box('Paper',-37800,-1760,611,236,1380,9,3)
for i in range(3):packet(-36440-i*384,-2690,0,362,520,208+i*179,'Olive')
for i in range(3):packet(-37630+i*414,-1600,609,383,553,440-i*84,'Sage' if i==0 else 'Terra')
packet(-39800,-2240,0,823,1230,189,'Rust')
packet(-39143,-1750,0,488,790,410,'Olive')
# A stack of cookbooks beside the fridge, alternative access to the first shelf.
for i in range(4):
    x=-50660-45*i;w=1430-186*i;y=-6240-123*i;z=i*196
    box('Pages' if 'Pages' in mats else 'Paper',x,y,z+97,w,1200-i*124,166,17)
    m=['Rust','Sage','Walnut','Olive'][i]
    for k in (13,181):box(m,x,y,z+k,w+35,1228-i*124,26,12)
    box(m,x+w/2,y,z+96,50,1220-i*124,192,24)
# Wide tunnel under the credenza, spiced with bags and canisters.
for i in range(6):
    packet(-51050,-5180+i*542,0,830,513,240+i*178,'Sage' if i%2 else 'Rust')
for i in range(3):jar(-50980,-2280+i*420,0,181,654,'Olive')
save('Pantry')
# Pivoted doors, tray, electrical switches.
box('Ivory',1315,12,3520,2640,188,6500,79,n=6)
box('Rubber',1315,-83,3520,2580,31,6410,12)
box('Ivory',1315,-111,3520,2440,33,6200,14)
box('Steel',1315,114,2124,2606,15,40,7)
sweep('Brass',[(2460,80,2990),(2460,177,2990),(2460,200,3030),(2460,200,4510),(2460,177,4550),(2460,80,4550)],35,20)
for i in (0,1,2):
    box(['Terra','Sage','Midnight'][i],722+444*i,122,5210+91*i,430,39,477,20,Matrix.Rotation((i-1)*.14,3,'Y'))
    rod('Brass',(722+444*i,120,5400+91*i),(722+444*i,187,5400+91*i),57)
save('Fridge')
face(1100,1450,2326,1906,'Sage',0)
handle(1810,92,1900,376)
save('Cabinet')
face(0,0,2390,575,'Sage',0)
handle(0,92,65)
box('Oak',0,-895,-208,2310,1730,94,13)
for a in (-1,1):box('Oak',1110*a,-930,-32,75,1780,344,14)
for i in range(6):fork(-810+i*190,-1340,-158)
save('Drawer')
for name,m in [('Key','Brass'),('Power','Rust')]:
    box('Rubber',0,-34,0,174,73,157,23)
    box(m,0,0,0,141,67,118,20)
    box('Ivory',0,36,0,78,8,11,3)
    save(name)
# A tipping water glass, a dropped saucer and its overturned bowl.
rev('Glassware',(0,0,0),[(1,0),(115,0),(149,423),(136,423),(105,35),(1,35)])
ring('Steel',(0,0,423),142,6)
disk('Pool',0,0,26,117,258)
save('Tumbler')
dish(0,0,0,398,'Rust')
save('Saucer')
mug(0,0,0,'Sage',162)
save('Cup')
# Two-stage spiral heating element.
for r in range(106,440,35):ring('Burner',(0,0,0),r,12,n=64)
save('Coil')
# Lightweight water geometry, unit radius 1000. Concentric ripples receive material displacement.
# Round off the advancing edge to the floor. Match Water() in KitchenLife.cpp.
radii=[max(.001,i*.06) for i in range(16)]+[.925,.95,.975,.99,1.]
for j in range(len(radii)-1):
    v=[]
    for i in range(97):
        a=tau*i/96
        for s in radii[j:j+2]:
            r=s*(1000+7*sin(a*7)+4*sin(a*13))
            v.append((r*cos(a),r*sin(a),-200*max(0,(s-.9)*10)**2))
    g.add('Pool',v,[(i,i+1,i+3,i+2) for i in range(0,192,2)])
save('Puddle')
rod('Pool',(0,0,-1000),(0,0,0),36,20)
save('Jet')
# Delicate segmented steam streamers with cross-facing folds.
for i in range(7):
    a=i*tau/7
    v=[]
    for j in range(24):
        t=j/23
        r=45+121*t
        for s in (-1,1):
            w=(7+48*t)*s
            v.append((r*cos(a+3*t)+w*cos(a+8*t),r*sin(a+3*t)+w*sin(a+8*t),t*(810+21*i)))
    g.add('Fog',v,[(i,i+1,i+3,i+2) for i in range(0,46,2)])
save('Steam')
# Standalone physical props, pivots centred for Chaos.
fruit(0,0,-26,28,'Red')
save('Berry')
packet(0,0,-12,92,72,24,'Rust')
save('Wafer')
disk('Sage',0,0,-7,58,14)
for i in range(31):
    a=tau*i/31;rod('Brass',(56*cos(a),56*sin(a),-6),(56*cos(a),56*sin(a),6),3,6)
save('Lid')
pad('Cloth',(0,0,0),(124,79,38),16,n=5,puff=3)
box('Oat',35,0,0,17,85,43,5)
save('Roll')
print('KITCHEN_GEOMETRY_OK')
