"""Desk, electronics and a true opening into the hall, in an isolated Blender process."""
from pathlib import Path
import sys
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'Gear'))
import parts
from parts import *
parts.export_dir=here
parts.tile_scale=8.5

# External monitor. Front faces -Y after FBX conversion.
pad('Tape',(0,-72,566),(1980,108,1110),31,n=5)
pad('Wire',(0,-20,564),(1960,7,1096),2)
pad('Tape',(0,-11,568),(1956,19,1090),9)
pad('Trim',(0,0,580),(1898,8,1038),3)
pad('Wire',(0,-124,12),(794,418,24),11)
pad('Tape',(0,-125,72),(182,98,138),14)
for i in range(-2,3):
    pad('Wire',(i*22,0,37),(14,3,6),1)
for i in range(24):
    pad('Trim',(-452+i*39,-130,1012),(21,4,94),2)
for i in range(4):
    pad('Wire',(-840+55*i,-8,37),(25,5,11),2)
g.save('Monitor')

# A little wedge on every edge makes the keyboard reachable on foot.
pad('Tape',(0,0,12),(1332,559,24),11)
pad('Wire',(0,0,25),(1314,540,14),6)
pad('Tape',(0,0,33),(1296,524,10),4)
for i in range(4):
    pad('Tape',(-457+24*i,243,38),(18,6,3),1)
for side in (-1,1):
    for j in range(8):
        pad('Trim',(621*side,j*53-190,38),(21,21,4),2)
sweep('Tape',[(610,-247,18),(635,-369,12),(724,-405,9),(786,-546,9),(685,-735,40),(690,-849,47)],9,10)
g.save('Board')
pad('Tape',(0,0,-12),(109,104,24),9,n=4)
pad('Trim',(0,0,-3),(102,97,8),4,n=4)
g.save('Key')

# Small satin ABS remote, recessed control wheel and a separately actuated red key.
pad('Tape',(0,0,34),(192,644,66),30,n=7)
pad('Wire',(0,0,36),(194,646,6),3)
pad('Tape',(0,0,50),(191,642,47),23,n=5)
pad('Trim',(0,0,72),(166,588,8),4)
for i in range(3):
    for j in range(4):
        pad('Wire',((i-1)*49,104+44*j,78),(35,26,12),5)
for i in range(2):
    for j in range(2):
        pad('Wire',((i-.5)*84,-138-50*j,78),(59,22,12),5)
lathe('Tape',(0,-22,75),[(1,0),(73,0),(76,8),(67,14),(41,14),(40,3),(1,4)])
ring('Honey',(0,-22,86),62,3,n=64)
lathe('Wire',(0,-22,77),[(1,1),(32,2),(32,10),(28,13),(1,13)])
pad('Tape',(0,-310,34),(108,30,25),8)
g.save('Remote')
lathe('Oxide',(0,0,0),[(1,0),(27,0),(26,12),(22,17),(1,17)])
ring('Leaf',(0,0,17),13,1.7)
pad('Leaf',(0,-11,17),(3,19,3),1)
g.save('Button')

# Lamp switch, hinge on local Y. Wall is at -X.
pad('Leaf',(19,0,0),(38,317,341),17)
pad('Trim',(40,0,0),(8,196,257),4)
for s in [-1,1]:
    lathe('Wire',(41,127*s,0),[(1,-2),(11,-2),(10,2),(1,4)],ry)
g.save('SwitchFrame')
pad('Fold',(0,0,0),(48,183,245),13)
pad('Tape',(24,0,72),(4,36,7),2)
g.save('Rocker')

# A book facing the reader. Slight variation of the inset paper signatures.
pad('Oat',(0,0,0),(106,526,681),7)
for sx in [-1,1]:
    pad('Oxide',(sx*58,0,0),(11,557,714),4)
pad('Oxide',(0,272,0),(128,40,714),17)
for z in (-298,-278,109,182,263,288):
    pad('Honey',(0,292,z),(111,4,9),2)
for i in range(5):
    pad('Honey',(0,292,12*i+116),(67-abs(2-i)*11,4,5),1)
pad('Cloth',(0,-110,-378),(56,24,102),3)
g.save('Volume')

# Entrance extends away from the playable living room, behind the moving door.
pad('Fold',(-4380,-2830,4190),(8820,140,8500),16)
pad('Fold',(-4380,2830,4190),(8820,140,8500),16)
pad('Oat',(-8860,0,4190),(150,5710,8500),9)
pad('Leaf',(-4380,0,8470),(8910,5700,171),14)
for i in range(9):
    pad('Wood',(-4300,(i-4)*626,-51),(8950,621,102),5)
for s in [-1,1]:
    pad('Leaf',(-4310,s*2742,163),(8990,64,322),9)
    pad('Leaf',(247,s*1547,3710),(773,110,7433),11)
    pad('Fold',(20,s*2160,4200),(70,1150,8420),6)
    pad('Wood',(-8750,s*1310,3400),(90,146,6820),8)
pad('Leaf',(273,0,7475),(734,3152,125),10)
pad('Wood',(-8750,0,6860),(93,2740,145),8)
pad('Wood',(-8748,0,3390),(87,2460,6760),11)
for i in range(3):
    pad('Hide',(-8666,0,1100+i*2180),(88,1990,1749),14)
    pad('Wood',(-8615,0,1100+i*2180),(40,1820,1580),8)
lathe('Honey',(-8610,-951,3422),[(1,0),(107,0),(49,220),(100,244),(1,255)],ry)
sweep('Honey',[(-8380,-951,3422),(-8370,-571,3422)],38,10)
for z in [28,115,275]:
    pad('Cloth',(-3900,0,3+z*.05),(5390-z*2,2440-z*2,13),3)
pad('Oat',(-3900,0,19),(5160,2200,11),4)
pad('Cloth',(-3900,0,26),(5070,2110,8),2)
for x in (-6810,-3250):
    lathe('Honey',(x,0,8300),[(2,0),(401,0),(402,-159),(2,-159)])
    lathe('Lens',(x,0,8110),[(2,0),(357,1),(334,-92),(196,-159),(1,-188)])
    for s in (-1,1):
        pad('Wood',(x,2710*s,4830),(1690,110,2080),12)
        pad('Leaf',(x,2640*s,4830),(1530,50,1930),4)
        for i in range(7):
            h=350+825*(.5+.5*sin(i*.56))
            pad('Cloth' if i%2 else 'Oat',(x+(i-3)*184,2605*s,4100+h/2),(180,25,h),6)
g.save('Hall')

# Split the existing high-detail shell from the original production file. No
# writes to Wide.blend. Static collision stays in place at the level boundary.
with bpy.data.libraries.load(str(here.parent/'Wide'/'Wide.blend')) as (a,b):
    b.objects=['LivingShell']
shell=b.objects[0]
sc.collection.objects.link(shell)
bm=bmesh.new()
bm.from_mesh(shell.data)
bm.verts.ensure_lookup_table()
for normal,point in [((1,0,0),(.82,0,0)),((1,0,0),(1.68,0,0)),((0,0,1),(0,0,2.079))]:
    faces=[f for f in bm.faces if all(v.co.y < -9.29 for v in f.verts)]
    edges={e for f in faces for e in f.edges}
    verts={v for f in faces for v in f.verts}
    bmesh.ops.bisect_plane(bm,geom=list(verts)+list(edges)+faces,dist=.00001,plane_co=point,plane_no=normal)
def opening(p):
    return (-9.77<p.y<-9.29 and .81999<p.x<1.68001 and -.001<p.z<2.07901)
remove=[f for f in bm.faces if opening(f.calc_center_median())]
print('Portal cut',len(remove))
assert len(remove)>20
bmesh.ops.delete(bm,geom=remove,context='FACES')
bm.to_mesh(shell.data)
bm.free()
bpy.ops.object.select_all(action='DESELECT')
shell.name='SM_PortalShell'
shell.select_set(True)
bpy.context.view_layer.objects.active=shell
bpy.ops.export_scene.fbx(filepath=str(here/'SM_PortalShell.fbx'),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',bake_anim=False,mesh_smooth_type='FACE',apply_unit_scale=True,use_triangles=True,add_leaf_bones=False)
print("DEVICES_OK")
