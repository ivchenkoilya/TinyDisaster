"""Blender 4.0. Rig the static CC0 Bengal and add a short coat and whiskers."""
from pathlib import Path
from math import cos, sin, tau
import bpy, sys, hashlib, json
from mathutils import Vector
import numpy as np

D=Path(__file__).resolve().parent
mcp=None
if 'blender_mcp' in sys.modules:
    import blender_mcp
    for n in ('_addon_update_check_on_startup','_blendermcp_ensure_server_running'):
        timer=getattr(blender_mcp,n,None)
        if timer and bpy.app.timers.is_registered(timer): bpy.app.timers.unregister(timer)
    mcp=blender_mcp.BlenderMCPServer('127.0.0.1')
    assert not mcp.running
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
data=(D/'bengal-cat.glb').read_bytes()
assert hashlib.sha256(data).hexdigest()=='3e6fb95de86381d9e26b18f004f840a1f26a475c5e87afb6736d730db2d52b1e'
end=20+int.from_bytes(data[12:16],'little')
meta=json.loads(data[20:end])
def buffer(i):
    view=meta['bufferViews'][i]
    start=end+8+view.get('byteOffset',0)
    return data[start:start+view['byteLength']]
# UE local coordinates, +X nose, mirrored Y, feet on the floor.
def vec(x,y,z): return Vector((-y,-x,z))
def xyz(p): return -p.y,-p.x,p.z

joints={}
def bone(label,at,parent='CatRoot'):
    joints[label]=(vec(*at),parent)
bone('CatRoot',(0,0,0),None)
bone('Spine',(0,0,641))
bone('Croup',(-319,0,691),'Spine')
bone('Chest',(400,0,670),'Spine')
bone('Neck',(493,0,774),'Chest')
bone('Face',(632,0,964),'Neck')
for s,tag in [(1,'R'),(-1,'L')]:
    bone('Ear'+tag,(619,s*123,1117),'Face')
    bone('Lid'+tag,(780,s*80,1070),'Face')
    bone('Shoulder'+tag,(426,124*s,670),'Chest')
    bone('Elbow'+tag,(364,124*s,389),'Shoulder'+tag)
    bone('Wrist'+tag,(433,115*s,102),'Elbow'+tag)
    bone('Paw'+tag,(471,118*s,54),'Wrist'+tag)
    bone('Hip'+tag,(-319,118*s,691),'Croup')
    bone('Knee'+tag,(-219,116*s,456),'Hip'+tag)
    bone('Hock'+tag,(-432,117*s,244),'Knee'+tag)
    bone('Ankle'+tag,(-384,122*s,82),'Hock'+tag)
    bone('Pad'+tag,(-340,125*s,52),'Ankle'+tag)
tail=[(-400,787),(-495,725),(-531,617),(-563,519),(-605,424),(-686,360),(-775,349),(-828,385)]
for i,(x,z) in enumerate(tail):
    bone('Tail'+str(i),(x,0,z),'Tail'+str(i-1) if i else 'Croup')

def smooth(a,b,t):
    k=min(1.,max(0.,(t-a)/(b-a)))
    return k*k*(3-2*k)
def closest(p,chain):
    best=1e10
    out={}
    for a,b in zip(chain,chain[1:]):
        ab=joints[b][0]-joints[a][0]
        q=p-joints[a][0]
        u=max(0.,min(1.,q.dot(ab)/ab.length_squared))
        error=(q-u*ab).length_squared
        if error<best:
            best=error
            out={a:1-u,b:u}
    return out
def mix(a,b,t):
    if t<=0.:return a
    if t>=1.:return b
    return {k:a.get(k,0.)*(1-t)+b.get(k,0.)*t for k in a.keys()|b.keys()}
def skin(p):
    x,y,z=xyz(p)
    tag='R' if y>0 else 'L'
    y=abs(y)
    w=mix({'Croup':1},{'Spine':1},smooth(-325,10,x))
    w=mix(w,{'Chest':1},smooth(-10,338,x))
    if x< -361:
        t=smooth(-403,-503,x)*smooth(826,735,z)*smooth(86,49,y)
        if x< -490 or (x< -467 and y<50 and z<668):t=1
        if t:w=mix(w,closest(p,['Tail'+str(i) for i in range(8)]),t)
        if t>.55:return w
    if x>306 and z>602:
        w=mix(w,{'Neck':1},smooth(304,579,x)*smooth(602,836,z))
        w=mix(w,{'Face':1},smooth(438,617,x)*smooth(736,935,z))
        w=mix(w,{'Ear'+tag:1},smooth(1090,1195,z)*smooth(56,101,y))
        if x>742 and 991<z<1145:
            eye=smooth(742,778,x)*smooth(56,26,abs(y-80))*smooth(61,27,abs(z-1070))
            w=mix(w,{'Lid'+tag:1},eye)
    if z<734 and (x>160 or x<-99):
        # Fade into the rib cage at the shoulder, not halfway down the forearm.
        front=x>160
        coverage=smooth(734,356,z)*smooth(15,97,y)
        coverage*=smooth(198,341,x) if front else smooth(-98,-230,x)
        if z<357:coverage=1
        elif z<425: coverage=max(coverage,smooth(425,357,z)*smooth(15,69,y))
        if front:
            links=('Shoulder','Elbow','Wrist','Paw')
            h=((451,326),(168,82),(123,44))
        else:
            links=('Hip','Knee','Hock','Ankle','Pad')
            h=((558,375),(308,175),(152,71),(111,46))
        leg={links[0]+tag:1}
        for label,(a,b) in zip(links[1:],h):
            leg=mix(leg,{label+tag:1},smooth(a,b,z))
        w=mix(w,leg,coverage)
    return w

positions=np.frombuffer(buffer(0),np.float32).reshape(-1,3)
verts=[vec(d*900,-u*900,(v-positions[:,1].min())*900) for u,v,d in positions]
normals=[vec(d,-u,v).normalized() for u,v,d in np.frombuffer(buffer(1),np.float32).reshape(-1,3)]
uv=[(float(u),float(1-v)) for u,v in np.frombuffer(buffer(2),np.float32).reshape(-1,2)]
faces=np.frombuffer(buffer(3),np.uint32).reshape(-1,3).tolist()
weights=[skin(p) for p in verts]
# Keep the three authored maps. UE uses the opposite tangent-space green channel.
for index,label in enumerate(['Coat','Mask','N']):
    path=D/('T_Bengal_'+label+'.jpg')
    path.write_bytes(buffer(index+4))
# Thin tapered hair triangles inherit the surface weights, local texture and normals.
# A single skinned draw handles both the coat and the contour strands.
rng=np.random.default_rng(20847)
count=len(faces)
base=np.array(verts)
pts=base[np.asarray(faces)]
area=np.linalg.norm(np.cross(pts[:,1]-pts[:,0],pts[:,2]-pts[:,0]),axis=-1)
def point(p,normal,st,w):
    idx=len(verts)
    verts.append(p);normals.append(normal);uv.append(st);weights.append(w)
    return idx
for index in rng.choice(count,22500,p=area/area.sum()):
    ia,ib,ic=faces[index]
    a,b,c=rng.dirichlet([1.,1.,1.])
    p=verts[ia]*a+verts[ib]*b+verts[ic]*c
    x,y,z=xyz(p)
    if z<104 or (x>732 and z>885): continue
    n=(normals[ia]*a+normals[ib]*b+normals[ic]*c).normalized()
    growth=vec(-.95,0,-.33)
    if z<435: growth=vec(.05,0,-1.)
    elif x>288 and n.y<-.28:growth=vec(-.35,.22*np.sign(y),-.94)
    if z>910: growth=vec(-.68,.29*np.sign(y),.32)
    if x<-430:growth=vec(-.39,0,-.79)
    growth+=Vector(rng.normal(0.,.18,3))
    tangent=(growth-n*growth.dot(n)).normalized()
    side=tangent.cross(n).normalized()
    length=rng.uniform(8.,19.)*(.55 if z>1020 or z<435 else 1.)
    width=rng.uniform(.65,2.2)
    lift=rng.uniform(.24,.61)
    st=np.array(uv[ia])*a+np.array(uv[ib])*b+np.array(uv[ic])*c
    w=skin(p)
    root=p-n*.75
    off=np.array([.00063,0.])
    i=point(root-side*width,n,st-off,w)
    point(root+side*width,n,st+off,w)
    point(p+(tangent+n*lift)*length,n,st+(0.,.0012),w)
    faces.append([i,i+1,i+2])
# Sweep hollow, tapering whiskers out from both cheeks and above the brow.
from mathutils import Matrix
albedo=bpy.data.images.load(str(D/'T_Bengal_Coat.jpg'))
tex=np.empty(albedo.size[0]*albedo.size[1]*4,np.float32)
albedo.pixels.foreach_get(tex)
colors=tex.reshape(albedo.size[1],albedo.size[0],4)
stride=albedo.size[0]
u,v=max(uv[:len(positions)],key=lambda st:min(colors[int(st[1]*stride),int(st[0]*stride),:3]))
def whisker(origin,span,drop,radius):
    n=span.normalized()
    across=n.cross(Vector((0,0,1))).normalized()
    up=n.cross(across)
    for i in range(10):
        t=i/9.
        p=origin+span*t+vec(43*sin(t*2.45),0,-drop*t*t)
        for j in range(5):
            a=tau*j/5
            axis=across*cos(a)+up*sin(a)
            idx=point(p+axis*radius*(1.-t*.94),axis,(u+.00019*cos(a),v+.00045*t),{'Face':1})
            if i and j==4:
                for k in range(5):
                    a=idx-4+k
                    b=idx-4+(k+1)%5
                    faces.extend([[a-5,b-5,b],[a-5,b,a]])
for side in [-1,1]:
    for i in range(7):
        whisker(vec(815-i*2,side*(32+i*3),949+3*i),vec(-39+17*i,side*(237-abs(i-3)*19),(-37+21*i)),60.,1.25)
    for i in range(3):
        whisker(vec(719-i*3,side*(49+i*3),1100+4*i),vec(22,side*(83+i*14),127-10*i),18.,.95)

mesh=bpy.data.meshes.new('SK_Bengal')
mesh.from_pydata(verts,[],faces)
mesh.update()
layer=mesh.uv_layers.new()
for corner in mesh.loops:layer.data[corner.index].uv=uv[corner.vertex_index]
for face in mesh.polygons:face.use_smooth=True
mesh.use_auto_smooth=True
mesh.normals_split_custom_set_from_vertices(normals)
body=bpy.data.objects.new(mesh.name,mesh)
scene.collection.objects.link(body)
mat=bpy.data.materials.new('Bengal')
mat.use_nodes=True
shader=mat.node_tree.nodes.get('Principled BSDF')
image=mat.node_tree.nodes.new('ShaderNodeTexImage')
image.image=albedo
mat.node_tree.links.new(image.outputs[0],shader.inputs['Base Color'])
shader.inputs['Roughness'].default_value=.65
body.data.materials.append(mat)
arm=bpy.data.armatures.new('Bengal')
rig=bpy.data.objects.new('Armature',arm)
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
bpy.ops.object.mode_set(mode='EDIT')
for name,(pos,parent) in joints.items():
    bone=arm.edit_bones.new(name)
    bone.head=pos;bone.tail=pos+Vector((0,0,42))
    if parent:bone.parent=arm.edit_bones[parent]
bpy.ops.object.mode_set(mode='OBJECT')
body.parent=rig
body.modifiers.new('Adaptive coat','ARMATURE').object=rig
groups={k:body.vertex_groups.new(name=k) for k in joints}
for i,w in enumerate(weights):
    use=sorted([(v,k) for k,v in w.items() if v>.001],reverse=True)[:4]
    total=sum(v for v,k in use)
    for v,k in use: groups[k].add([i],v/total,'REPLACE')
bpy.context.view_layer.objects.active=body
bpy.ops.object.select_all(action='DESELECT')
body.select_set(True);rig.select_set(True)
bpy.context.view_layer.update()
if mcp:
    result=mcp.execute_command({'type':'get_object_info','params':{'name':body.name}})
    assert result['status']=='success' and result['result']['type']=='MESH' and not mcp.running,result
    print('TD_Bengal_MCP',result['result']['name'])
print('TD_Bengal_geometry',len(verts),'vertices',len(faces),'tris',len(joints),'joints',list(body.dimensions))
bpy.ops.export_scene.fbx(filepath=str(D/'SK_Bengal.fbx'),use_selection=True,object_types={'MESH','ARMATURE'},
    axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',add_leaf_bones=False,bake_anim=False,
    use_armature_deform_only=False,path_mode='STRIP')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(D/'Bengal.blend'),compress=True)
if '--preview' in sys.argv:
    scene.render.engine='CYCLES'
    scene.cycles.samples=6
    scene.cycles.use_denoising=True
    scene.world.use_nodes=True
    scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.72,.78,.85,1)
    scene.world.node_tree.nodes['Background'].inputs[1].default_value=.72
    scene.render.resolution_x=1040;scene.render.resolution_y=800
    bpy.ops.object.camera_add(location=vec(2250,-2800,600))
    cam=bpy.context.object
    cam.data.lens=58
    cam.data.clip_end=10000
    cam.rotation_euler=(vec(0,0,620)-cam.location).to_track_quat('-Z','Y').to_euler()
    scene.camera=cam
    bpy.ops.object.light_add(type='SUN',location=(0,0,1500))
    bpy.context.object.rotation_euler=(.43,-.6,-.59)
    bpy.context.object.data.energy=2.
    bpy.context.object.data.angle=.65
    scene.render.filepath=str(D/'bengal-preview.png')
    bpy.ops.render.render(write_still=True)
