"""Tiny Disaster. Decor in Blender metres using Art/Wide/room.py geometry helpers."""
import random, math, bpy, bmesh
from math import sin,cos,pi
from mathutils import Euler, Vector, Matrix
from pathlib import Path
out=Path(__file__).resolve().parent
cc0=out.parent/'Wide'/'CC0'
import sys
if '--' in sys.argv: cc0=Path(sys.argv[-1])
assert cc0.is_dir(),cc0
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
# Keep author UV islands on CC0 artwork, even on split corners. All props
# are baked into their host furniture assembly to avoid extra actors and draw calls.
SOURCES={'book_encyclopedia_set_01','potted_plant_02','potted_plant_04','ceramic_vase_01','hanging_picture_frame_02','binder_notebook','round_spectacles','wall_clock'}
library={}
for src in sorted(cc0.glob('*.fbx')):
    if src.stem not in SOURCES:continue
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

g=Assembly('LivedIn')

# In Blender the TV and the library are on +X. Local yaw turns -Y to the room.
def transform(index,origin,yaw):
    rot=Matrix.Rotation(yaw,3,'Z')
    for i in range(index,len(g.vertices)):
        g.vertices[i]=tuple(Vector(origin)+rot@Vector(g.vertices[i]))

def ledge(pos,width,depth,yaw):
    n=len(g.vertices)
    box('Oak',(0,-depth/2,-.018),(width,depth,.036),.0034,n=3)
    for x in [-.36*width,.36*width]:
        box('Walnut',(x,-.009,-.113),(.038,.018,.158),.003)
        box('Walnut',(x,-depth*.394,-.048),(.038,depth*.782,.024),.003)
        tube('Brass',[(x,-.018,-.175),(x,-.028,-.175),(x,-depth*.687,-.064),(x,-depth*.687,-.05)],.005,8)
        for z in [-.077,-.14]:
            lathe('Brass',(x,-.018,z),[(0,.005),(.002,.0047),(.003,.003)],12,(pi*.5,0,0))
    transform(n,pos,yaw)

def saved_books(x,y,z,side,count,scale):
    for j in range(count):
        i=(j*7+5)%20+1
        key='book_encyclopedia_set_01_book%02d'%i
        vs=library[key][0]
        w=(max(v.x for v in vs)-min(v.x for v in vs))*scale
        place(key,['BookPrint','Pages'],(x+R.uniform(-.005,.006),y+w*.5,z),scale,side*pi/2,True)
        y+=w+.002
    return y

def stack(x,y,z,a,scale,N):
    for k in range(N):
        z=volume([13,1,2,9,15][k],(x+.004*sin(k),y+.006*cos(k),z),a+.082*sin(k*7),scale-k*.028)
    return z

# Pothos heart leaves with a curved spine, two twisted lobes and tapered tips.
def ivy(x,y,z,angle,length,chains,scale=1):
    n=len(g.vertices)
    for j in range(chains):
        x0=(j-(chains-1)/2)*.061*scale
        t0=R.uniform(0,6.28)
        l=length*(.69+.31*cos(j*2.23+.13))
        count=max(5,int(l/(.052*scale)))
        path=[(x0*.12,.105,.051),(x0*.83,.045,.048),(x0,.009,.027)]
        for k in range(count):
            f=k/(count-1)
            side=(-1)**(j+k)
            p=Vector((x0+(.016*sin(f*5+t0)+.026*sin(f*8+t0))*scale,-(.018+.014*cos(f*5+t0))*scale,-l*f))
            path.append(tuple(p))
            width=R.uniform(.027,.044)*scale*(1-.37*f)
            mid=p+Vector((side*width*.65,-width*.61,-.011))
            tube('Moss',[p,mid],.0012*scale,5)
            theta=.47*side+R.uniform(-.21,.22)
            def leaf(v,u):
                s=u*2-1
                cross=width*s*(max(0,sin(pi*(v*.996+.002)**.665))**.74)
                h=width*(1.88*v-.72*abs(cross/width)*(1-v)**2)
                return tuple(mid+Vector((cross*cos(theta)+h*sin(theta),-.53*width*sin(v*pi)+.21*abs(cross)-.17*h,-h*cos(theta)+cross*sin(theta))))
            sheet('Leaf' if k%4==2 else 'Moss',9,4,leaf)
            tube('Moss',[leaf(v/10,.5) for v in range(11)],.00067*scale,4)
        tube('Moss',path,.0019*scale,6)
    transform(n,(x,y,z),angle)

def hanging(x,y,z,s,angle):
    # Braided drop from ceiling, brass ring, three crossed cotton cords and tassel.
    plant(x,y,z,s,angle)
    h=z+.513*s
    tube('Brass',[(x+.023*cos(t*k/32),y,h+.023*sin(t*k/32)) for k in range(32)],.003,8,True)
    lathe('Brass',(x,y,2.58),[(0,.013),(.007,.013),(.012,.032),(.02,.033)],24)
    for k in range(3):
        tube('Linen',[(x+.003*cos(k*t/3+j*.49),y+.003*sin(k*t/3+j*.49),h+.021+(2.58-h-.021)*j/46) for j in range(47)],.0028,6)
        a=k*t/3+angle
        for side in (-1.,1.):
            tube('Canvas',[(x+s*r*cos(a+side*b),y+s*r*sin(a+side*b),z+s*w) for w,r,b in
                 [(-.071,0,0),(-.006,.155,.48),(.018,.192,.55),(.162,.224,1.045),(.265,.24,.35),(.329,.243,0),(.519,.218,0),(.905,.035,0),(1.015,.013,0)]],.0026,7)
    for k in range(14):
        a=k*t/14
        tube('Linen',[(x+.006*cos(a),y+.006*sin(a),z-.021),(x+.013*cos(a),y+.013*sin(a),z-.132+R.uniform(-.008,.008))],.0014,5)
    for k in range(3):
        lathe('Wicker',(x,y,z-.028+.004*k),[(0,.01),(.004,.01)],16)
    ivy(x+.218*s*sin(angle),y-.218*s*cos(angle),z+.32*s,angle,.655,3,.96)

def speaker(y):
    # Walnut veneer, recessed tweeter and woofer, cloth surround, brass connector.
    z=.924
    ledge((2.30,y,z),.278,.249,-pi/2)
    a=len(g.vertices)
    for x in (-.067,.067):
        for b in (-.05,.071):lathe('Rubber',(x,b,0),[(0,.009),(.009,.009)],16)
    box('Walnut',(0,.005,.156),(.191,.193,.294),.009,n=4)
    box('Ink',(0,-.094,.156),(.173,.012,.273),.004,n=3)
    for h,r in ((.113,.069),(.238,.036)):
        lathe('Rubber',(0,-.099,h),[(p*r,q*r) for p,q in ((0,1),(.058,1),(.093,.959),(.096,.916),(.077,.871),(.082,.806),(.129,.751),(.146,.688),(.11,.613),(.051,.56),(.004,.31),(.023,.21),(.083,.14),(.121,.03))],48,(pi/2,0,0))
        tube('Brass',[(r*.861*cos(t*j/48),-.099-.081*r,h+r*.861*sin(t*j/48)) for j in range(48)],.001,6,True)
        for j in range(4):
            b=pi/4+j*pi/2
            lathe('Steel',(.933*r*cos(b),-.099-.099*r,h+.933*r*sin(b)),[(0,.00165),(.001,.0014)],8,(pi/2,0,0))
    box('Brass',(0,-.1007,.032),(.036,.002,.006),.0009)
    transform(a,(2.162,y,z),-pi/2)
    sign=1 if y>0 else -1
    tube('Rubber',[(2.253,y,z+.11),(2.28,y,z+.086),(2.29,y-.08*sign,z+.05),(2.292,y-.21*sign,z+.004),(2.292,y-.41*sign,z-.072),(2.292,y-.742*sign,z-.111),(2.118,y-.87*sign,z-.13)],.0024,7)

# Long ledge above the screen. Ivy descends only outside the panel silhouette.
ledge((2.3,.07,1.69),2.043,.248,-pi/2)
speaker(1.271)
speaker(-1.228)
plant(2.161,.953,1.69,.423,.16)
ivy(2.047,.948,1.822,-pi/2,.983,4)
plant(2.164,-.799,1.69,.396,.33)
ivy(2.044,-.778,1.809,-pi/2,.73,3,.85)
saved_books(2.15,-.612,1.69,-1,7,.973)
stack(2.172,.523,1.69,-1.614,.994,3)
place('ceramic_vase_01',['Ceramic'],(2.157,.229,1.69),.949,.34,True)
place('ceramic_vase_01',['Ceramic'],(2.12,.077,1.69),.516,.29,True)
plant(2.155,-.214,1.69,.824,.41,True)
# Book behind the AV receiver and a small stack of journals in the vacant bay.
top=stack(2.039,.517,.350,-1.568,.721,3)
place('round_spectacles',['Spectacles',None],(2.036,.52,top),.681,-1.37,True)

# Plant hanger brackets sit inward of voile folds and above the chair and lamp.
hanging(.93,1.315,1.392,.5,-.15)
hanging(-1.799,-5.397,1.514,.5,1.62)
place('hanging_picture_frame_02',['Framed','Oak',None],(1.89,1.9,1.55),.932,0)
for key in library:
    if key.startswith('wall_clock'):
        place(key,['WallClock',None],(-1.847,1.90,2.063),1.12,0)

# A cut-paper panorama in the large blank interval between entry doors.
# Its contour and accents are modelled, not a decal or an external illustration.
def valley(position,w,h,yaw):
    n=len(g.vertices)
    box('Walnut',(0,0,0),(w+.126,.043,h+.126),.006,n=3)
    box('Brass',(0,-.021,0),(w+.088,.006,h+.088),.002)
    box('Canvas',(0,-.024,0),(w+.08,.004,h+.08),.0018)
    box('Paper',(0,-.026,0),(w,.004,h),.001)
    lathe('Terra',(.186*w,-.028,.118*h),[(0,.174*h),(.001,.174*h)],72,(pi/2,0,0))
    # Two distant slopes and a dark bank of evergreens round the lake.
    for j,col in enumerate(['Wicker','Velvet','Moss','Midnight']):
        ridge=[.085,.022,-.155,-.361][j]
        def hills(u,v):
            peaks=.023*sin(15*u+j*6)+.028*sin(28*u+j*13)+.013*cos(51*u+j)+.007*cos(102*u+2*j)
            peak=6.5*(u-.56)**2
            return (w*(u-.5),-.03-j*.0016,h*(-.5+v*(.5+ridge+.096*peak+peaks)))
        sheet(col,160,1,hills)
    for i in range(31):
        x=R.uniform(-.482,.482)
        if -.14<x<.29:continue
        d=R.uniform(.072,.227)
        z=-.345+(.06 if x<0 else .03)
        box('Midnight',(x*w,-.037,(z+.06)*h),(.002,.001,d*h))
        for j in range(4):
            width=d*(.123-j*.019)*h
            g.add([(x*w-width,-.038,z*h),(x*w+width,-.038,z*h),(x*w,-.038,h*(z+.49*d))],[(0,1,2)],'Midnight')
            z+=d*.181
    for j in range(17):
        box('Wicker',((.111+.015*sin(7*j))*w,-.038,(-.198-.009*j)*h),(.032+R.uniform(.01,.12),.0014,.0026),.0004,n=1)
    # A little flight of swallows on the horizon.
    for x,z,size in [(-.18,.202,.025),(-.082,.267,.033),(-.243,.32,.015)]:
        tube('Ink',[(x*w+size*v,-.032,h*z+size*u) for v,u in ((-1,.09),(-.62,.136),(0,-.12),(.55,.18),(1,.21))],.00168,6)
    transform(n,position,yaw)
valley((-.13,-9.477,1.675),1.134,.71,pi)
ledge((-.106,-9.50,.981),1.413,.307,pi)
plant(.431,-9.351,.981,.502,.28)
ivy(.443,-9.181,1.133,pi,.535,4)
top=stack(.113,-9.329,.981,pi-.05,.998,3)
place('round_spectacles',['Spectacles',None],(.107,-9.33,top),.97,3.03,True)
place('binder_notebook_closed',['Binder'],(-.205,-9.306,.981),.974,-2.67,True)
place('ceramic_vase_01',['Ceramic'],(-.691,-9.353,.981),.998,.031,True)
plant(-.472,-9.329,.981,.698,.19,True)
for x in [-.369,-.24,-.111,.018,.147]:
    tube('Brass',[(x,-9.414,.952),(x,-9.414,.911),(x,-9.403,.894),(x,-9.378,.894),(x,-9.369,.909)],.0049,9)
for x in [-.369,-.24,.147]:
    tube('Steel',[(x+.022*cos(t*j/24),-9.39,.876+.022*sin(t*j/24)) for j in range(24)],.00177,6,True)
    for j in range({-.369:1,-.24:3,.147:2}[x]):
        m='Brass' if j==1 else 'Steel'
        a=len(g.vertices)
        lathe(m,(0,0,0),[(0,.011),(.003,.011)],18,(pi/2,0,0))
        box(m,(0,-.0015,-.022),(.006,.003,.036),.0007)
        for k in range(3):
            box(m,(.004,-.0015,-.028-k*.004),(.005,.003,.002),.0004)
        transform(a,(x+j*.005-.005,-9.386-j*.005,.848),-.31+j*.277)

# Higher books and pottery, with asymmetric arrangements on matching cubbies.
ivy(1.678,-2.161,2.121,-pi/2,.831,3,.785)
tube('Moss',[(1.929,-2.332,2.207),(1.814,-2.292,2.104),(1.783,-2.161,2.158),(1.684,-2.161,2.142)],.0031,6)
plant(1.847,-2.766,.6718,.73,.39,True)
place('ceramic_vase_01',['Ceramic'],(1.88,-2.211,1.6638),.512,-.29,True)
stack(1.919,-2.798,1.6634,-1.39,.91,3)
# No props on the .3919 metre shelf. It is both a landing and a pickup site.
for s,x,y in ((1,-2.051,-2.49),(-1,2.055,-7.163)):
    plant(x,y,.4138,.775,.1*s,True)
    saved_books(x+.042*s,y+.212,1.165,s,6,1.098)
    place('binder_notebook_closed',['Binder'],(x,y-.006,1.54225),.86,s*1.65,True)
    ivy(x+s*.183,y+.344,1.694,s*pi/2,.874 if s==1 else .64,3,.825)
    place('ceramic_vase_01',['Ceramic'],(x,y-.298,.051),.712,.145,True)
    stack(x,y+.305,.051,s*1.57,.86,4)
    if s==1:
        saved_books(x,y-.108,.051,s,6,1.008)
    else:
        plant(x,y,.051,.86,.22,True)
# Additional art on the return wall above the left book cabinet.
def folio(position,yaw):
    # A different botanical companion print, made with curved two-tone leaves.
    n=len(g.vertices)
    box('Walnut',(0,0,0),(.913,.042,.604),.005,n=3)
    box('Brass',(0,-.021,0),(.883,.005,.574),.0018)
    box('Paper',(0,-.024,0),(.875,.003,.566),.001)
    lathe('Terra',(.134,-.026,.046),[(0,.185),(.001,.185)],64,(pi/2,0,0))
    for j in range(3):
        base=(-.204+j*.167,-.029-j*.0034,-.234)
        last=Vector(base)
        path=[last]
        def sprig(root,vh,theta,m):
            def ch(v,u):
                w=vh*.217*(u*2-1)*sin(pi*(v*.997+.001))
                return tuple(root+Vector((vh*v*sin(theta)+w*cos(theta),-.001*sin(v*pi),vh*v*cos(theta)-w*sin(theta))))
            sheet(m,15,3,ch)
        for k in range(5):
            dx=(.036-.004*k) if j==2 else (-.015 if j==0 else .014*cos(k))
            dz=.066 if j==0 else .048 if j==2 else .073
            p=last+Vector((dx,0,dz))
            path.append(p)
            sign=(-1)**(k+j)
            sprig(p,.14-.007*k,sign*(1.27-.153*k)+(.445 if j==2 else -.15),'Velvet' if j==1 else 'Midnight')
            last=p
        tube('Midnight',path,.0023,5)
    transform(n,position,yaw)
folio((-2.277,-2.621,2.159),pi/2)
# A stack of three volumes on the open shelf of the reading side-table.
stack(-1.568,-4.084,.3529,1.594,.857,3)

g.finish()
obj=bpy.data.objects['LivedIn']
mesh=obj.data
assert tuple(obj.location)==(0,0,0)
assert len(mesh.uv_layers.active.data)==len(mesh.loops)
assert all(math.isfinite(x) for v in mesh.vertices for x in v.co)
assert all(math.isfinite(x) for uv in mesh.uv_layers.active.data for x in uv.uv)
print('AABB',[(min(x),max(x)) for x in zip(*g.vertices)],flush=True)
for v in mesh.vertices:
    x,y,z=v.co
    assert -2.31<x<2.31 and -9.51<y<1.91 and 0<z<2.61,(x,y,z)
    assert abs(x)>.61 or (y< -9.04 and z>.32),(x,y,z)
    assert z>.65 or y< -9.04 or (1.653<abs(x)<2.286 and y< -1.87) or (-1.76<x<-1.32 and -4.32<y<-3.79) or (x>1.90 and .361<y<.647),(x,y,z)
print('DECOR',len(mesh.vertices),'verts',sum(len(f.vertices)-2 for f in mesh.polygons),'triangles',len(mesh.materials),'slots',flush=True)
for seq in (bpy.data.meshes,bpy.data.materials,bpy.data.images):
    for d in list(seq):
        if not d.users:seq.remove(d)
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'LivedIn.blend'),compress=True)
bpy.ops.object.select_all(action='DESELECT')
obj.select_set(True)
bpy.context.view_layer.objects.active=obj
bpy.ops.export_scene.fbx(filepath=str(out/'LivedIn.fbx'),object_types={'MESH'},use_selection=True,
   use_mesh_modifiers=True,bake_anim=False,axis_forward='-Y',axis_up='Z',
   apply_unit_scale=True,mesh_smooth_type='FACE',use_triangles=True,add_leaf_bones=False)
