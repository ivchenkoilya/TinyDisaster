"""Blender 4.0 -b --factory-startup -P room.py. Export the extended shell and four zones.\nCore furnishings (sofa, console, coffee table and workshop) are exported separately by Alpha 1."""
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
 'BookPrint':('6B3523',.56),'Pages':('D7BC91',.7),'Foliage':('62803D',.48),
 'Sheer':('F9F3E9',.8),'Succulent':('808253',.61),'ClayPot':('AC5F39',.73),
 'Clock':('327E78',.4),'Blueglass':('6C8196',.26)}
extra=["Notebook","AngleLamp","Parcel","Lounge","Binder","Seat","Spectacles","Library","DisplayShelf","Office","Pendant","Stationery","Pachira","Framed","SideTable","WallClock"]
for key,col in zip(extra,('413F3C','364843','BD925B','8B5640','B8A883','67452F','9C8163','7C5040','A67646','917350','F6DFB7','5C6D85','4E6831','507477','AE6838','FAF3DF')):
    swatches[key]=(col,.48)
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
        self.uvs={}; self.key=key; self.vertices=[]; self.faces=[]; self.flags=[]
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
                uv.data[j].uv=self.uvs[poly.index][j-poly.loop_start] if poly.index in self.uvs else (p[u],p[v])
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
def mug(x,y,z,yaw):
    lathe('Ceramic',(x,y,z),[(0,.034),(.001,.035),(.004,.035),(.006,.038),(.009,.041),
          (.014,.043),(.097,.046),(.100,.0458),(.1015,.0448),(.102,.0436),(.1015,.0424),
          (.100,.0417),(.097,.0416),(.018,.038),(.014,.036)],72)
    grip=[]
    for i in range(41):
        a=pi*i/40
        d=.040+.035*sin(a)
        grip.append((x+d*cos(yaw),y+d*sin(yaw),z+.055+.031*cos(a)+.004*sin(a*2)))
    tube('Ceramic',grip,.0059,18)
    lathe('Walnut',(x,y,z),[(.079,.041),(.081,.041)],48)
# Keep author UV islands on purchased or CC0 artwork, even on split corners. All props
# are baked into their host furniture assembly to avoid extra actors and draw calls.
library={}
for src in sorted((out/'CC0').glob('*.fbx')):
    before=set(bpy.context.scene.objects)
    bpy.ops.import_scene.fbx(filepath=str(src),use_image_search=False)
    imported=set(bpy.context.scene.objects)-before
    for ob in sorted(imported,key=lambda o:o.name):
        if ob.type!='MESH' or not ob.data.uv_layers:continue
        me=ob.data
        if ob.name=='potted_plant_02_dirt':continue  # Invisible 54k triangle pebble bed.
        vs=[ob.matrix_world@a.co for a in me.vertices]
        polys=[(tuple(face.vertices), face.material_index, face.use_smooth,
                [tuple(me.uv_layers.active.data[k].uv) for k in face.loop_indices])
               for face in me.polygons]
        library[ob.name]=(vs,polys)
    for ob in imported:bpy.data.objects.remove(ob,do_unlink=True)
def place(key,mats,pos,scale=1,yaw=0,ground=False,roll=0):
    vs,polys=library[key]
    tr=Matrix.Rotation(yaw,3,'Z')@Matrix.Rotation(roll,3,'Y')
    points=[scale*(tr@v) for v in vs]
    delta=Vector(pos)
    bounds=[(min(q),max(q)) for q in zip(*points)]
    if ground:delta-=Vector((sum(bounds[0])/2,sum(bounds[1])/2,bounds[2][0]))
    start=len(g.vertices)
    g.vertices.extend(tuple(v+delta) for v in points)
    for face,slot,smooth,uvs in polys:
        m=mats[slot]
        if m is None:continue
        if m in extra or m in ('Foliage','Succulent','BookPrint','Pages','ClayPot','Clock'):
            g.uvs[len(g.faces)]=uvs
        g.faces.append(tuple(i+start for i in face)); g.flags.append((m,smooth))
    return bounds[2][1]+delta.z
def volume(index,pos,angle,scale):
    return place('book_encyclopedia_set_01_book%02d'%index,['BookPrint','Pages'],pos,scale,angle,True,pi/2)
def plant(x,y,z,scale,yaw,succulent=False):
    if succulent:
        for piece in ['ground','dirt','plant','pot']:
            place('potted_plant_04_'+piece,['Succulent'],(x,y,z-.0004*scale),scale,yaw)
    else:
        for piece,mat in [('pot','ClayPot'),('leaves','Foliage')]:
            place('potted_plant_02_'+piece,[mat],(x,y,z),scale,yaw)
        lathe('Walnut',(x,y,z),[(.313*scale,.208*scale),(.321*scale,.207*scale)],32)
def shelf_clock(x,y,z,yaw):
    for part in ['','_second_hand','_minute_hand','_hour_hand']:
        place('alarm_clock_01'+part,['Clock'],(x,y,z+.0009),1,yaw)

g=Assembly('LivingShell')
box('Walnut',(0,-3.8,-.023),(4.62,11.42,.025))
for i in range(75):
    y=-1.9+(i+.5 if i<25 else i-74.5)*.152
    x=-2.3
    while x<2.299:
        end=min(2.3,x+(R.uniform(.34,1.4) if x< -2.2 else 1.44))
        box('Floor',((x+end)*.5,y,-.006),(end-x-.00035,.15165,.012),.00056)
        x=end
box('Ivory',(0,-3.8,2.65),(4.8,11.6,.1))
for side in [-1,1]:

    box('Plaster',(side*1.775,1.96,1.3),(1.05,.12,2.6))
    box('Ivory',(side*2.292,-3.8,.043),(.016,11.4,.086),.0025)
    box('Ivory',(0,-3.8+side*5.692,.043),(4.6,.016,.086),.0025)
box('Plaster',(0,-9.56,1.3),(4.6,.12,2.6))
box('Plaster',(0,1.96,.345),(2.5,.12,.69))
box('Plaster',(0,1.96,2.47),(2.5,.12,.26))
box('Plaster',(2.36,-3.8,1.3),(.12,11.6,2.6))
for lo,hi in [(-9.6,-6.35),(-3.85,2.)]:
    box('Plaster',(-2.36,(lo+hi)/2,1.3),(.12,hi-lo,2.6))
for z,h in [(.345,.69),(2.47,.26)]:
    box('Plaster',(-2.36,-5.1,z),(.12,2.5,h))
start=len(g.vertices)
for x in [-1.53,1.25]:
    box('Walnut',(x,-1.877,1.045),(.908,.045,2.09),.003)
    box('Ivory',(x,-1.848,1.053),(.868,.028,2.076),.003)
    for dz in [.27,1.07,1.97]:
        box('Oak',(x,-1.833,dz),(.85,.004,.009),.001)
    for side in [-1,1]:box('Ivory',(x+side*.47,-1.858,1.06),(.082,.095,2.12),.004)
    box('Ivory',(x,-1.858,2.142),(1.024,.095,.065),.005)
    lathe('Steel',(x+.34,-1.832,1.01),[(0,.027),(.013,.027)],24,(-pi/2,0,0))
    tube('Steel',[(x+.34,-1.828,1.01),(x+.34,-1.773,1.01),(x+.33,-1.766,1.01),(x+.215,-1.766,1.01)],.009,12)
for i in range(start,len(g.vertices)):
    x,y,z=g.vertices[i]
    g.vertices[i]=(x,y-7.6,z)
def window(sidewall):
    start=len(g.vertices)
    for x in [-1.225,-.415,.415,1.225]:box('Ivory',(x,1.965,1.515),(.065,.075,1.65),.004)
    for z in [.715,2.315]:box('Ivory',(0,1.965,z),(2.46,.075,.064),.004)
    box('Ivory',(0,1.857,.693),(2.64,.255,.045),.005)
    box('Ivory',(0,1.821,.345),(1.42,.105,.45),.015)
    for i in range(-26,27):box('Ivory',(i*.0265,1.767,.345),(.019,.02,.436),.006)
    for s in [-1,1]:
        tube('Ivory',[(s*.7,1.83,.218),(s*.79,1.83,.218),(s*.812,1.83,.19),(s*.812,1.83,0)],.011,10)
    tube('Brass',[(-1.57,1.636,2.48),(1.57,1.636,2.48)],.014,12)
    # Independent gathered widths and gravity creases. Inner panels are voile and must
    # be shaded two-sided so that the window is still visible from the play space.
    for side in [-1,1]:
        for sheer in (True,False):
            def drape(u,v):
                wave=7*t*u+(.41+1.01*(1-v))*sin(13*u+.62*side)+.22*sin(4*v+19*u)
                s=sin(wave+.35*sin(wave))
                flutter=(.023+.019*(1-v))*s+.006*sin(2*wave+.65)+.004*sin(5*v+9*u)
                x=(.55+.593*u if sheer else .982+.556*u)+(.086*u-.061)*(1-v)**2
                y=(1.699 if sheer else 1.595)+flutter+.008*sin(3*v+u*6)
                z=.014+v*2.45+(.005*sin(14*u+side*2)+.004*s)*(1-v)
                return side*x,y,z
            mat='Sheer' if sheer else 'Curtain'
            sheet(mat,138,43,drape,side<0)
            if not sheer:sheet(mat,138,43,drape,side>0)
            for u in [0,1]:tube('Curtain',[drape(u,i/43) for i in range(44)],.0016,6)
            for v in (.0,.012,.98):
                tube('Curtain',[drape(i/138,v) for i in range(139)],.0018,6)
            for i in range(8):
                x,y,z=drape(i/7,1)
                tube('Brass',[(x,1.636+.023*cos(t*j/12),2.464+.028*sin(t*j/12)) for j in range(12)],.003,6,True)
                tube('Ivory',[(x,1.636,2.436),(x,y,2.459)],.004,6)
    # Keep the foot fully on the sill. Train foliage toward the room, away from the sash.
    plant_start=len(g.vertices)
    plant(.099,1.816,.7155,.632,-.23)
    for i in range(plant_start,len(g.vertices)):
        x,y,z=g.vertices[i]
        y=1.816+.92*(y-1.816)
        if z>.913 and y>1.95:y=1.95+.12*(y-1.95)
        g.vertices[i]=(x,y,z)
    plant(-.311,1.799,.716,.834,.2,True)
    # Trailing pothos between the two tall window sashes. Leaves have a midrib and folded lobes.
    for j in range(3):
        a=.026+.071*j;b=1.676
        path=[(.099,1.816,.924),(a,1.742,.972),(a,b,.936),(a,1.653,.842)]
        n=[12,6,9][j]
        for k in range(n):
            p=Vector((a+.024*sin(.84*k+j),1.648-.024*sin(.34*k+j),.801-.034*k))
            path.append(p)
            branch=Vector(((-1)**(j+k)*(.023+.008*sin(k*1.4)),-.01,-.009))
            root=p+branch
            tube('Moss',[p,root],.0014,6)
            size=.034+.009*cos(k*1.4+3*j)
            def leaf(u,v):
                s=v*2-1
                width=size*s*(sin(pi*u**.65)**.78)
                return tuple(root+Vector((width+.63*u*branch.x,-.017*sin(pi*u)+.004*abs(s)+u*branch.y,-size*u*1.76+.24*abs(width))))
            for flip in (False,True):sheet('Moss' if k%3 else 'Leaf',8,4,leaf,flip)
            tube('Leaf',[leaf(k/8,.5) for k in range(9)],.00054,4)
        tube('Moss',path,.0018,6)


    if sidewall:
        for i in range(start,len(g.vertices)):
            x,y,z=g.vertices[i]
            g.vertices[i]=(-y-.4,x-5.1,z)
window(False)
window(True)
for y in [-2.68,-7.63]:
    place('modern_ceiling_lamp_01',['Canvas','Pendant','Bulb'],(0,y,2.6-1.17264*.76),.76)
for s in [-1,1]:
    for y in [-2.01,-3.82,-6.3,-8.9]:
        box('Ivory',(2.291*s,y,.29),(.016,.135,.079),.004)
        for k in [-1,1]:
            lathe('Steel',(s*2.282,y+.032*k,.29),[(0,.024),(.002,.022)],24,(0,-s*pi/2,0))
            for j in [-1,1]:
                lathe('Ink',(s*2.28,y+.032*k+.009*j,.29),[(0,.0026),(.001,.0022)],12,(0,-s*pi/2,0))
# Keep the translucent veil off the opaque Nanite shell. Remap only
# referenced vertices after rotating the second window into the side wall.
for veil,key in ((False,'LivingShell'),(True,'Voile')):
    layer=Assembly(key)
    ids={}
    for i,(face,flag) in enumerate(zip(g.faces,g.flags)):
        if (flag[0]=='Sheer')!=veil:continue
        for v in face:
            if v not in ids:
                ids[v]=len(layer.vertices)
                layer.vertices.append(g.vertices[v])
        if i in g.uvs:layer.uvs[len(layer.faces)]=g.uvs[i]
        layer.faces.append(tuple(ids[v] for v in face))
        layer.flags.append(flag)
    layer.finish()


def tree(x,y,z,piece='a',s=.9,a=0):
    # Offset the individual trunks from the nursery's multi-tree atlas.
    key='pachira_aquatica_01_bark_'+piece
    roots=[v for v in library[key][0] if v.z<.015]
    base=sum(roots,Vector())/len(roots)
    lathe('ClayPot',(x,y,z),[(h*s,r*s) for h,r in ((0,.119),(.008,.128),(.19,.151),(.219,.16),(.235,.16),(.238,.145),(.223,.143))],36)
    lathe('Walnut',(x,y,z),[(.216*s,.144*s),(.222*s,.144*s)],36)
    p=Vector((x,y,z+.22*s))-s*(Matrix.Rotation(a,3,'Z')@base)
    place(key,['Walnut'],p,s,a)
    place(key.replace('_bark_', '_leaves_'),['Pachira'],p,s,a)
def tower(x,y,z,n,w=.22,d=.174,h=.035):
    for k in range(n):
        book(x+R.uniform(-.005,.005),y+R.uniform(-.006,.006),z,w*(1-.018*k),d,h,
             R.choice(['Midnight','Rust','Leather','Terra','Moss','Wicker']),R.uniform(-.052,.052))
        z+=h
    return z
def collection(x,y0,y1,z,side=-1,scale=.86):
    # Spines face the room. Preserve the UV islands for the leather and paper.
    y=y0
    while y<y1:
        key='book_encyclopedia_set_01_book%02d'%R.randrange(1,21)
        vs=library[key][0]
        depth=[v.x for v in vs]
        w=(max(depth)-min(depth))*scale
        if y+w>y1:break
        place(key,['BookPrint','Pages'],(x+R.uniform(-.009,.009),y+w*.5,z),scale,side*pi/2,True)
        y+=w+.002
def stash(x,y,z,w,d,h,c='Cardboard',s=-1):
    # Flat-top archive cases with slip lids, stitched corners and label gates.
    box(c,(x,y,z+h*.475),(w-.005,d-.005,h*.95),.0034)
    box(c,(x,y,z+h-.012),(w,d,.024),.0027)
    a=x+s*(w*.5-.0025)
    box('Brass',(a,y,z+.58*h),(.003,.077,.034),.001)
    box('Paper',(a+s*.002,y,z+.58*h),(.0016,.067,.026),.0006)
    for i in range(3):
        box('Ink',(a+s*.003,y+.005,z+.58*h+.005*(i-1)),(.0006,.029+.008*i,.001))
    box('Ink',(a,y,z+.30*h),(.0025,.062,.012),.001)
    for d0 in [-.027,.027]:
        box('Leather',(a+s*.002,y+d0,z+.30*h),(.004,.012,.022),.0013)
        lathe('Brass',(a+s*.004,y+d0,z+.30*h),[(0,.0024),(.001,.0024)],10,(0,s*pi/2,0))
def print_frame(s,y,z,scale):
    place('hanging_picture_frame_02',['Framed','Oak',None],(s*2.30,y,z),scale,-s*pi/2)
def edge_clock(x,y,z,scale=1.):
    for key in library:
        if key.startswith('wall_clock'):
            place(key,['WallClock',None],(x,y,z),scale,-pi/2)
def base_lamp(x,y,z,a,s=.7):
    # Preserve the lamp spring assembly and its pivots, adapt the metal clamp to a puck base.
    lathe('Ink',(x,y,z),[(0,.091),(.006,.092),(.009,.088),(.013,.041),(.036,.036),(.069,.024)],32)
    for key in library:
        if key.startswith("geo_") and key not in ('geo_base_pivot','geo_pivot-holder'):
            place(key,['AngleLamp','Bulb'],(x,y,z+.055),s,a)
def rung_ladder(x,y,top,dx):
    # Two dowels, lashed at each rung. Width fits a player with the backpack.
    for side in [-1,1]:
        tube('Oak',[(x,y+.029*side,.003),(x+dx,y+.029*side,top+.008)],.0031,10)
        tube('Rubber',[(x,y+.029*side,.002),(x+dx*.012,y+.029*side,.011)],.0036,9)
        tube('Linen',[(x+dx-.005,y+.029*side,top),(x+dx+.012,y+.029*side,top+.002),(x+dx+.022,y+.029*side,top+.002)],.002,7)
        box('Canvas',(x+dx+.018,y+.029*side,top+.002),(.023,.019,.0018),.0004)
    for k in range(24):
        u=(k+.6)/24
        a,b=x+u*dx,top*u
        tube('Wicker',[(a-.0048,y-.038,b),(a-.0048,y+.038,b)],.00216,9)
        for sign in [-1,1]:
            for j in [-1,1]:
                tube('Linen',[(a-.0024+.0054*cos(t*v/18),y+sign*.029+.0048*sin(t*v/18),b+j*.0035*cos(t*v/18)+.0011*v/18) for v in range(36)],.00079,5)
g=Assembly('Study')
for key in library:
    if key.startswith('metal_office_desk'):place(key,['Office'],(1.78,-5.10,0),1.,-pi/2)
place('dining_chair_02',['Seat'],(.993,-5.10,0),1,pi/2-.092,True)
h=.7875
rung_ladder(1.05,-4.39,h,.29)
for key in library:
    if key.startswith('classic_laptop'):
        place(key,['Notebook','Screen'],(1.785,-5.095,h+.0005),.607,-1.48)
base_lamp(2.047,-4.48,h,1.41)
tube('Rubber',[(2.05,-4.41,h+.008),(2.104,-4.391,h+.004),(2.193,-4.389,h+.004),(2.252,-4.445,h+.004),(2.263,-4.53,h-.045),
               (2.257,-4.57,.12),(2.247,-4.47,.044),(2.171,-4.158,.007),(2.18,-3.89,.01),(2.23,-3.82,.08),(2.256,-3.82,.277),(2.29,-3.82,.29)],.004,9)
place('binder_notebook',['Binder'],(1.635,-5.667,h),1,-1.426,True)
place('round_spectacles',['Spectacles',None],(1.691,-5.739,h+.016),1,-1.37,True)
place('stationery_supplies_pen_blue',['Stationery'],(1.54,-5.43,h),1,-.71,True)
place('stationery_supplies_pen_red',['Stationery'],(1.622,-5.928,h),1,.14,True)
place('stationery_supplies_eraser',['Stationery'],(1.521,-5.924,h),1,.59,True)
plant(2.068,-5.912,h,.96,.46,True)
mug(1.80,-4.639,h,-.41)
place('stationery_supplies_pencilcup',['Stationery'],(2.072,-5.474,h),1.,0.,True)
for k,suffix in enumerate(['pencil_new_a','pencil_new_b','pencil_used','pen_fancy','pencil_old']):
    a=t*k/5
    place('stationery_supplies_'+suffix,['Stationery'],(2.072+.018*cos(a),-5.474+.018*sin(a),h+.006),1.,a,True,-1.35)
tower(2.08,-5.142,h,3,.21,.28,.030)
shelf_clock(2.092,-5.143,h+.09,-1.53)
# Corkboard above the desk, with trip notes, folded swatches and reminder cards.
box('Oak',(2.272,-5.115,1.444),(.045,1.342,.792),.005)
box('Cardboard',(2.245,-5.115,1.444),(.018,1.295,.743),.004)
for n in range(13):
    a=-4.62-.24*(n%5)+R.uniform(-.05,.05)
    b=1.66-.218*(n//5)+R.uniform(-.021,.021)
    box(R.choice(['Paper','Ivory','Wicker']),(2.228-n*.0004,a,b),(.001,.149,.168),.00024,(R.uniform(-.16,.14),0,0))
    lathe(R.choice(['Terra','Midnight','Brass']),(2.209,a,b+.062),[(0,.006),(.007,.006),(.009,.002),(.021,.002)],12,(0,pi/2,0))
    if n%4==2:box('Velvet',(2.22,a,b-.013),(.001,.117,.114))
    else:
        for l in range(5):box('Walnut',(2.22,a,b-.053+.019*l),(.001,R.uniform(.065,.113),.003))
edge_clock(2.298,-4.13,1.93,1.14)
place('cardboard_box_01',['Parcel'],(1.094,-5.812,0),.947,-.23,True)
place('binder_notebook_closed',['Binder'],(1.048,-5.448,0),1,.32,True)
place('stationery_supplies_pencil_used',['Stationery'],(.852,-5.443,0),1,.877,True)
g.finish()

g=Assembly('LibraryWall')
place('wooden_bookshelf_worn',['Library'],(1.948,-2.73,0),1,-pi/2)
levels=[.1076,.3919,.6715,.9605,1.2765,1.6634,2.0632]
for k,z in enumerate(levels[:6]):
    collection(1.84,-3.314,-2.975 if k%2 else -2.87,z,-1,[.83,.89,.88,.977,1.073,.968][k])
    if k in (0,2,5):
        stash(1.904,-2.458,z,.396,.33,.18,'Canvas' if k==0 else 'Cardboard')
        if k==5:stash(1.904,-2.458,z+.18,.396,.33,.134,'Linen')
    if k in (2,3,4):tower(1.83,-2.165,z,4,.182,.139,.032)
    if k in (3,4):
        collection(1.835,-2.624,-2.283,z,-1,1.031)
        tower(1.843,-2.745,z,3,.19,.174,.047)
    if k==1:plant(1.95,-2.189,z,.762,.42,True)
plant(1.95,-2.332,2.0632,.51,1.37)
stash(1.956,-2.883,2.0632,.376,.392,.279,'Canvas')
# Book bag unpacked on the floor. The piles and two archive boxes form a route
# up to the second shelf. Rise per step 56 mm. Start from x=.89.
tower(.965,-2.395,0,2,.143,.166,.028)
tower(1.125,-2.394,0,3,.154,.206,.03733)
stash(1.304,-2.4,0,.188,.318,.168,'Linen')
book(1.343,-2.4,.168,.098,.247,.056,'Midnight',.02)
stash(1.524,-2.402,0,.238,.398,.28)
book(1.572,-2.398,.28,.128,.262,.056,'Leather',-.035)
tower(1.542,-3.165,0,2,.187,.23,.029)
place('cardboard_box_01',['Parcel'],(1.19,-3.13,0),1,-.16,True)
tree(1.95,-3.774,0,'a',.85,.17)
g.finish()


g=Assembly('ReadingNook')
# Bound rug around the front of the chair. The centre walk remains clear.
box('Rug',(-1.278,-5.082,.0035),(1.316,1.51,.007),.0034)
for side in [-1,1]:
    for n in range(3):
        box('Canvas',(-1.278,-5.082+side*(.717-n*.019),.007),(1.315,.006,.0005),.0002)
    for i in range(108):
        x=-1.926+i*.012
        tube('Linen',[(x,-5.082+side*.752,.004),(x+.003,-5.082+side*.77,.0015),(x+.002*cos(i*.237),-5.082+side*(.781+.004*sin(i)),.001)],.0012,4)
place('mid_century_lounge_chair',['Lounge'],(-1.413,-5.08,.007),.735,pi/2)
# Six modest steps formed by a box of magazines the owner was reading.
# Approach from the south beside the arms, across the leather front lip.
tower(-.82,-5.724,.007,2,.27,.153,.028)
tower(-.827,-5.548,.007,3,.308,.17,.037)
stash(-.827,-5.297,.007,.306,.306,.174,'Canvas',1)
book(-.827,-5.258,.181,.291,.194,.054,'Leather',.036)
stash(-.827,-4.977,.007,.318,.322,.29,'Cardboard',1)
book(-.902,-5.006,.297,.158,.24,.051,'Midnight',-.019)
place('side_table_01',['SideTable'],(-1.534,-4.042,.0024),1,pi/2)
base_lamp(-1.63,-4.034,.5507,-.982,.788)
mug(-1.424,-3.894,.5507,.995)
place('binder_notebook_closed',['Binder'],(-1.431,-4.169,.5507),.868,.061,True)
place('round_spectacles',['Spectacles',None],(-1.429,-4.161,.5725),.78,-.021,True)
tree(-1.51,-6.159,0,'d',.923,.135)
place('cardboard_box_01',['Parcel'],(-1.09,-6.131,0),.751,.317,True)
# Wrapped electrical lead lying flat behind the side table.
tube('Ink',[(-1.704,-4.043,.555),(-1.753,-4.009,.557),(-1.77,-3.97,.508),(-1.802,-3.938,.144),(-1.87,-3.909,.018),(-1.962,-3.892,.004),(-2.055,-3.822,.004),(-2.121,-3.792,.04),(-2.218,-3.796,.14),(-2.27,-3.819,.284),(-2.29,-3.82,.29)],.003,7)
g.finish()

g=Assembly('Gallery')
def display(x,y,s):
    for key in library:
        if key.startswith('wooden_display_shelves_01'):
            place(key,['DisplayShelf'],(x,y,-.0004),1,s*pi/2)
    collection(x+.043*s,y-.477,y-.186,.4135,s,1.24)
    tower(x+.027*s,y+.298,.4135,4,.23,.22,.034)
    stash(x,y,.7897,.263,.246,.176,'Canvas',s)
    place('ceramic_vase_01',['Ceramic'],(x,y+.326,.7897),.66,0,True)
    plant(x,y-.34,.79,.845,.11,True)
    tower(x,y,1.1647,3,.257,.202,.039)
    shelf_clock(x,y-.349,1.1647,s*pi/2)
    plant(x,y+.322,1.542,.505,.23)
    collection(x+.02*s,y-.462,y-.134,1.542,s,1.057)
display(-2.051,-2.49,1)
tree(-1.871,-3.291,0,'c',.853,1.46)
place('cardboard_box_01',['Parcel'],(-1.552,-2.43,0),1.036,-.185,True)
tower(-1.555,-1.916,0,3,.201,.262,.047)
display(2.055,-7.163,-1)
tree(1.931,-8.17,0,'b',1.18,-1.146)
place('cardboard_box_01',['Parcel'],(1.484,-8.027,0),1.206,.19,True)
stash(1.612,-7.427,0,.395,.509,.312)
stash(1.635,-7.382,.312,.359,.311,.206,'Linen')
place('binder_notebook_closed',['Binder'],(1.209,-7.511,0),1,.28,True)
# The bench by the entry has slatted storage underneath and a padded top.
for y in [-6.868,-8.482]:
    for x in [-2.122,-1.739]:
        lathe('Walnut',(x,y,0),[(0,.018),(.011,.023),(.365,.03)],16)
for i in range(7):
    box('Oak',(-2.136+i*.069,-7.675,.128),(.055,1.666,.021),.004)
box('Walnut',(-1.93,-7.675,.344),(.484,1.775,.046),.008,n=3)
cushion('Linen',(-1.93,-7.675,.41),(.496,1.758,.09),e=.19)
place('throw_pillows_01_pillow01',['Velvet'],(-2.041,-7.169,.452),.85,1.33,True)
place('throw_pillows_01_pillow02',['Canvas'],(-2.071,-7.493,.452),.738,1.59,True)
tower(-1.882,-8.219,.455,2,.268,.224,.034)
for i in range(3):
    stash(-1.928,-7.211-.466*i,.1385,.334,.406,.146,'Canvas',1)
print_frame(-1,-7.626,1.591,1.622)
print_frame(1,-8.151,1.708,.811)
# A set of wall pegs, shoulder bag and two heavy drawstrings by the entry.
box('Oak',(2.259,-8.932,1.706),(.059,.733,.119),.009)
for i in range(4):
    y=-8.653-.183*i
    tube('Brass',[(2.24,y,1.686),(2.174,y,1.686),(2.158,y,1.703),(2.154,y,1.752)],.008,9)
    lathe('Walnut',(2.154,y,1.737),[(0,.013),(.012,.016),(.027,.013)],12)
cushion('Canvas',(2.205,-8.848,1.081),(.151,.378,.416),e=.405)
for x in [2.139,2.233]:
    tube('Leather',[(x,-8.993,1.229),(x,-8.924,1.558),(2.179,-8.886,1.707),(2.178,-8.837,1.717),(2.179,-8.801,1.705),(x,-8.708,1.229)],.009,8)
for k in range(4):
    tube('Wicker',[(2.129,-9.002,1.012+.01*k),(2.126,-8.845,1.01+.01*k),(2.129,-8.699,1.011+.01*k)],.0023,6)
g.finish()

for o in list(bpy.data.meshes):
    if not o.users:bpy.data.meshes.remove(o)
for m in list(bpy.data.materials):
    if not m.users:bpy.data.materials.remove(m)
for im in list(bpy.data.images):
    if not im.users:bpy.data.images.remove(im)
bpy.context.view_layer.update()
print("ROOM_TRIANGLES",sum(len(f.vertices)-2 for ob in bpy.context.scene.objects for f in ob.data.polygons))
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Wide.blend'),compress=True)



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
