"""Original miniature film: Alpine post. Blender 4.0 background, CPU.
Four camera moves plus a cable flight, a train, a village and a balloon race.
-- --preview generates only four frames in Saved, -- --film bakes the two reels.
"""
from pathlib import Path
from math import pi,cos,sin,exp,tau
from random import Random
import sys,bpy,numpy as np
from mathutils import Vector,Matrix

assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
here=Path(__file__).parent
frames=here.parents[1]/'Saved'/'Alpine'
frames.mkdir(parents=True,exist_ok=True)
bpy.context.preferences.filepaths.save_version=0
sc=bpy.context.scene
sc.render.engine='CYCLES'
sc.render.threads_mode='FIXED'
sc.render.threads=5
sc.cycles.samples=9
sc.cycles.max_bounces=0
sc.cycles.use_denoising=False
sc.cycles.use_adaptive_sampling=False
sc.render.use_persistent_data=True
sc.view_settings.view_transform='Standard'
sc.render.image_settings.file_format='PNG'
sc.render.image_settings.color_mode='RGB'
sc.render.resolution_x=512
sc.render.resolution_y=288
sc.render.resolution_percentage=100
sc.render.fps=12
sc.frame_start=1
sc.frame_end=224
sc.render.filepath=str(frames/'shot')
world=bpy.data.worlds.new('Mountain haze')
sc.world=world
world.use_nodes=True
world.node_tree.nodes.get('Background').inputs[0].default_value=(.37,.67,.87,1)
rng=Random(184)
def rgb(col):return tuple((c/255.)**2.2 for c in bytes.fromhex(col))

# The cartoon uses baked facet lighting. Realtime apartment lights won't
# change a broadcast and no scene capture, audio or media codec is needed.
mat=bpy.data.materials.new('Gouache')
mat.use_nodes=True
nodes=mat.node_tree.nodes
wire=mat.node_tree.links.new
ink=nodes.new('ShaderNodeVertexColor')
ink.layer_name='Ink'
lit=nodes.new('ShaderNodeEmission')
wire(ink.outputs[0],lit.inputs[0])
wire(lit.outputs[0],nodes.get('Material Output').inputs[0])
sun=Vector((-.64,-.51,.82)).normalized()
class Group:
    def __init__(self):self.p=[];self.f=[];self.c=[]
    def face(self,points,col,shade=True):
        points=[Vector(p) for p in points]
        self.f.append(tuple(range(len(self.p),len(self.p)+len(points))))
        self.p.extend(points)
        normal=(points[1]-points[0]).cross(points[-1]-points[0]).normalized()
        k=(.63+.45*normal.dot(sun)) if shade else 1
        light=rgb(col) if isinstance(col,str) else col
        self.c.append((*[max(0,c*k) for c in light],1))
    def save(self,name):
        me=bpy.data.meshes.new(name)
        me.from_pydata(self.p,[],self.f)
        me.materials.append(mat)
        me.update()
        data=me.color_attributes.new(name='Ink',type='BYTE_COLOR',domain='CORNER')
        data.data.foreach_set('color',np.repeat(np.array(self.c,dtype=np.float32),[len(f) for f in self.f],axis=0).reshape(-1))
        o=bpy.data.objects.new(name,me)
        sc.collection.objects.link(o)
        self.__init__()
        return o
g=Group()
def box(p,d,c,rot=None):
    v=[Vector(p)+(rot or Matrix.Identity(3))@Vector((w*(.5 if i&(1<<j) else -.5) for j,w in enumerate(d))) for i in range(8)]
    for f in [(0,1,5,4),(2,6,7,3),(1,3,7,5),(0,4,6,2),(0,2,3,1),(4,5,7,6)]:
        g.face([v[i] for i in f],c)
def ball(p,rx,ry,rz,c,n=12):
    def point(i,j):return (p[0]+cos(j*pi/6)*cos(i*tau/n)*rx,p[1]+cos(j*pi/6)*sin(i*tau/n)*ry,p[2]+sin(j*pi/6)*rz)
    for j in range(-3,3):
        for i in range(n):
            g.face([point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)],c)
def pine(x,y,z,h):
    box((x,y,z+h*.25),(.061*h,.061*h,h*.5),'733A2C')
    for k in range(3):
        c=rng.choice(('1E5760','2E7270','36877D','277875'))
        r=.22*h*(1.-k*.17)
        def v(i):return (x+r*cos(i*pi/4),y+r*sin(i*pi/4),z+h*(.19+k*.18))
        for i in range(8):
            g.face((v(i),v(i+1),(x,y,z+h*(.72+k*.16))),c)

# Hand-built faceted peaks with irregular snow lines and several levels of mist.
for j,(depth,height,c) in enumerate([(97,42,'AFCEED'),(66,26,'8DAECA'),(44,15,'5F889E'),(33,8,'437C89')]):
    for n in range(-8,9):
        x=n*13+rng.uniform(-4,4)
        h=height*rng.uniform(.54,1.27)
        y=depth+rng.uniform(-4,4)
        radii=[rng.uniform(14,20) for i in range(12)]
        top=(x+2,y,h)
        def v(i):return (x+radii[i%12]*cos(i*tau/12),y+radii[i%12]*sin(i*tau/12),-5)
        def snow(i):return Vector(v(i)).lerp(Vector(top),.79-(i%3)*.055)
        for i in range(12):
            g.face([v(i),v(i+1),snow(i+1),snow(i)],c)
            g.face([snow(i),snow(i+1),top],'FFF3E7' if j<2 else c)
for j in range(23):
    p=Vector((rng.uniform(-66,66),rng.uniform(28,49),rng.uniform(11,28)))
    for k in range(5):ball(p+Vector((2.67*(k-2),0,.52*(2-abs(k-2)))),3.8,1.6,1.7-.39*abs(k-2),'FFFAE7',9)
# A lake, reflected light, little islands and near banks.
box((0,10,-.7),(236,102,.92),'55CBD4')
for j in range(270):
    box((rng.uniform(-60,60),rng.uniform(-32,36),-.23),(rng.uniform(.28,3),.14,.008),rng.choice(('C4FFF1','77E6E1','61ACCC')))
for k in range(-12,13):
    x=k*4.
    y=21+rng.uniform(-1,4)
    z=rng.uniform(1,4)
    ball((x,y,-1),6,6,z,'A9D95D')
    for _ in range(4):pine(x+rng.uniform(-3,3),y+rng.uniform(-2,2),z-1.5,rng.uniform(1.5,4))
for k in [-1,1]:
    for j in range(7):
        x=k*(15+j*3)
        ball((x,1,-.7),6,12,4.2,'89BC59')
        for n in range(6):pine(x+rng.uniform(-1,1),rng.uniform(-8,7),2,rng.uniform(1,4.5))
for i in range(14):
    x=-21+i*3.1;y=rng.uniform(11,13)
    ball((x,y,-.46),3.5,3,1.35,'BDD960')
    h=rng.uniform(1.3,2.7) if i!=7 else 6
    box((x,y,.62+h*.5),(2.35,2.35,h),'F9E2B1')
    roof=rng.choice(('FA673E','CB3430','BE512A','42869D'))
    for j in [-1,1]:
        box((x+j*.69,y,.95+h),(1.88,2.9,.16),roof,Matrix.Rotation(j*.68,3,'Y'))
    for k in range(3):
        box((x+(k-1)*.69,y-1.21,h+.04),(.38,.08,.47),'163555')
    box((x,y-1.22,.91),(.43,.11,.91),'993A27')
    for side in [-1,1]:
        box((x+side*.75,y-1.22,1.19),(.4,.12,.4),'22596B')
    if i==7:
        ball((x,y-1.24,h-1.17),.64,.09,.64,'FDF7ED',28)
        for angle in (1.3,-.4):
            box((x+.19*sin(angle),y-1.34,h-1.17+.19*cos(angle)),(.068,.065,.52),'251732',Matrix.Rotation(angle,3,'Y'))
    pine(x+1.3,y+.7,.5,rng.uniform(1.6,4))
# Timber bridge and pier shadows.
for x in range(-17,18,3):
    for y in [-.7,.7]:
        box((x,y,1.5),(.47,.35,3.8),'935539')
        for s in [-1,1]:box((x+s*.64,y,2.3),(.24,.22,2.32),'B77344',Matrix.Rotation(s*.77,3,'Y'))
    box((x,.4,-.22),(1.5,2.,.02),'44859D')
for y in [-.78,0,.78]:box((0,y,3.19),(51,.29,.4),'693D32')
for i in range(160):box(((i-80)*.33,0,3.43),(.24,2.05,.12),'C39370')
for y in [-.56,.56]:box((0,y,3.56),(47,.11,.11),'536579')
g.save('Valley')
def key(o,f,p):
    o.location=p;o.keyframe_insert('location',frame=f)
# A local train with a lit cabin and cream waist stripe.
for j in range(5):
    x=-5.12*j
    for z,h,c in [(4.06,.79,'CD2D20'),(4.88,.92,'FFF1C5'),(5.42,.22,'31405A')]:
        box((x,0,z),(4.95,1.67,h),c)
    for side in [-1,1]:
        for i in range(5):box((x-1.91+.95*i,side*.85,4.9),(.76,.08,.63),'28506D')
        box((x,.85*side,4.19),(4.7,.04,.06),'FFE190')
        for i in [-1,1]:
            box((x+i*1.65,side*.86,4.38),(.06,.04,1.064),'7A2825')
            box((x+i*1.18,side*.86,4.4),(.15,.05,.043),'F5EFCB')
            ball((x+i*1.62,.76*side,3.86),.33,.11,.33,'293045',8)
    box((x+2.49,0,4.89),(.08,1.4,.61),'232C4B')
    box((x+2.52,0,4.37),(.08,.68,.22),'FFEFC4')
train=g.save('Alpine Express')
for f in (1,224):key(train,f,(-14+f*.203,0,0))
def balloon(name,base,size,c1,c2):
    profile=[(.46,.42),(.73,.79),(1.58,1.41),(2.21,1.62),(2.8,1.57),(3.35,1.3),(3.79,.86),(4.02,.32),(4.03,0.)]
    for i in range(64):
        def v(k,j):
            z,r=profile[j]
            r*=1.-.031*(k%4==0)
            return (r*cos(k*tau/64),r*sin(k*tau/64),z)
        for j in range(len(profile)-1):
            g.face((v(i,j),v(i+1,j),v(i+1,j+1),v(i,j+1)),('FFCA54' if j==0 else c1 if (i//4)%2 else c2))
    box((0,0,-.12),(.65,.62,.46),'A5582B')
    box((0,0,.11),(.71,.69,.09),'533426')
    for s in [-1,1]:
        for t in [-1,1]:box((.31*s,.31*t,.32),(.025,.025,.49),'41232E')
    for j in (-1,1):
        ball((.132*j,0,.17),.094,.12,.145,'1D516C')
        ball((.132*j,0,.284),.089,.1,.092,'ECA762')
        ball((.132*j,0,.322),.094,.113,.06,'552230')
    obj=g.save(name);obj.scale=(size,)*3
    for f in range(0,241,16):
        key(obj,f,Vector(base)+Vector((.071*f,0,.33*size*sin(f*.047+base[0]))))
balloon('Post',(-8.8,1,8.8),1.55,'FF482D','FFF2BD')
balloon('Companion',(1,9,10.6),1.14,'FFB323','227D8C')
balloon('Dawn',(-20,13,11.9),1.18,'B83661','FFF3E7')
balloon('Across the lake',(-12,22,8.8),.78,'ED4716','F5C355')

camera=bpy.data.cameras.new('Cine')
cam=bpy.data.objects.new('Cine',camera)
sc.collection.objects.link(cam)
sc.camera=cam
for f,p,t,lens in [
    (1,(-16,-31,12),(-4,0,8.6),40),(56,(-6,-28,11),(-3,0,9),42),
    (57,(1,-13,6.5),(-7,0,4),38),(112,(12,-11,6),(5,0,4.8),42),
    (113,(-10,-6,10),(0,1,11.8),34),(168,(-6,-9,13),(3,1,11.8),33),
    (169,(25,-13,13),(8,4,9),32),(224,(15,-25,17),(2,3,8.5),35)]:
    key(cam,f,p)
    cam.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler()
    cam.keyframe_insert('rotation_euler',frame=f)
    camera.lens=lens;camera.keyframe_insert('lens',frame=f)
for obj in [*sc.objects,camera]:
    if obj.animation_data:
        for curve in obj.animation_data.action.fcurves:
            for k in curve.keyframe_points:k.interpolation='LINEAR'
sc.frame_set(1)
if '--film' in sys.argv:
    bpy.ops.wm.save_as_mainfile(filepath=str(here/'Alpine.blend'),compress=True)
    bpy.ops.render.render(animation=True)
    for reel in range(2):
        out=bpy.data.images.new('Reel',width=4096,height=4096,alpha=False)
        pixels=np.zeros((4096,4096,4),dtype=np.float32)
        shot=np.zeros((288,512,4),dtype=np.float32)
        for j in range(112):
            img=bpy.data.images.load(str(frames/('shot%04d.png'%(1+j+112*reel))))
            img.pixels.foreach_get(shot.reshape(-1))
            y=4096-288*(j//8+1);x=(j%8)*512
            pixels[y:y+288,x:x+512]=shot
            bpy.data.images.remove(img)
        out.pixels.foreach_set(pixels.reshape(-1))
        out.filepath_raw=str(here/('Alpine%d.png'%reel))
        out.file_format='PNG';out.save()
        bpy.data.images.remove(out)
        del pixels
        print('TD_ALPINE reel',reel,flush=True)
else:
    for f in [25,82,141,193]:
        sc.frame_set(f);sc.render.filepath=str(frames/('test%d.png'%f))
        bpy.ops.render.render(write_still=True)
