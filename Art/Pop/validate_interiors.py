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
