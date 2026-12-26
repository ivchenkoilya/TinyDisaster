"""Build and export the room. Blender 4.0 --background --factory-startup --python room.py"""
import os, json, random, math, bpy, bmesh
from math import sin,cos,pi,sqrt
from mathutils import Euler, Vector, Matrix
from pathlib import Path
out=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
R=random.Random(103)
t=2*pi
swatches={
 'Floor':('A57854',.36),'Oak':('C4966A',.46),'Walnut':('654632',.45),
 'Wicker':('C8A982',.68),'Sofa':('514C49',.83),'Linen':('C9B69F',.88),
 'Rug':('968D84',.91),'Canvas':('D9CDB8',.85),'Velvet':('727556',.75),
 'Curtain':('F3F0E8',.81),'Plaster':('D8CFC4',.84),'Ivory':('F2EEE2',.52),
 'Ceramic':('ECDABE',.22),'Glass':('B6C5C7',.1),'Screen':('14191E',.14),
 'Rubber':('222023',.56),'Steel':('A4A3A0',.24),'Brass':('BD934B',.28),
 'Cardboard':('AB8057',.85),'Paper':('E6D6BD',.76),'Ink':('312E30',.7),
 'Leather':('7E412D',.45),'Midnight':('2C3945',.69),'Rust':('AB422D',.57),
 'Moss':('435227',.53),'Leaf':('798A37',.58),'Terra':('AE6346',.76),
 'Bulb':('FFBB57',.38),'Sky':('E8F6FF',.85),'Facade':('C0BEB6',.9),
 'Blueglass':('6C8196',.26)}
materials={}
for name,(col,rough) in swatches.items():
    a=bpy.data.materials.new(name)
    a.diffuse_color=(*[(v/255)**2.2 for v in bytes.fromhex(col)],1)
    a.roughness=rough
    if name in ('Brass','Steel'): a.metallic=.88
    materials[name]=a
(out/'palette.json').write_text(json.dumps({k:dict(hex=c,roughness=v,linear=list(materials[k].diffuse_color)[:3]) for k,(c,v) in swatches.items()},indent=2))

# Components share a local metre grid. Active groups collapse into one mesh per furniture assembly.
class Assembly:
    def __init__(self,key):
        self.key=key; self.vertices=[]; self.faces=[]; self.flags=[]
    def add(self,verts,faces,m,smooth=False):
        i=len(self.vertices)
        self.vertices.extend(verts)
        for poly in faces:
            self.faces.append(tuple(i+j for j in poly))
            self.flags.append((m,smooth))
    def finish(self):
        me=bpy.data.meshes.new(self.key); me.from_pydata(self.vertices,[],self.faces); me.update()
        slots=list(dict.fromkeys(m for m,_ in self.flags))
        for m in slots: me.materials.append(materials[m])
        uv=me.uv_layers.new(name='Metres')
        for poly,(m,smooth) in zip(me.polygons,self.flags):
            poly.material_index=slots.index(m)
            poly.use_smooth=smooth and (smooth==True or max(map(abs,poly.normal))<.9998)
            l=max(range(3),key=lambda v:abs(poly.normal[v]))
            u,v=[(1,2),(0,2),(0,1)][l]
            for j in poly.loop_indices:
                p=self.vertices[me.loops[j].vertex_index]
                uv.data[j].uv=(p[u],p[v])
        ob=bpy.data.objects.new(self.key,me)
        bpy.context.collection.objects.link(ob)
        print(self.key,len(self.faces),slots,flush=True)
def box(m,p,d,b=0,r=(0,0,0),n=2):
    bm=bmesh.new()
    bmesh.ops.create_cube(bm,size=1)
    bm.transform(Matrix.Diagonal(Vector((*d,1))))
    if b:
        bmesh.ops.bevel(bm,geom=list(bm.edges),offset=min(min(d)*.48,b),segments=n,affect='EDGES',profile=.5)
    bm.verts.index_update()
    rot=Euler(r).to_matrix()
    g.add([tuple(Vector(p)+rot@v.co) for v in bm.verts],[[v.index for v in f.verts] for f in bm.faces],m,'round' if b else False)
    bm.free()
def tube(m,points,r=.001,n=7,loop=False):
    path=[Vector(a) for a in points]
    basis=None;vs=[];fs=[]
    for i,p in enumerate(path):
        norm=(path[(i+1)%len(path) if i<len(path)-1 or loop else i]-path[i-1 if i or loop else i]).normalized()
        if basis is None or abs(basis.dot(norm))>.98: basis=norm.orthogonal().normalized()
        side=norm.cross(basis).normalized();basis=side.cross(norm).normalized()
        for j in range(n):
            vs.append(tuple(p+r*(basis*cos(t*j/n)+side*sin(t*j/n))))
            if i<len(path)-1 or loop:
                a=i*n+j;b=i*n+(j+1)%n;N=len(path)*n
                fs.append((a,b,(b+n)%N,(a+n)%N))
    if not loop: fs.extend([tuple(reversed(range(n))),tuple(range(len(vs)-n,len(vs)))])
    g.add(vs,fs,m,True)
def lathe(m,p,profile,n=24,r=(0,0,0),caps=True):
    rot=Euler(r).to_matrix();vs=[];fs=[]
    for i,(z,radius) in enumerate(profile):
        for j in range(n):
            vs.append(tuple(Vector(p)+rot@Vector((radius*cos(j*t/n),radius*sin(j*t/n),z))))
            if i<len(profile)-1:
                a=i*n+j;b=i*n+(j+1)%n
                fs.append((a,b,b+n,a+n))
    g.add(vs,fs,m,True)
    if caps:
        g.add(vs[:n]+vs[-n:],[tuple(reversed(range(n))),tuple(range(n,2*n))],m)
def sheet(m,u,v,fn,flip=False):
    vs=[fn(i/u,j/v) for j in range(v+1) for i in range(u+1)]
    fs=[]
    for j in range(v):
        for i in range(u):
            k=(u+1)*j+i
            f=(k,k+1,k+2+u,k+1+u)
            fs.append(f[::-1] if flip else f)
    g.add(vs,fs,m,True)
def spow(a,e):return math.copysign(abs(a)**e,a)
def cushion(m,p,d,r=(0,0,0),e=.33):
    rot=Euler(r).to_matrix()
    def pt(u,v):
        a=t*u;b=(v-.5)*pi*.998
        x=spow(cos(b)*cos(a),e);y=spow(cos(b)*sin(a),e);z=spow(sin(b),e)
        return tuple(Vector(p)+rot@Vector((x*d[0]*.5,y*d[1]*.5,z*d[2]*.5+sin(13*y+x*2)*.0015)))
    sheet(m,48,18,pt)
    for v in (.277,.723):tube(m,[pt(j/90,v) for j in range(90)],.0026,6,True)
def book(x,y,z,w,d,h,m,angle=0):
    for dz in [.0015,h-.0015]:box(m,(x,y,z+dz),(w,d,.003),.001,(0,0,angle))
    box('Paper',(x,y,z+h*.5),(w-.006,d-.006,h-.004),.002,(0,0,angle))
    box(m,(x+sin(angle)*(d-.004)*.5,y-cos(angle)*(d-.004)*.5,z+h*.5),(w,.006,h),.003,(0,0,angle))
    for dx in [-.36,-.32,.34]:
        box('Brass',(x+sin(angle)*(d+.002)*.5+cos(angle)*dx*w,y-cos(angle)*(d+.002)*.5+sin(angle)*dx*w,z+h*.5),(.002,.001,h*.82),.0003,(0,0,angle),1)
def mug(x,y,z):
    lathe('Ceramic',(x,y,z),[(0,.033),(.002,.034),(.008,.034),(.011,.039),(.018,.041),(.094,.044),(.096,.043),(.096,.041),(.094,.040),(.015,.037)],36)
    tube('Ceramic',[(x+.039+.029*sin(pi*i/20),y,z+.053+.03*cos(pi*i/20)) for i in range(21)],.0055,12)
    lathe('Walnut',(x,y,z),[(.078,.04),(.079,.04)])
def plant(x,y,z,size=1,m='Ceramic'):
    def tr(pt):return tuple(Vector((x,y,z))+size*Vector(pt))
    lathe(m,(x,y,z),[(a*size,b*size) for a,b in [(0,.064),(.004,.066),(.136,.083),(.139,.084),(.14,.078),(.121,.076)]],32)
    lathe('Walnut',(x,y,z),[(.122*size,.077*size),(.124*size,.077*size)])
    for i in range(28):
        a=i*2.4;l=R.uniform(.07,.16);h=R.uniform(.16,.4)
        radial=Vector((cos(a),sin(a),0));across=Vector((-sin(a),cos(a),0));up=Vector((0,0,1))
        stem=radial*l*.61+up*h
        tube('Moss',[tr(up*.12),tr(up*(h*.56+.05)+radial*l*.18),tr(stem)],.0019*size,5)
        def leaf(u,v):
            s=v*2-1
            return tr(stem+radial*(u*.103)+across*(s*.039*max(0,sin(pi*u**.77))**.7)+up*(.035*sin(pi*u)-.047*u*u-.014*abs(s)*sin(u*pi)))
        c='Leaf' if i%3 else 'Moss'
        sheet(c,8,4,leaf);sheet(c,8,4,leaf,True)

g=Assembly('Apartment')
box('Walnut',(0,0,-.023),(4.62,3.82,.025))
for i in range(25):
    y=-1.9+(i+.5)*.152
    x=-2.3
    while x<2.299:
        end=min(2.3,x+(R.uniform(.34,1.4) if x< -2.2 else 1.44))
        box('Floor',((x+end)*.5,y,-.006),(end-x-.00035,.15165,.012),.00056)
        x=end
box('Ivory',(0,0,2.65),(4.8,4,.1))
for side in [-1,1]:
    box('Plaster',(side*2.36,0,1.3),(.12,4,2.6))
    box('Plaster',(side*1.775,1.96,1.3),(1.05,.12,2.6))
    box('Ivory',(side*2.292,0,.043),(.016,3.8,.086),.0025)
    box('Ivory',(0,side*1.892,.043),(4.6,.016,.086),.0025)
box('Plaster',(0,-1.96,1.3),(4.6,.12,2.6))
box('Plaster',(0,1.96,.345),(2.5,.12,.69))
box('Plaster',(0,1.96,2.47),(2.5,.12,.26))
for x in [-1.53,1.25]:
    box('Walnut',(x,-1.877,1.045),(.908,.045,2.09),.003)
    box('Ivory',(x,-1.848,1.053),(.868,.028,2.076),.003)
    for dz in [.27,1.07,1.97]:
        box('Oak',(x,-1.833,dz),(.85,.004,.009),.001)
    for side in [-1,1]:box('Ivory',(x+side*.47,-1.858,1.06),(.082,.095,2.12),.004)
    box('Ivory',(x,-1.858,2.142),(1.024,.095,.065),.005)
    lathe('Steel',(x+.34,-1.832,1.01),[(0,.027),(.013,.027)],24,(-pi/2,0,0))
    tube('Steel',[(x+.34,-1.828,1.01),(x+.34,-1.773,1.01),(x+.33,-1.766,1.01),(x+.215,-1.766,1.01)],.009,12)
for x in [-1.225,-.415,.415,1.225]:box('Ivory',(x,1.965,1.515),(.065,.075,1.65),.004)
for z in [.715,2.315]:box('Ivory',(0,1.965,z),(2.46,.075,.064),.004)
box('Ivory',(0,1.857,.693),(2.64,.255,.045),.005)
box('Ivory',(0,1.821,.345),(1.42,.105,.45),.015)
for i in range(-26,27):box('Ivory',(i*.0265,1.767,.345),(.019,.02,.436),.006)
for s in [-1,1]:
    tube('Ivory',[(s*.7,1.83,.218),(s*.79,1.83,.218),(s*.812,1.83,.19),(s*.812,1.83,0)],.011,10)
tube('Brass',[(-1.57,1.636,2.48),(1.57,1.636,2.48)],.014,12)
for s in [-1,1]:
    def drape(u,v):
        a=8*t*u+v*.22*sin(u*16)
        return s*(.927+.56*u+.05*sin(v*3+u*2)),1.64+.055*cos(a)+.014*cos(2*a+.5)+.01*sin(v*7),.012+2.47*v+.007*sin(a+1)
    sheet('Curtain',112,18,drape,s<0);sheet('Curtain',112,18,drape,s>0)
    for i in range(8):tube('Brass',[(s*(.942+i*.072),1.636+.023*cos(t*j/12),2.464+.028*sin(t*j/12)) for j in range(12)],.003,6,True)
plant(.24,1.801,.716,1.08)
plant(-.584,1.797,.716,.62,'Terra')
g.finish()

g=Assembly('Neighbourhood')
# Courtyard across the street, leaving the upper window aperture clear for sunlight.
for row in range(4):
    for col in range(-3,4):
        x=col*2.4;z=2.75*row
        box('Facade',(x,13,z),(2.399,.45,2.749))
        box('Ivory',(x,12.769,z),(1.84,.12,1.68))
        for side in [-1,1]:
            box('Blueglass',(x+.445*side,12.706,z),(.823,.016,1.54))
            if R.random()<.46: box('Curtain',(x+.445*side,12.691,z+.53),(.823,.018,.476))
        box('Ivory',(x,12.684,z-.834),(1.92,.31,.064))
# Sill seams, inset sash and panel joints break up the facade behind the greenery.
for row in range(4):
    z=2.75*row
    box('Ivory',(0,12.742,z+1.24),(16.793,.104,.044))
    box('Plaster',(0,12.76,z+1.193),(16.794,.038,.047))
    for col in range(-3,4):
        x=col*2.4
        box('Plaster',(x+1.14,12.775,z),(.023,.023,2.75))
        box('Ivory',(x,12.671,z+.448),(1.81,.054,.042))
        box('Ivory',(x,12.681,z),(.049,.048,1.579))
        if (col+row)%2:
            box('Curtain',(x-.748,12.687,z),(.161,.015,1.506))
# Real branches, slender leaf silhouettes and clear patches of sky visible from 5 cm up.
def courtyard():
    rng=random.Random(231)
    rnd=rng.uniform
    def sprig(origin,direction):
        # Alternate the petioles along each twig; use a dihedral fold to catch skylight.
        end=origin+direction
        tube('Walnut',[origin,end],.0035,4)
        for i in range(11):
            root=origin+direction*(.17+i*.083)
            angle=i*2.41+rnd(-.32,.32)+direction.x*5
            a=Vector((cos(angle),sin(angle),rnd(-.66,.37))).normalized()
            b=Vector((-sin(angle),cos(angle),rnd(-.84,.84))).normalized()
            size=rnd(.076,.154)
            base=root
            mid=base+a*(.46*size)
            tip=base+a*size+Vector((0,0,-.024))
            width=size*rnd(.21,.36)
            offset=b*width
            crease=Vector((0,0,rnd(-.024,.012)))
            v=[base,mid+offset+crease,tip,mid-offset+crease,mid]
            g.add([tuple(p) for p in v],[(0,4,1),(4,2,1),(0,3,4),(4,3,2)],
                  'Moss' if rng.random()<.27 else 'Leaf')
    def bough(stem,tip):
        d=tip-stem
        p=stem+.37*d+Vector((0,rnd(-.145,.145),-.135))
        q=stem+.72*d+Vector((0,rnd(-.115,.115),-.093))
        tube('Walnut',[stem,p,q],.022,6)
        tube('Walnut',[q,tip],.012,5)
        for j in range(10):
            org=(p.lerp(q,j/4) if j<4 else q.lerp(tip,(j-4)/5))
            a=j*2.397+rnd(-.49,.49)
            d1=Vector((rnd(.15,.37)*cos(a),rnd(.18,.41)*sin(a),rnd(-.13,.29)))
            knee=org+d1*.47
            tube('Walnut',[org,knee,org+d1],.0068,4)
            for k in range(5):
                phase=k*2.4+a
                sprig(knee.lerp(org+d1,.25*k),
                      Vector((rnd(.09,.26)*cos(phase),rnd(.12,.28)*sin(phase),rnd(-.12,.25))))
    trunk=[(2.82,5.45,-1.5),(2.73,5.32,.41),(2.49,5.13,1.13),(2.38,5.18,1.84),
           (2.29,5.074,2.66),(2.48,5.02,3.35),(2.39,5.11,4.04),(2.09,4.98,4.62)]
    for i in range(len(trunk)-1):
        start=Vector(trunk[i]);end=Vector(trunk[i+1])
        tube('Walnut',[start,end.lerp(start,-.044)],.139-.017*i,8)
    for n,x,y,z in [(1,1.39,5.,1.09),(2,.88,4.91,1.86),(2,1.85,4.01,2.03),
                    (3,.59,5.01,2.76),(3,1.48,5.73,2.38),(4,.94,4.71,3.42),
                    (5,.21,5.22,4.32),(6,1.43,4.25,4.64),(6,2.65,4.74,4.43)]:
        bough(Vector(trunk[n]),Vector((x,y,z)))
    left=[(-2.74,5.74,-1.41),(-2.58,5.6,1.05),(-2.79,5.64,2.17),(-2.44,5.62,3.26),(-2.54,5.44,4.13)]
    tube('Walnut',left,.095,8)
    for n,x,y,z in [(1,-1.16,4.89,1.53),(1,-.31,5.25,2.02),(2,-1.44,5.11,2.84),
                    (3,-.56,5.13,3.9),(4,-1.14,5.46,4.73)]:
        bough(Vector(left[n]),Vector((x,y,z)))
courtyard()

g.finish()

g=Assembly('AreaRug')
box('Rug',(-.045,.135,.0045),(2.17,1.89,.009),.0044,n=4)
for s in [-1,1]:
    for i in range(2):
        tube('Rug',[(-1.125+2.16*j/1250,.135+s*(.943+.0014*cos(j*1.31+i*pi)),.0046+.0014*sin(j*1.31+i*pi)) for j in range(1251)],.0034,5)
    tube('Rug',[(-.045+s*1.037,-.804,.004),(-.045+s*1.037,1.074,.004)],.002,6)
g.finish()

g=Assembly('ReadingTable')
box('Oak',(0,.17,.3525),(.65,1.12,.045),.003,n=4)
for s in [-1,1]:
    for x in [-.284,.284]:
        y=.17+s*.519
        box('Oak',(x,y,.1695),(.072,.072,.321),.0028,n=3)
        for dx in [-.009,.009]:
            lathe('Steel',(x+dx,y-s*.06,.328),[(0,.004),(.002,.004)],12)
    box('Oak',(s*.28,.17,.312),(.022,.974,.036),.002)
    box('Oak',(0,.17+.52*s,.312),(.5,.022,.036),.002)
book(.088,.403,.375,.165,.231,.03,'Midnight',.17)
book(.086,.408,.405,.147,.213,.025,'Leather',.06)
mug(-.158,.001,.375)
lathe('Glass',(.195,-.205,.375),[(0,.029),(.004,.03),(.118,.036),(.119,.034),(.01,.029)],32)
g.finish()


g=Assembly('Sofa')
for x in [-1.419,-2.121]:
    for y in [-1.155,.895]:
        box('Walnut',(x,y,.066),(.076,.071,.132),.003,n=3)
        box('Rubber',(x,y,.004),(.072,.067,.008),.002)
        box('Steel',(x,y,.123),(.11,.087,.008),.002)
        for side in [-1,1]:lathe('Steel',(x+.045*side,y,.12),[(0,.006),(.003,.006)],8)
box('Sofa',(-1.77,-.13,.213),(.9,2.22,.166),.032,n=7)
box('Ink',(-1.771,-.13,.133),(.852,2.154,.01),.003)
for x in [-2.088,-1.711,-1.449]:box('Walnut',(x,-.13,.122),(.04,2.036,.02),.002)
for y in [-1.145,.885]:
    box('Sofa',(-1.773,y,.461),(.888,.19,.394),.065,n=8)
    for x in [-1.926,-1.42]:box('Sofa',(x,y,.659),(.006,.094,.003),.001)
box('Sofa',(-2.131,-.13,.538),(.179,2.177,.526),.06,n=8)
for i in range(3):
    y=-.77+i*.64
    cushion('Sofa',(-1.702,y,.371),(.762,.65,.172),e=.22)
    cushion('Sofa',(-1.982,y,.632),(.231,.65,.535),(0,-.145,0),.33)
cushion('Canvas',(-1.74,.547,.621),(.177,.407,.398),(.134,-.265,-.057),.54)
cushion('Velvet',(-1.633,.411,.56),(.167,.337,.334),(.087,-.46,-.424),.52)
cushion('Linen',(-1.755,-.778,.583),(.177,.416,.379),(-.294,-.342,.287),.52)
# A woven blanket follows the upholstery from the back over the seat and down to the floor.
folds=[(-1.93,.789),(-1.89,.752),(-1.86,.689),(-1.83,.585),(-1.815,.512),(-1.77,.475),(-1.73,.468),(-1.68,.464),(-1.6,.465),(-1.52,.465),(-1.43,.463),(-1.37,.457),(-1.334,.439),(-1.313,.413),(-1.306,.357),(-1.305,.309),(-1.301,.223),(-1.297,.135),(-1.29,.091)]
def throw(u,v):
    j=min(int(v*(len(folds)-1)),len(folds)-1)
    x,z=folds[j]
    y=-.438+u*.494+.03*sin(v*3+u*.74)
    d=.012*sin(u*8*t+v*.7)+.006*cos(u*18*t-v*4.3)+.006*sin(u*t*2+v*9)
    return x+d*abs(cos(pi*v))*(.4+v),y,z+d*(.46+.47*sin(v*pi))+.022*u**3
sheet('Linen',76,len(folds)-1,throw)
sheet('Linen',76,len(folds)-1,throw,True)
for u in [0,1]:tube('Canvas',[throw(u,j/(len(folds)-1)) for j in range(len(folds))],.004,6)
for j in range(78):
    a,b,c=throw(j/77,1);l=R.uniform(.046,.069)
    tube('Linen',[(a,b,c),(a+.001,b,c-.009),(a-.002,b+.003,c-l*.53),(a+.002,b-.002,c-l*.86),(a+.007,b-.002,c-l)],.0024,5)
g.finish()
# Original CC0 geometry by Vibrant Nordic, re-scaled and re-shaded for the room.
bpy.ops.import_scene.fbx(filepath=str(out/'modern_arm_chair_01_1k.fbx'),use_image_search=False)
chair=next(o for o in bpy.context.scene.objects if o.name.startswith('modern_arm'))
g=Assembly('LoungeChair')
tr=Matrix.Translation((1.417,1.215,-.00025))@Matrix.Rotation(-.56,4,'Z')@Matrix.Scale(.823,4)@chair.matrix_world
g.vertices=[tuple(tr@v.co) for v in chair.data.vertices]
for face in chair.data.polygons:
    g.faces.append(tuple(face.vertices))
    g.flags.append(('Oak' if face.material_index==0 else 'Sofa',face.use_smooth))
bpy.data.objects.remove(chair,do_unlink=True)
g.finish()

g=Assembly('Console')
for x in [1.923,2.203]:
    for y in [-.922,.08,1.082]:lathe('Oak',(x,y,0),[(0,.019),(.006,.021),(.113,.029)],12)
for z in [.114,.533]:box('Oak',(2.065,.08,z),(.43,2.18,.032),.003,n=3)
box('Walnut',(2.267,.08,.323),(.019,2.168,.389),.003)
for y in [-.997,-.407,-.041,.647,1.157]:box('Oak',(2.065,y,.323),(.43,.026,.39),.002)
for y,w in [(-.699,.55),(.902,.476)]:
    box('Oak',(1.842,y,.324),(.023,w,.378),.003)
    box('Walnut',(1.828,y,.474),(.009,.173,.012),.003)
    box('Brass',(1.82,y,.476),(.009,.158,.009),.003)
box('Oak',(2.065,.303,.339),(.424,.668,.022),.002)
for y,w,m in [(.134,.281,'Canvas'),(.457,.292,'Cardboard')]:
    box(m,(2.069,y,.213),(.32,w,.166),.007,n=3)
    box(m,(2.069,y,.297),(.334,w+.009,.026),.004)
    box('Ink',(1.907,y,.256),(.005,.086,.021),.002)
y=-.389
for i in range(13):
    d=R.uniform(.013,.037)
    if y+d>-.061:break
    z=R.uniform(.211,.324)
    m=R.choice(['Velvet','Midnight','Paper','Leather','Linen'])
    box(m,(2.031,y+d*.5,.13+z*.5),(.24,d,z),.002)
    for dz in [.025,.039,z-.031]:
        box('Brass',(1.91,y+d*.5,.13+dz),(.003,d*.9,.003),.001)
    y+=d+.001
box('Rubber',(2.046,.246,.375),(.263,.372,.05),.012,n=4)
box('Screen',(1.913,.246,.377),(.004,.31,.027),.001)
for i in range(8):box('Ink',(1.91,.319+i*.009,.374),(.003,.004,.016),.001)
# Television with recessed panel, micro bezel, and two split feet.
box('Rubber',(2.078,.083,1.013),(.046,1.361,.773),.012,n=5)
box('Ink',(2.11,.083,.922),(.064,.886,.511),.024,n=4)
box('Screen',(2.053,.083,1.015),(.008,1.335,.744),.003,n=3)
box('Steel',(2.049,.083,.634),(.003,.049,.004),.001)
for s in [-1,1]:
    for dx in [-1,1]:
        tube('Rubber',[(2.08,.083+s*.48,.658),(2.08,.083+s*.48,.605),(2.079+dx*.131,.083+s*.528,.557)],.009,8)
plant(2.03,-.814,.549,1.105,'Terra')
# Sockets and wire runs along the skirting, including the cable visible at floor level.
for x,y in [(2.294,.38),(2.294,-1.262),(-2.294,1.406)]:
    box('Ivory',(x,y,.297),(.019,.153,.081),.005)
    for j in [-1,1]:
        lathe('Steel',(x,y+j*.037,.297),[(-.012,.021),(.012,.021)],24,(0,pi/2,0))
        for k in [-1,1]:lathe('Ink',(x,y+j*.037+k*.0095,.297),[(-.013,.0025),(.013,.0025)],12,(0,pi/2,0))
lathe('Rubber',(2.279,-1.225,.297),[(-.04,.012),(-.025,.019),(0,.019)],16,(0,pi/2,0))
tube('Rubber',[(2.239,-1.225,.297),(2.217,-1.225,.292),(2.204,-1.22,.259),(2.189,-1.21,.121),(2.165,-1.2,.047),(2.121,-1.195,.012),(2.091,-1.195,.003),(1.945,-1.184,.003),(1.82,-1.122,.003),(1.748,-1.009,.003),(1.764,-.918,.003),(1.85,-.828,.003),(2.077,-.733,.003),(2.256,-.698,.003),(2.28,-.634,.018),(2.287,-.42,.082),(2.287,.174,.561),(2.116,.287,.739)],.0033,9)
g.finish()

g=Assembly('ReadingLamp')
x,y=-1.854,1.445
lathe('Walnut',(x,y,0),[(0,.139),(.004,.145),(.026,.145),(.032,.137)],40)
lathe('Brass',(x,y,.032),[(0,.031),(.036,.031),(.043,.013),(1.52,.013)],18)
for s in [-1,1]:
    lathe('Linen',(x,y,1.348),[(0,.25),(.311,.166)][::s],48,caps=False)
for z,r in [(1.348,.25),(1.659,.166)]:tube('Wicker',[(x+r*cos(j*t/36),y+r*sin(j*t/36),z) for j in range(36)],.005,7,True)
lathe('Ceramic',(x,y,1.438),[(0,.01),(.029,.043),(.063,.041),(.081,.008)],18)
for y,w,h,z in [(-.741,.57,.813,1.488),(-.077,.57,.813,1.488),(.584,.57,.813,1.488)]:
    box('Oak',(-2.279,y,z),(.035,w,h),.004)
    box('Canvas',(-2.259,y,z),(.005,w-.036,h-.036),.001)
    box('Paper',(-2.255,y,z),(.004,w-.124,h-.124),.001)
    lathe('Terra',(-2.251,y-.035,z+.074),[(0,.122),(.001,.122)],36,(0,pi/2,0))
    for a in range(3):
        sheet(['Velvet','Walnut','Midnight'][a],24,1,lambda u,v: (-2.249+.002*a,y+.444*(u-.5),z-.344+v*(.327-.071*a+.059*sin(y*18+u*6+a*2.4))),False)
g.finish()

# Workbench

g=Assembly('MakerDen')
# Packed cardboard alcove and corrugated entrance edges.
box('Cardboard',(-1.491,-.745,.00125),(.293,.43,.0025),.0004)
box('Cardboard',(-1.636,-.745,.058),(.004,.43,.116),.0005)
for y in [-.958,-.532]:
    for s in [-1,1]:box('Cardboard',(-1.492,y+s*.00186,.058),(.29,.0005,.116),.0001)
    tube('Cardboard',[(-1.348,y+.0016*sin(j*.5*pi),.0007+.001*j) for j in range(116)],.00029,4)
    box('Cardboard',(-1.486,y,.071),(.076,.0048,.018),.0006)
for i in range(5):
    y=-.905+.08*i
    box('Brass',(-1.598,y,.113),(.007,.009,.007),.001)
    lathe('Bulb',(-1.598,y,.103),[(0,.001),(.001,.003),(.004,.004),(.007,.003)],12)
    if i<4:tube('Rubber',[(-1.598,y+.01*j,.115-.006*sin(j*pi/8)) for j in range(9)],.00085,5)
    else:tube('Rubber',[(-1.598,y,.114),(-1.611,y+.022,.111),(-1.63,y+.027,.107),(-1.632,y+.027,.005),(-1.63,-.823,.004),(-1.625,-.823,.037)],.00085,5)
tube('Rubber',[(-1.598,-.905,.114),(-1.607,-.922,.109),(-1.633,-.924,.109)],.00085,5)
box('Oak',(-1.598,-.749,.032),(.065,.23,.0045),.00055)
for y in [-.848,-.65]:
    for s in [-1,1]:box('Oak',(-1.598+s*.02,y,.0165),(.007,.008,.031),.0004,(0,-s*.216,0))
    box('Walnut',(-1.598,y,.028),(.059,.009,.004),.0004)
# Capacitor station, control panel, copper winding, power leads.
x,y,z=-1.599,-.822,.03425
box('Steel',(x,y,z+.009),(.038,.044,.018),.002)
box('Ink',(x+.019,y,z+.009),(.002,.026,.009),.0007)
for s in [-1,1]:lathe('Brass',(x+.02,y+.008*s,z+.009),[(0,.002),(.002,.002)],12,(0,pi/2,0))
box('Bulb',(x+.0205,y,z+.009),(.001,.006,.003),.0004)
lathe('Steel',(x,y,z+.018),[(0,.016),(.004,.016),(.004,.011),(.027,.011),(.027,.014),(.031,.014)],24)
lathe('Glass',(x,y,z+.023),[(0,.013),(.021,.013)],24)
for h in [.024,.029,.034,.039,.044]:lathe('Brass',(x,y,z+h),[(0,.0135),(.001,.0135)],24,caps=False)
for i,c in enumerate(['Rust','Midnight']):
    delta=i*.002
    tube(c,[(x,y,z+.049),(x,y-.016,z+.049),(x,y-.026-delta,z+.046),(x,y-.03-delta,z+.036),(x,y-.03-delta,z+.011),(x,y-.023,z+.01)],.00084,6)
# Paper diagram, masking tape and screwdriver.
box('Paper',(-1.633,-.738,.072),(.0006,.084,.055),.00012)
for i in [-1,1]:
    for j in [-1,1]:box('Linen',(-1.632,-.738+.04*i,.072+.026*j),(.0004,.017,.005),.00015,(-i*j*pi/4,0,0))
for radius in [.012,.014]:tube('Ink',[(-1.6325,-.752+radius*cos(i*t/32),.072+radius*sin(i*t/32)) for i in range(32)],.0003,4,True)
tube('Ink',[(-1.632,-.755,.087),(-1.632,-.761,.07),(-1.632,-.753,.07),(-1.632,-.756,.059),(-1.632,-.744,.074),(-1.632,-.752,.074),(-1.632,-.749,.087)],.00053,5,True)
for i in range(4):tube('Ink',[(-1.6325,-.731,.084-.007*i),(-1.6325,-.708-.002*i,.084-.007*i)],.00047,5)
box('Moss',(-1.598,-.742,.0346),(.049,.072,.0007),.00018)
for i in range(9):tube('Leaf',[(-1.62,-.774+.008*i,.03495),(-1.576,-.774+.008*i,.03495)],.00013,4)
tube('Steel',[(-1.594,-.763,.0375),(-1.587,-.727,.0375)],.00065,6)
tube('Brass',[(-1.59,-.744,.0375),(-1.587,-.727,.0375)],.0025,8)
for i in range(3):lathe('Steel',(-1.604,-.677,.03425+i*.002),[(0,.008),(.002,.008)],10)
lathe('Glass',(-1.601,-.649,.03425),[(0,.01),(.018,.01),(.02,.008)],16)
lathe('Walnut',(-1.601,-.649,.054),[(0,.009),(.003,.009)],16)
box('Rug',(-1.437,-.738,.0034),(.134,.247,.002),.00075)
for i in range(6):box('Canvas',(-1.437,-.841+i*.041,.0044),(.131,.008,.0003),.0001)
box('Sofa',(-1.579,-.584,.02),(.09,.073,.035),.004)
box('Rug',(-1.579,-.584,.039),(.094,.076,.005),.001)
for i in [-1,1]:box('Ink',(-1.532,-.584+i*.021,.038),(.003,.012,.008),.0006)
for j in range(2):
    z=.0025+j*.028
    box('Cardboard',(-1.594,-.91,z+.001),(.069,.074,.002),.00045)
    box('Cardboard',(-1.627,-.91,z+.014),(.002,.074,.028),.00045)
    for i in [-1,1]:box('Cardboard',(-1.594,-.91+i*.036,z+.014),(.069,.002,.028),.00045)
    book(-1.59,-.91,z+.002,.051,.032,.012,'Rust',pi/2)
    book(-1.59,-.91,z+.014,.051,.032,.012,'Leather',pi/2)
box('Cardboard',(-1.594,-.91,.0595),(.069,.074,.002),.00045)
g.finish()

for o in list(bpy.data.meshes):
    if not o.users:bpy.data.meshes.remove(o)
for m in list(bpy.data.materials):
    if not m.users:bpy.data.materials.remove(m)
for im in list(bpy.data.images):
    if not im.users:bpy.data.images.remove(im)
bpy.context.view_layer.update()
print("ROOM_TRIANGLES",sum(len(f.vertices)-2 for ob in bpy.context.scene.objects for f in ob.data.polygons))
bpy.ops.wm.save_as_mainfile(filepath=str(out/'LivingRoom.blend'),compress=True)
bpy.ops.export_scene.fbx(filepath=str(out/'LivingRoom.fbx'),object_types={'MESH'},use_mesh_modifiers=True,
                         bake_anim=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
                         mesh_smooth_type='FACE',use_triangles=True,add_leaf_bones=False)


# Keep the same origin across all FBXs so importing every part at the level origin reproduces the room.
parts=out/'Parts'
parts.mkdir(exist_ok=True)
for obj in list(bpy.context.scene.objects):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(parts/(obj.name+'.fbx')),object_types={'MESH'},use_selection=True,
                             use_mesh_modifiers=True,bake_anim=False,axis_forward='-Y',axis_up='Z',
                             apply_unit_scale=True,mesh_smooth_type='FACE',use_triangles=True,add_leaf_bones=False)
