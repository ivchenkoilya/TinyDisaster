"""Check clearances using Blender geometry, separately from UE capsule tests."""
from pathlib import Path
import bpy
from mathutils import Matrix,Vector
if not bpy.app.background:raise RuntimeError('Run in background')
here=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
def load(path):
    bpy.ops.import_scene.fbx(filepath=str(path),use_image_search=False)
    return list(bpy.context.selected_objects)
def trace(obj,p,d):
    hit,v,n,f=obj.ray_cast(obj.matrix_world.inverted()@Vector(p),obj.matrix_world.to_3x3().inverted()@Vector(d))
    return obj.matrix_world@v if hit else None

chair,=load(here.parent/'Room'/'Parts'/'LoungeChair.fbx')
bridge,=load(here.parent/'Kit'/'Access.fbx')
a=Vector((1.019,.474,.418))+Matrix.Rotation(-.56,3,'Z')@Vector((0,.101,0))
b=Vector((1.193,.751,.470))
across=(b-a).normalized().cross(Vector((0,0,1))).normalized()
gaps=[]
for i in range(1,100):
    for j in range(-10,11):
        p=a.lerp(b,i/100)+j*.004*across
        p.z=.78
        seat=trace(chair,p,(0,0,-1))
        top=trace(bridge,p,(0,0,-1))
        assert top is not None,(i,j)
        if seat is not None:gaps.append(1000*(top.z-seat.z))
assert gaps and min(gaps)>4.,min(gaps)
print('TD_BRIDGE_PASS',len(gaps),'chair/bridge sample pairs, gap (mm)',min(gaps))

shell,=load(here/'SM_Structure.fbx')
for offset in [-1.44,-1.10,-.94,.94,1.10,1.44]:
    for z in [.034,.09,.13,.32,.52]:
        p=trace(shell,(offset,1.48,z),(0,1,0))
        assert p is not None and p.y>1.79,(offset,z,p)
        p=trace(shell,(-1.88,offset-5.1,z),(-1,0,0))
        assert p is not None and p.x< -2.19,(offset,z,p)
print('TD_RIGID_PASS 60 clear cross-window rays with positive wall return')
props=load(here/'SM_DeskProps.fbx')
for (x,y),kind in [((1.521,-5.924),'eraser'),((1.691,-5.739),'spectacles')]:
    hits=[]
    for i in range(-18,19):
        for j in range(-18,19):
            for obj in props:
                pt=trace(obj,(x+i*.005,y+j*.005,1.22),(0,0,-1))
                if pt and pt.z>(.819 if kind=="spectacles" else .789):hits.append(pt.z)
    assert hits,(kind,x,y)
    print('TD_STUDY_PASS',kind,len(hits),'support rays, height',max(hits))
for i in range(1,4):
    art,=load(here/('SM_Print%d.fbx'%i))
    assert len(art.data.polygons)==2 and art.data.uv_layers.active
    assert all(abs(t.uv.length)<=1.415 for t in art.data.uv_layers.active.data)
    print('TD_PRINT_PASS',i)

# New physical casework is open from both ends. The two wall-mounted
# signs form a single draw call with independent UV islands.
def ray(o,p,d):return trace(o,Vector(p)/3600,d)
for name in ['Parcel','Folio']:
    ob,=load(here/('SM_'+name+'.fbx'))
    for x in [-298,0,298]:
        for z in [8,95,180,248]:
            assert ray(ob,(x,-340,z),(0,1,0)) is None
        for y in [-242,-120,0,120,242]:
            p=ray(ob,(x,y,2),(0,0,1))
            assert p and 284<p.z*3600<292,(name,x,y,p)
    for side in [-1,1]:
        p=ray(ob,(0,0,114),(side,0,0))
        assert p and 318<abs(p.x*3600)<331,(name,p)
    print('TD_HIDE_PASS',name,'12 through, 15 roof and 2 side rays')
sign,=load(here/'SM_Signs.fbx')
assert len(sign.data.polygons)==4
for loop in sign.data.loops:
    point=(sign.matrix_world@sign.data.vertices[loop.vertex_index].co)*3600.
    uv=sign.data.uv_layers.active.data[loop.index].uv
    x=224-(point.y-418) if point.x>710 else 224+(point.x-585)
    y=84+point.z if point.x>710 else 84+point.z-107
    assert abs(uv.x*448-x)<.01 and abs(uv.y*448-y)<.01
den,=load(here/'SM_Den.fbx')
for y in [280,418,556]:
    for dz in [-36,0,36]:
        for dy in [-36,0,36]:
            eye=(682,y+dy,249+dz)
            a=ray(sign,eye,(1,0,0))
            b=ray(den,eye,(1,0,0))
            assert a and b and b.x>a.x+.3/3600 and abs(a.x*3600-719)<.1,(eye,a,b)
print('TD_ENAMEL_PASS both UV islands intact, 27 unobstructed display samples')
for name,length in [('Hour',342),('Minute',506)]:
    ob,=load(here/('SM_'+name+'.fbx'))
    vertices=[ob.matrix_world@v.co*3600 for v in ob.data.vertices]
    assert abs(max(p.z for p in vertices)-length)<1
    assert abs(max(p.x for p in vertices)+min(p.x for p in vertices))<.1
    assert max(p.y for p in vertices)<-18.
print('TD_DIAL_PASS twelve reference and hand depth')
for i in (0,1):
    reel=bpy.data.images.load(str(here/('Alpine%d.png'%i)))
    assert tuple(reel.size)==(4096,4096)
    import numpy as np
    rgba=np.empty((4096,4096,4),np.float32)
    reel.pixels.foreach_get(rgba.reshape(-1))
    # Blender pixels bottom-to-top. The unused 64 rows are below reel 14.
    tiles=rgba[64:,:,:3].reshape(14,288,8,512,3).transpose(0,2,1,3,4)
    assert np.all(np.std(tiles[:, :, ::12, ::12,:],axis=(2,3,4))>.02)
    assert np.all(np.sum(abs(tiles[:,:-1,::12,::12]-tiles[:,1:,::12,::12]),axis=(2,3,4))>.05)
    del rgba,tiles
    bpy.data.images.remove(reel)
    print('TD_BROADCAST_PASS reel',i,'112 frames')
