"""Review static collision corridors against Blender FBX meshes in UE units.
This is a source check. Use -TDKitchenCook for the runtime collision sweeps.
"""
import bpy
from pathlib import Path
from mathutils.bvhtree import BVHTree
from mathutils import Vector
from math import hypot
if not bpy.app.background:
    raise RuntimeError('Use a fresh background Blender process')
bpy.ops.wm.read_factory_settings(use_empty=True)
base = Path(__file__).resolve().parents[1]
world={}
for name in ['Kitchen/SM_Contact','Kitchen/SM_Galley','Kitchen/SM_Appliances','Kitchen/SM_Casework',
        'Kitchen/SM_Pantry','Kitchen/SM_Dining','Wide/Parts/ReadingNook','Wide/Parts/LibraryWall',
        'Wide/Parts/Study','Wide/Parts/Gallery']:
    bpy.ops.import_scene.fbx(filepath=str(base/(name+'.fbx')),use_anim=False)
    mesh=next(o for o in bpy.context.selected_objects if o.type=='MESH')
    def point(v):
        x,y,z = (mesh.matrix_world @ v.co)*3600
        return (y,x,z) if name.endswith('Contact') or 'Wide' in name else (x,-y,z)
    world[name]=BVHTree.FromPolygons([point(v) for v in mesh.data.vertices],
                                     [tuple(f.vertices) for f in mesh.data.polygons])

def sweep(a,b,r,z,h):
    length=hypot(a[0]-b[0],a[1]-b[1])
    fwd=Vector((b[0]-a[0],b[1]-a[1],0)).normalized()
    side=Vector((-fwd.y,fwd.x,0))
    v=[Vector((*p,Z))+fwd*lead+side*offset for p,lead in [(a,-r),(b,r)] for Z in [z,h] for offset in (-r,r)]
    box=BVHTree.FromPolygons(v,[(0,1,3,2),(4,5,7,6),(0,1,5,4),(2,3,7,6),(0,2,6,4),(1,3,7,5)])
    return [k for k,w in world.items() if box.overlap(w)]

visits=[(-32340,0),(-32340,-5508),(-37000,-5508),(-37400,-7230)]
routes={
    'vacuum':([(-5256,7459),(-5256,0)]+visits+[(-48000,-7230)],670,53,379),
    'cat':([(-4770,260),(-10240,0),(-15500,0),(-21600,0),(-26700,0)]+visits+[(-40700,-7370),(-46500,-7320)],328,75,985),
    'owner':([(-30900,3020)]+visits+[(-48920,-7350),(-49550,-8360),(-46400,-8570),(-48920,-7350),
        (-47160,-7750),(-46490,-7690),(-46400,-8570),(-41200,-8620),(-41380,-8360),(-39400,-8430),
        (-41200,-8620),(-41850,-5110),(-41850,-7450),(-44300,-8580),(-43300,-8560),(-48920,-7350),
        (-44300,-8580),(-49550,-8360),(-48920,-7350)],480,110,6200)
}
errors=0
for tag,(path,r,z,h) in routes.items():
    for a,b in zip(path,path[1:]):
        hit=sweep(a,b,r,z,h)
        if hit:
            print('TD_LANE_BLOCKED',tag,a,b,hit)
            errors+=1
    print('TD_LANE',tag,len(path)-1,'legs')
assert errors==0,errors
print('TD_SERVICE_LANES_OK')
