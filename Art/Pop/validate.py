import bpy,bmesh
from pathlib import Path
from mathutils import Vector
if not bpy.app.background:raise RuntimeError('Use --background --factory-startup')
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'Pop'/'Workshop.blend'))
den=bpy.data.objects['SM_Den']
tile=bpy.data.objects['SM_Nap']
assert len(tile.data.polygons)==88**2
assert all(p.normal.z>.63 for p in tile.data.polygons)
for a in [0,1]:
    lo=[];hi=[]
    for v in tile.data.vertices:
        n=v.co[a]*3600
        if n< -179.99:lo.append(v.co.z)
        if n> 179.99:hi.append(v.co.z)
    assert len(lo)==len(hi)==89 and max(abs(x-y)*3600 for x,y in zip(lo,hi))<.001
print('TD_POP_NAP_PASS',len(tile.data.polygons),'quads, matching boundary heights')
for y in [163,203,243,283]:
    for z in [25,40,92,155,185,206]:
        assert not den.ray_cast(Vector((-911,y,z))/3600,Vector((1,0,0)),distance=320/3600)[0]
for y,z in [(74,180),(365,180),(223,275)]:
    assert den.ray_cast(Vector((-911,y,z))/3600,Vector((1,0,0)),distance=320/3600)[0]
print('TD_POP_EXIT_PASS 24 clearance rays and 3 positive wall controls')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(root/'Props'/'Dice.fbx'))
ob=bpy.context.selected_objects[0]
bm=bmesh.new()
bm.from_mesh(ob.data)
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.0000001)
assert all(e.is_manifold and e.is_contiguous for e in bm.edges)
assert len(bm.verts)-len(bm.edges)+len(bm.faces)==2
bound=bm.calc_volume(signed=True)*1.e9
assert 2700<bound<2720,bound
pips={f for f in bm.faces if f.material_index==1}
count=0
while pips:
    count+=1
    nextfaces=[pips.pop()]
    while nextfaces:
        for e in nextfaces.pop().edges:
            for f in e.link_faces:
                if f in pips:pips.remove(f);nextfaces.append(f)
assert count==21,count
print('TD_POP_DIE_PASS',len(bm.faces),'triangles',count,'pips, closed volume',bound)
bm.free()
