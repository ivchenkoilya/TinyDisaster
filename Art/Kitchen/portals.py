"""Cut matching render and collision openings from the untouched Wide production scene."""
from pathlib import Path
import bpy,bmesh
assert bpy.app.background
here=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
with bpy.data.libraries.load(str(here.parent/'Wide'/'Wide.blend')) as (a,b):
    b.objects=['LivingShell']
shell=b.objects[0]
bpy.context.collection.objects.link(shell)
bm=bmesh.new()
bm.from_mesh(shell.data)
for x in [-1.96,-1.1,.82,1.68,None]:
    faces=[f for f in bm.faces if all(v.co.y<-9.29 for v in f.verts)]
    edges={e for f in faces for e in f.edges}
    verts={v for f in faces for v in f.verts}
    bmesh.ops.bisect_plane(bm,geom=list(verts)+list(edges)+faces,dist=.00001,
        plane_co=(x,0,0) if x else (0,0,2.079),plane_no=(1,0,0) if x else (0,0,1))
def opening(p,entry):
    return -9.77<p.y<-9.29 and .00002<p.z<2.07901 and (-1.96001<p.x<-1.09999 or entry and .81999<p.x<1.68001)
def write(name,entry):
    target=bm.copy()
    labels=[m.name.split('.')[0] for m in shell.data.materials]
    drop=[f for f in target.faces if opening(f.calc_center_median(),entry) or
          not entry and labels[f.material_index] in ('Curtain','Sheer','Leaf','Moss')]
    assert len(drop)>20
    bmesh.ops.delete(target,geom=drop,context='FACES')
    if not entry:
        for f in target.faces:f.material_index=0
    target.to_mesh(shell.data)
    target.free()
    if not entry:
        shell.data.materials.clear()
        shell.data.materials.append(bpy.data.materials.new('Structure'))
    bpy.ops.object.select_all(action='DESELECT')
    shell.name=name
    shell.select_set(True)
    bpy.context.view_layer.objects.active=shell
    bpy.ops.export_scene.fbx(filepath=str(here/(name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Y',axis_up='Z',bake_anim=False,mesh_smooth_type='FACE',apply_unit_scale=True,use_triangles=True,add_leaf_bones=False)
write('SM_OpenPlan',True)
write('SM_Contact',False)
bm.free()
print('KITCHEN_PORTALS_OK')
