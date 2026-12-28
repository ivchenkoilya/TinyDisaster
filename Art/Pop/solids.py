"""Collision proxies from the original full-resolution geometry, before Nanite.
No level or source .blend files are modified. Run in background Blender 4.0.
"""
import bpy,bmesh
from pathlib import Path
if not bpy.app.background:raise RuntimeError('Run in background')
here=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
def layer(src,name,accept):
    with bpy.data.libraries.load(str(here.parent/src)) as (a,b):
        assert name in a.objects,(name,a.objects)
        b.objects=[name]
    obj=b.objects[0]
    bpy.context.collection.objects.link(obj)
    bm=bmesh.new()
    bm.from_mesh(obj.data)
    labels=[m.name.split('.')[0] for m in obj.data.materials]
    print('SOURCE',name,len(bm.faces),labels)
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if not accept(labels[f.material_index])],context='FACES')
    assert len(bm.faces)>10
    used={labels[f.material_index] for f in bm.faces}
    print('KEEP',name,len(bm.faces),sorted(used))
    assert 'Curtain' not in used and 'Sheer' not in used
    for f in bm.faces:f.material_index=0
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.materials.clear()
    obj.data.materials.append(invisible)
    return obj

def save(name,objects):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active=objects[0]
    for obj in objects:obj.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(here/(name+'.fbx')),use_selection=True,object_types={'MESH'},
                             axis_forward='-Y',axis_up='Z',bake_anim=False,mesh_smooth_type='FACE',
                             apply_unit_scale=True,use_triangles=True,add_leaf_bones=False)

invisible=bpy.data.materials.new('Structure')
# Voile is a separate, always visual-only layer. Remove *all* gathered
# cloth including the hems of both windows and their trailing leaf tips.
shell=layer('Wide/Wide.blend','LivingShell',lambda k:k not in {'Curtain','Sheer','Leaf','Moss'})
save('SM_Structure',[shell])
# Small bindings, eyeglass frames and stationery can fall below Nanite
# fallback error thresholds. LivedIn also has no collision on the original map.
decor=layer('Decor/LivedIn.blend','LivedIn',lambda k:k in {'Binder','BookPrint','Pages','Spectacles','Stationery'})
study=layer('Wide/Wide.blend','Study',lambda k:k in {'Binder','BookPrint','Pages','Spectacles','Stationery'})
save('SM_DeskProps',[decor,study])
