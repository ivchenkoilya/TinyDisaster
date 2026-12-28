"""Real measurements converted at 3600 units per metre. Blender 4.0, background."""
from pathlib import Path
import sys
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'Gear'))
import parts
from parts import *
parts.export_dir=here
parts.tile_scale=7.5

# Five swept metal blades rotate around local X, independently of the safety cage.
for i in range(5):
    radial=Matrix.Rotation(tau*i/5,3,'X')
    pts=[]
    for j in range(21):
        t=j/20
        swell=sin(pi*t)**.47
        for k in range(9):
            y=(k/4-1)*swell
            pts.append(radial@Vector((54*y*(1-.55*t)+12*(1-y*y), (80+105*t)*y+172*t*t-95*t,75+t*510-33*y*y)))
    faces=[(j*9+k,j*9+k+1,j*9+k+10,j*9+k+9) for k in range(8) for j in range(20)]
    g.add('Honey',pts,faces)
    g.add('Honey',[v-Vector((6,0,0)) for v in pts],[f[::-1] for f in faces])
    for s in [0,8]:sweep('Honey',[pts[9*j+s] for j in range(21)],4,6)
lathe('Tape',(0,0,0),[(1,-75),(95,-75),(112,-60),(118,55),(98,79),(1,80)],ry)
g.save('Impeller')

lathe('Tape',(0,0,0),[(5,2),(451,2),(482,15),(484,46),(474,77),(393,112),(208,128),(5,128)],n=72)
ring('Honey',(0,0,62),478,6,n=80)
lathe('Tape',(-194,0,120),[(2,-8),(141,-8),(115,40),(76,68),(59,624),(2,633)])
lathe('Wire',(-194,0,720),[(1,-4),(61,-4),(61,30),(44,46),(43,313),(1,322)],n=36)
for i in range(4):
    pad('Oxide' if i==0 else 'Wire',(259,-117+i*78,127),(93,69,54),13)
    for j in range(i):pad('Tape',(242+16*j,-117+i*78,154),(6,23,3),1)
lathe('Tape',(0,0,1050),[(1,-411),(94,-403),(147,-372),(181,-304),(184,-94),(168,-79),(12,-76)],ry)
for i in range(5):ring('Wire',(-286+34*i,0,1050),185,4,ry)
for x,r in [(-118,605),(-82,655),(81,655),(120,605)]:
    ring('Tape',(x,0,1050),r,12,ry,n=88)
for s in (-1,1):
    for i in range(48):
        a=i*tau/48
        sweep('Wire',[(s*x,r*cos(a),1050+r*sin(a)) for r,x in [(112,201),(340,189),(518,163),(609,114),(652,80)]],4.4,6)
    for r,x in [(325,193),(513,163)]:ring('Wire',(s*x,0,1050),r,5,ry,n=72)
for i in range(15):
    a=i*tau/15
    sweep('Tape',[(-90,656*cos(a),1050+656*sin(a)),(90,656*cos(a),1050+656*sin(a))],8,7)
lathe('Tape',(0,0,1050),[(1,181),(132,181),(144,197),(138,215),(117,235),(1,243)],ry)
ring('Honey',(230,0,1050),114,7,ry,n=56)
for i in range(3):pad('Honey',(245,0,1020+30*i),(6,100-i*19,10),3)
sweep('Tape',[(-250,0,61),(-485,0,22),(-655,45,14),(-706,159,14),(-912,214,14),(-1244,193,14),(-1907,150,14),(-2748,246,14),(-3596,142,14)],12,10)
g.save('Circulator')

# Round footstool. Four splayed legs leave a traversable refuge under the seat.
lathe('Wood',(0,0,0),[(1,1230),(575,1230),(617,1240),(633,1267),(633,1331),(610,1364),(1,1364)],n=72)
lathe('Cloth',(0,0,0),[(1,1358),(557,1358),(601,1376),(628,1424),(619,1494),(569,1536),(272,1558),(1,1563)],n=72)
ring('Reed',(0,0,1430),628,8,n=76)
for k in range(4):
    a=(k+.5)*pi/2
    rot=Matrix.Rotation(a,3,'Z')@Matrix.Rotation(-.117,3,'Y')
    origin=(584*cos(a),584*sin(a),0)
    lathe('Wood',origin,[(1,7),(52,7),(55,19),(72,811),(96,1070),(96,1260),(2,1260)],rot,24)
    lathe('Honey',origin,[(1,9),(57,9),(57,122),(1,122)],rot,24)
g.save('Ottoman')

# Clothbound book with rolled spine, headbands and a folded bookmark.
pad('Leaf',(0,0,76),(903,664,120),12)
for z in (9,143):
    pad('Cloth',(0,0,z),(945,712,18),7)
for i in range(8):pad('Oat',(i*1.3,0,21+i*14),(899,667,4),1)
pad('Cloth',(0,-339,76),(942,52,148),22)
for i in (-393,-365,365,393):pad('Honey',(i,-365,76),(9,6,106),2)
contour('Honey',(0,0,154),573,826,14,3,ry)
for i in range(6):pad('Honey',(0,-110+i*34,154),(253-abs(i-2)*46,9,3),1)
pad('Oxide',(410,40,73),(235,49,7),2)
g.save('Atlas')
pad('Oxide',(0,0,217),(1330,1150,415),203,identity,n=5,puff=74)
contour('Oat',(0,0,205),1163,1350,209,8,ry,n=12)
for i in (-1,1):
    for j in (-1,1):pad('Reed',(327*i,275*j,431),(27,27,7),3)
g.save('Pillow')
# +Y in Blender maps to -Y in Unreal. Pivot at the jamb.
pad('Fold',(0,1555,3730),(150,3110,7460),10)
for z in (915,3775,7020):pad('Wood',(77,1550,z),(16,3055,22),5)
for side in [-1,1]:
    lathe('Wire',(0,2780,3636),[(1,-96),(109,-96),(109,96),(1,96)],ry,36)
    sweep('Wire',[(side*91,2780,3636),(side*250,2780,3636),(side*271,2755,3636),(side*271,2340,3636)],32,16)
g.save('DoorLeaf')
pad('Tape',(0,0,3690),(26,3050,7380),4)
g.save('Threshold')

if mcp:
    print('TD_HOUSE_MCP',mcp.execute_command({'type':'get_object_info','params':{'name':'SM_Circulator'}})['status'])
for i,obj in enumerate(objects.values()):
    obj.location.y=i*1.15
objects['Impeller'].location=(0,objects['Circulator'].location.y,1050/3600)
bpy.ops.wm.save_as_mainfile(filepath=str(here/'House.blend'),compress=True)
print('TD_HOUSE_OK',len(objects))
