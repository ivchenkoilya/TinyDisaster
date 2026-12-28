"""Tiny Disaster. Blender 4.0, factory startup. Run via:
blender -b --factory-startup --python kit.py -- ../Room
All room coordinates are in metres, matching Room/room.py.
"""
from pathlib import Path
from math import pi,cos,sin,atan2,hypot,sqrt
from mathutils import Vector, Euler, Matrix
import bpy,bmesh,sys,json,random

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
out=Path(__file__).resolve().parent
room=Path(sys.argv[-1]) if '--' in sys.argv else out.parent/'Room'
source=out/'Sources'
tau=2*pi
rng=random.Random(49181)
pal=json.loads((room/'palette.json').read_text())
for key,color in {'P_Alloy':(.66,.425,.173),'P_Nickel':(.48,.47,.41),'P_Cork':(.42,.23,.14)}.items():
    pal[key]=dict(linear=color,roughness=.29 if key!='P_Cork' else .82)
mats={}
for k,entry in pal.items():
    a=bpy.data.materials.new(k)
    a.diffuse_color=(*entry['linear'],1)
    a.roughness=entry['roughness']
    if k in ('Brass','Steel','P_Alloy','P_Nickel'):a.metallic=.84
    mats[k]=a

class Batch:
    def __init__(self,name):
        self.name=name
        self.verts=[]
        self.faces=[]
        self.styles=[]
        self.uv={}
    def append(self,vertices,faces,mat,smooth=False):
        start=len(self.verts)
        self.verts.extend(tuple(v) for v in vertices)
        for f in faces:
            self.faces.append(tuple(i+start for i in f))
            self.styles.append((mat,smooth))
    def save(self):
        mesh=bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts,[],self.faces)
        mesh.update()
        slots=list(dict.fromkeys(m for m,_ in self.styles))
        for name in slots:mesh.materials.append(mats[name])
        uv=mesh.uv_layers.new(name='UV0')
        for f,(key,s) in zip(mesh.polygons,self.styles):
            f.use_smooth=s==True or (s=='edges' and max(abs(n) for n in f.normal)<.99999)
            f.material_index=slots.index(key)
            axis=max(range(3),key=lambda i:abs(f.normal[i]))
            u,v=[(1,2),(0,2),(0,1)][axis]
            # The hero-object maps expect a normalized UV range. Room textures tile in metres.
            scale=25. if key.startswith('P_') else 1.
            for j in f.loop_indices:
                p=self.verts[mesh.loops[j].vertex_index]
                uv.data[j].uv=self.uv[f.index][j-f.loop_start] if f.index in self.uv else (scale*p[u],scale*p[v])
        changed=mesh.validate(verbose=False)
        mesh.update()
        ob=bpy.data.objects.new(self.name,mesh)
        bpy.context.collection.objects.link(ob)
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action='DESELECT')
        ob.select_set(True)
        bpy.context.view_layer.objects.active=ob
        print('KIT',ob.name,list(ob.dimensions),len(mesh.polygons),slots,'mesh repaired',changed,flush=True)
        bpy.ops.export_scene.fbx(filepath=str(out/(self.name+'.fbx')),object_types={'MESH'},use_selection=True,
          bake_anim=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,mesh_smooth_type='FACE',
          use_triangles=True,add_leaf_bones=False)
        return ob

def box(m,p,d,b=.0,rot=(0,0,0),n=2):
    bm=bmesh.new()
    bmesh.ops.create_cube(bm,size=1)
    bm.transform(Matrix.Diagonal(Vector((*d,1))))
    if b:bmesh.ops.bevel(bm,geom=list(bm.edges),offset=min(min(d)*.485,b),segments=n,affect='EDGES',profile=.5)
    bm.verts.index_update()
    R=rot if isinstance(rot,Matrix) else Euler(rot).to_matrix()
    g.append([Vector(p)+R@v.co for v in bm.verts],[[v.index for v in f.verts] for f in bm.faces],m,'edges' if b else False)
    bm.free()

def rod(m,points,r=.001,n=7,closed=False):
    path=[Vector(p) for p in points]
    vs=[];fs=[];basis=None
    for i,p in enumerate(path):
        normal=(path[(i+1)%len(path) if i<len(path)-1 or closed else i]-path[i-1 if i or closed else i]).normalized()
        if basis is None or abs(basis.dot(normal))>.985:basis=normal.orthogonal().normalized()
        side=normal.cross(basis).normalized()
        basis=side.cross(normal).normalized()
        for j in range(n):
            vs.append(p+r*(basis*cos(tau*j/n)+side*sin(tau*j/n)))
            if i<len(path)-1 or closed:
                a=i*n+j;b=i*n+(j+1)%n
                fs.append((a,b,(b+n)%(len(path)*n),(a+n)%(len(path)*n)))
    if not closed:fs.extend([tuple(reversed(range(n))),tuple(range(len(vs)-n,len(vs)))])
    g.append(vs,fs,m,True)

def ring(m,p,r,th,rot=Matrix.Identity(3),n=40):
    rod(m,[Vector(p)+rot@Vector((r*cos(tau*i/n),r*sin(tau*i/n),0)) for i in range(n)],th,7,True)

def text(m,string,p,width,rot=(0,0,0),height=.00008,depth=.000015):
    c=bpy.data.curves.new('Glyphs','FONT')
    c.body=string
    c.align_x='CENTER'; c.align_y='CENTER'
    c.resolution_u=4
    c.fill_mode='BOTH'
    o=bpy.data.objects.new('Label',c)
    bpy.context.collection.objects.link(o)
    bpy.context.view_layer.update()
    scale=width/max(o.dimensions.x,.0001)
    c.extrude=depth/scale
    bpy.context.view_layer.update()
    me=o.to_mesh()
    R=rot if isinstance(rot,Matrix) else Euler(rot).to_matrix()
    g.append([Vector(p)+R@(v.co*scale) for v in me.vertices],[list(f.vertices) for f in me.polygons],m)
    o.to_mesh_clear()
    bpy.data.objects.remove(o,do_unlink=True)
    bpy.data.curves.remove(c)

def part(path):
    before=set(bpy.context.scene.objects)
    if path.suffix=='.glb':bpy.ops.import_scene.gltf(filepath=str(path))
    else:bpy.ops.import_scene.fbx(filepath=str(path),use_image_search=False)
    group=set(bpy.context.scene.objects)-before
    bpy.context.view_layer.update()
    for ob in sorted(group,key=lambda item:item.name):
        if ob.type=='MESH':
            yield ob.name,[ob.matrix_world@v.co for v in ob.data.vertices],ob.data
    for ob in group:bpy.data.objects.remove(ob,do_unlink=True)

# Authored volumes keep their exact UV islands for Poly Haven's jacket and page atlases.
books={}
for name,vs,me in part(room/'CC0'/'book_encyclopedia_set_01.fbx'):
    polys=[(tuple(f.vertices),f.material_index,f.use_smooth,[tuple(me.uv_layers.active.data[j].uv) for j in f.loop_indices]) for f in me.polygons]
    books[int(name[-2:])]=(vs,polys)
def volume(index,p,width,length,height,yaw):
    points,polys=books[index]
    pts=[Vector((-v.y,v.z,-v.x)) for v in points]
    bounds=[(min(a),max(a)) for a in zip(*pts)]
    tr=Matrix.Rotation(yaw,3,'Z')
    start=len(g.verts)
    for v in pts:
        unit=[(a-lo)/(hi-lo) for a,(lo,hi) in zip(v,bounds)]
        g.verts.append(tuple(Vector(p)+tr@Vector(((unit[0]-.5)*width,(unit[1]-.5)*length,unit[2]*height))))
    for face,slot,sm,uv in polys:
        g.uv[len(g.faces)]=uv
        g.faces.append(tuple(i+start for i in face))
        g.styles.append(('Pages' if slot else 'BookPrint',sm))

def ladder(base,top,east=False):
    a,b=Vector(base),Vector(top)
    up=(b-a).normalized()
    cross=Vector((0,-1,0) if east else (1,0,0))
    outwards=cross.cross(up).normalized()
    dist=(b-a).length
    count=round(dist/.0168)
    def P(s,h,offset=0):return a+up*h+cross*s+offset*outwards
    for sign in (-1,1):
        rail=.0169*sign
        rod('Oak',[P(rail,.0008),P(rail,dist+.008)],.00232,12)
        for h in [.0011,dist+.008]:
            rod('Wicker',[P(rail,h-.00025),P(rail,h+.00025)],.00234,12)
        rod('Walnut',[P(rail,.0003),P(rail,.0049)],.00249,12)
        for h in (dist-.012,dist-.007):
            rod('Linen',[P(rail+.0029*cos(tau*j/14),h,.0029*sin(tau*j/14)) for j in range(14)],.0007,6,True)
    for i in range(count):
        h=(i+.62)*dist/count
        rod('Oak',[P(-.022,h,.00395),P(.022,h,.00395)],.00172,12)
        for sign in [-1,1]:
            x=.0169*sign
            rod('Walnut',[P(sign*.02195,h,.00395),P(sign*.0221,h,.00395)],.00158,11)
            # Double square lashings around the rung and upright with trailing knot.
            for side in (-1,1):
                for turn in range(2):
                    path=[]
                    for k in range(17):
                        angle=tau*k/16
                        dx=.00327*cos(angle)
                        path.append(P(x+dx,h+side*dx+.00115*(turn-.5),.00168+.00477*sin(angle)))
                    rod('Canvas' if not turn else 'Linen',path[:-1],.00061,5,True)
            rod('Wicker',[P(x+.0035*sign,h+.003,.002),P(x+.0038*sign,h,.0055),P(x+.002*sign,h-.002,.0065),P(x+.0043*sign,h-.0038,.005)],.00073,6)
    print('RUNGS',count)

g=Batch('Access')
ladder((-.475,-.267,.009),(-.475,-.2041,.375))
ladder((1.765,-.307,.0),(1.847,-.307,.549),True)

def cardboard(start,end,width):
    a,b=Vector(start),Vector(end)
    direction=(b-a).normalized()
    across=direction.cross(Vector((0,0,1))).normalized()
    normal=across.cross(direction).normalized()
    length=(b-a).length
    R=Matrix((across,direction,normal)).transposed()
    def point(x,y,z):return a+R@Vector((x,y,z))
    # Panel skins and exposed corrugations run continuously to both cut ends.
    for z in [-.00352,-.00033]:
        box('Cardboard',point(0,length*.5,z),(width,length,.00066),.00019,R)
    for side in [-1,1]:
        steps=round(length/.002)
        rod('Wicker',[point((width*.5-.00046)*side,length*j/steps,-.0019+.00108*sin(j*pi*.5)) for j in range(steps+1)],.00038,4)
        box('Walnut',point((width*.5-.0016)*side,length/2,-.00186),(.0007,length,.0029),0,R)
    for i in range(3):
        shift=(i+.18)*length/2.38
        x=rng.uniform(-.013,.013)
        T=R@Matrix.Rotation(rng.uniform(-.116,.122),3,'Z')
        box('Canvas',point(x,shift,.000145),(.067,.014,.00031),.0001,T)
        for dx in [-.029,.026]:
            box('Paper',point(x+dx,shift,.00026),(.005,.005,.00029),.00009,T)

for _,scanverts,scan in part(source/'cardboard_box_01.fbx'):
    scanfaces=[list(f.vertices) for f in scan.polygons]
    scanbounds=[(min(a),max(a)) for a in zip(*scanverts)]
def crate(center,w,d,h,rot,topplate=True):
    p=Vector(center)
    R=Matrix.Rotation(rot,3,'Z')
    basis=[Vector(((v[0]-scanbounds[0][0])/(scanbounds[0][1]-scanbounds[0][0])-.5,
                   (v[1]-scanbounds[1][0])/(scanbounds[1][1]-scanbounds[1][0])-.5,
                   (v[2]-scanbounds[2][0])/(scanbounds[2][1]-scanbounds[2][0]))) for v in scanverts]
    g.append([p+R@Vector((v.x*w,v.y*d,v.z*(h-.004))) for v in basis],scanfaces,'Cardboard',True)
    def bit(m,c,size,b=.00051):box(m,p+R@Vector(c),size,b,R)
    if topplate:
        bit('Cardboard',(0,0,h-.002),(w+.002,d+.002,.004),.001)
        bit('Walnut',(0,0,h+.00005),(.0009,d,.00016),0)
        for sign in (-1,1):
            bit('Wicker',(0,sign*(d*.5-.008),h+.00027),(.033,.018,.00044))
            bit('Wicker',(0,sign*d*.5,h-.012),(.033,.00076,.024))
    # A folded dispatch sticker on the outward face.
    label=R@Matrix.Rotation(-pi/2,3,'Z')@Matrix.Rotation(pi/2,3,'X')
    c=p+R@Vector((-w*.5-.00025,-d*.21,h*.67))
    box('Paper',c,(.065,.037,.00055),.00021,label)
    for i in range(23):
        box('Ink',c+label@Vector((-.028+.00174*i,-.006,.0004)),(rng.uniform(.0004,.0014),.012,.0003),0,label)
    text('Ink','POST  013',c+label@Vector((-.008,.008,.00047)),.036,label)
    for y in [-.003,.005]:
        rod('Ink',[c+label@Vector((.022,y,.0003)),c+label@Vector((.026,y+.004,.0003)),c+label@Vector((.018,y+.004,.0003))],.00046,5)

def bookcase_path(x,y,angle,z):
    # Isolated packets of books make stair landings. Their exact height keeps the two
    # taped ramps below the walking-slope limit without invisible helper geometry.
    R=Matrix.Rotation(angle,3,'Z')
    def P(d,h):return Vector((x,y,z))+R@Vector((0,d,h))
    crate(P(-.342,0),.157,.232,.124,angle+.018)
    volume(7,P(-.338,.125),.156,.222,.029,angle+.04)
    cardboard(P(-.712,.0033),P(-.439,.158),.088)
    crate(P(0,0),.161,.212,.286,angle-.011)
    cardboard(P(-.4,.157),P(-.076,.410),.082)
    high=.287
    for i,k in enumerate([13,17,15,9]):
        height=[.031,.034,.033,.022][i]
        volume(k,P(.017+i*.003,high),.161-i*.003,.199-i*.005,height,angle+[.012,-.026,.02,-.048][i])
        high+=height
    return P(.101,high+.002)

bookcase_path(-1.226,-.059,pi,.0001)
tip=bookcase_path(1.019,.474,-.56,.009)
# An 8 mm clearance shim beyond the crown of the curved cushion.
# Measured the full width of the corrugated underside against LoungeChair.
landing=Vector((1.193,.751,.470))
cardboard(tip,landing,.083)
direction=(landing-tip).normalized()
across=direction.cross(Vector((0,0,1))).normalized()
ramp=Matrix((across,direction,across.cross(direction))).transposed()
for sign in (-1,1):
    position=landing-.013*direction+.028*sign*across
    box('Cardboard',position-Vector((0,0,.0079)),(.020,.024,.0075),.0006,ramp)
    box('Wicker',position-Vector((0,0,.0057)),(.022,.025,.0023),.0003,ramp)
g.save()

# The spare gear is tipped flat and chamfered using alternating satin nickel
# and darkened brass around its original bearing.
g=Batch('Gear')
for _,vs,mesh in part(source/'spur-gear.glb'):
    transformed=[Vector((x*.027/.114,-(z-.057)*.027/.114,y*.0114/.036)) for x,y,z in vs]
    g.verts.extend(tuple(v) for v in transformed)
    for f in mesh.polygons:
        ids=list(f.vertices)
        center=sum((transformed[j] for j in ids),Vector())/len(ids)
        radius=hypot(center.x,center.y)
        mat='P_Nickel' if radius>.0112 or radius<.0042 else 'P_Alloy'
        g.faces.append(tuple(ids))
        g.styles.append((mat,f.use_smooth))
    print('Gear profile',sorted(set((round(hypot(v.x,v.y)*10000),round(abs(v.z)*10000)) for v in transformed))[:58])
g.save()

g=Batch('Chip')
# 28-pin moulded body. The seam separates a satin cover from the darker substrate.
box('Rubber',(0,0,.00143),(.0354,.00688,.00243),.00042,n=4)
box('Ink',(0,0,.00232),(.03562,.00704,.00037),.00016,n=3)
box('Rubber',(0,0,.00301),(.0354,.00691,.00170),.00045,n=5)
for i in range(14):
    x=.00254*(i-6.5)
    for s in [-1,1]:
        # Stamp a single piece of stock per contact, with a rolled shoulder and a narrowed foot.
        points=[(.00305,.00231,.00115),(.00362,.00231,.00115),(.00391,.00226,.00115),
            (.00408,.00213,.00115),(.00415,.0019,.00115),(.00423,.0006,.00113),
            (.00425,.00043,.00055),(.00439,-.00372,.00049),(.00439,-.00399,.00033)]
        vs=[];fs=[]
        for j,(y,z,w) in enumerate(points):
            a=points[max(0,j-1)];b=points[min(len(points)-1,j+1)]
            dy=b[0]-a[0];dz=b[1]-a[1];L=hypot(dy,dz)
            ny=-dz/L*.000114;nz=dy/L*.000114
            for side,l in [(-1,-1),(1,-1),(1,1),(-1,1)]:
                vs.append((x+side*w/2,s*(y+l*ny),z+l*nz))
            if j:
                for k in range(4):
                    end=4*j+k; after=4*j+(k+1)%4
                    fs.append((end-4,after-4,after,end))
        fs.extend([(3,2,1,0),tuple(range(len(vs)-4,len(vs)))])
        g.append(vs,[f if s==-1 else f[::-1] for f in fs],'P_Nickel')
ring('Ink',(-.01475,-.00141,.003842),.000665,.00009,n=28)
ring('Brass',(-.01475,-.00141,.00388),.00048,.000061,n=28)
for i in [-1,1]:
    for j in range(3):box('Ink',(.016,i*(.0017-j*.00039),.003855),(.00124,.000125,.000085),.000027)
text('Paper','TD  47C28',(-.001,.00104,.003901),.0158)
text('Cardboard','V 01    /   2241',(-.001,-.00147,.003893),.0106)
for h in [-1,0,1]:
    box('Brass',(-.0116+h*.00066,.0002+h*.00026,.00388),(.00031,.0021,.00008),.00003,(0,0,-.25))
g.save()

g=Batch('BaseKit')
# Injection-moulded catch tray registered on the existing grey toolbox.
x,y,z=-1.579,-.584,.0415
box('Midnight',(x,y,z+.0016),(.089,.069,.0032),.00145, n=4)
box('Rubber',(x,y,z+.00351),(.079,.058,.00075),.00026)
for sg in [-1,1]:
    box('Midnight',(x+.0427*sg,y,z+.008),(.0032,.067,.0157),.0012,n=4)
    box('Midnight',(x,y+.0324*sg,z+.008),(.085,.0032,.0157),.0009,n=4)
    box('Brass',(x+.0429*sg,y,z+.0158),(.0041,.069,.0014),.00067,n=3)
    box('Brass',(x,y+.0324*sg,z+.0158),(.086,.0045,.0014),.00067,n=3)
    for j in [-1,1]:
        box('Steel',(x+.0437*sg,y+.022*j,z+.008),(.0021,.0068,.012),.00087)
        box('Rubber',(x+.0445*sg,y+.022*j,z+.009),(.0025,.004,.005),.00061)
    for j in [-1,0,1]:
        box('Brass',(x+.044*sg,y+.012*j,z+.008),(.0016,.002,.007),.00028,(.455,0,0))
    for j in [-1,0,1]:
        box('Bulb',(x+.032*j,y+.0324*sg,z+.0166),(.004,.002,.0016),.00069)
# Framed workshop checklist mounted on inner wall, cut-paper diagrams pinned with pushpins.
x,y,z=-1.475,-.536,.0715
r=Matrix.Rotation(pi/2,3,'X')
box('Walnut',(x,y,z),(.136,.0042,.079),.00187,n=3)
box('P_Cork',(x,y-.0021,z),(.129,.00139,.072),.00042)
for s in [-1,1]:
    box('Oak',(x+s*.066,y-.003,z),(.003,.003,.077),.00055)
    box('Oak',(x,y-.003,z+s*.0375),(.132,.003,.003),.00055)
box('Paper',(x,y-.0034,z+.023),(.101,.001,.014),.0004)
text('Ink','FIRST   CONTACT',(x,y-.004,z+.023),.081,r)
for i in range(3):
    c=x+(i-1)*.041
    itemz=z-.008
    box('Ivory',(c,y-.0034,itemz),(.034,.00064,.041),.00022,(0,.031*(i-1),0))
    rod('Brass',[(c,y-.0036,itemz+.017),(c,y-.006,itemz+.017)],.00064,10)
    rod('Rust',[(c,y-.0058,itemz+.017),(c,y-.008,itemz+.017)],.00172,14)
    yy=y-.00394
    text('Ink',['01   AA','02   CHIP','03   GEAR'][i],(c,yy,itemz-.012),.023,r)
    if not i:
        box('Ink',(c,yy,itemz+.003),(.022,.00027,.0076),.00011)
        box('Brass',(c+.007,yy-.00022,itemz+.003),(.008,.00027,.0076),.00011)
        box('Steel',(c+.0118,yy,itemz+.003),(.002,.00039,.0031),.00011)
    elif i==1:
        box('Ink',(c,yy,itemz+.003),(.021,.00028,.0088),.00011)
        for j in range(-3,4):
            for s in [-1,1]:box('Ink',(c+.0027*j,yy,itemz+.003+s*.0057),(.0011,.00021,.0028),.00008)
    else:
        ring('Ink',(c,yy,itemz+.003),.0055,.00086,r,n=22)
        ring('Ink',(c,yy,itemz+.003),.0018,.00056,r,n=18)
        for k in range(8):
            a=k*pi/4
            box('Ink',(c+.0067*cos(a),yy,itemz+.003+.0067*sin(a)),(.003,.00025,.0025),.00011,(0,-a,0))
# A short drooping lamp chain and captive enamel clips at both ends.
for j in range(3):
    first=-1.609+.078*j
    pts=[(first+.078*i/24,-.557,.114-.010*sin(i*pi/24)) for i in range(25)]
    rod('Rubber',pts,.00063,7)
    c=pts[12]
    rod('Brass',[c,(c[0],c[1],c[2]-.003)],.00222,10)
    rod('Bulb',[(c[0],c[1],c[2]-.002),(c[0],c[1],c[2]-.006)],.00261,12)
for j in range(4):
    xx=-1.609+.078*j
    rod('Steel',[(xx,-.538,.114),(xx,-.558,.114),(xx,-.559,.116)],.0008,7)
g.save()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Kit.blend'),compress=True)
