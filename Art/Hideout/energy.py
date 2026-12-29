"""Chapter 02. Build the cell cradle and regulator in a separate Blender 4.0 process.
One design unit here is one Unreal centimetre, 36 units per real centimetre.
"""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / 'Gear'))
import parts
from parts import *

parts.export_dir = here
parts.tile_scale = 2.4


def drum(material, p, radius, depth, axis=identity, count=24):
    h = depth / 2
    lathe(material, p, [(.02,-h),(.91*radius,-h),(radius,-.81*h),
          (radius,.81*h),(.91*radius,h),(.02,h)], axis, count)


# Salvaged plywood base, insulating feet and the battery sled.
pad('Wood',(0,0,7),(216,98,10),4.5)
pad('Honey',(0,0,8),(217,99,2.4),1.15)
for x in (-68,68):
    for y in (-30,30):
        drum('Tape',(x,y,2),8,4)
pad('Tape',(0,15,16),(209,60,8),3)
for x in (-99,99):
    pad('Tape',(x,15,35),(8,60,45),3)
    pad('Wire',(x*.95,15,42),(2,23,27),.9)
for y in (-6,36):
    pad('Tape',(0,y,22),(198,10,16),3)

# A 50 mm rechargeable cell. Wrapped sleeve, conductive ends, stamped polarity
# and a bent contact spring on the negative terminal.
drum('Cloth',(0,15,44),25.4,172,ry,52)
for x in (-85,85):
    drum('Wire',(x,15,44),24.8,4,ry,40)
    ring('Honey',(x*.972,15,44),25.2,1.15,ry)
drum('Wire',(90,15,44),9,8,ry)
sweep('Wire',[(-94+7*i/56,15+10*sin(i*tau/14),44+10*cos(i*tau/14)) for i in range(57)],1.23)
drum('Gold',(64,15,44),25.65,27,ry,52)
for x in (-65,64):
    pad('Leaf',(x,-10.3,44),(15,1.65,3.5),.64)
pad('Leaf',(64,-10.1,44),(3.5,1.8,15),.64)
for a in (-1,1):
    drum('Tape',(a*38,15,44),25.97,9,ry,44)
    for y in (-13,43):
        pad('Tape',(a*38,y,34),(9,5,22),1.6)
        pad('Wire',(a*38,y,24),(12,6,5),.9)
for i in range(4):
    pad('Leaf',(-20+i*12,-10.1,44),(8,1.8,12),.7)
pad('Leaf',(24,-10.1,44),(3,1.6,6),.5)

# Printed copper routes, socketed switching controller and filter capacitors.
pad('Cloth',(0,-30,15),(205,34,5),1.7)
for x in (-96,-54,57,96):
    drum('Wire',(x,-30,18),3.6,2)
    pad('Tape',(x,-30,19),(5,.8,.6),.15,Matrix.Rotation(x*.8,3,'Z'))
for y in (-42,-39,-21,-18):
    sweep('Honey',[(-91,y,17.5),(-11,y,17.5),(0,y*.9-3,17.5),(42,y*.9-3,17.5),(53,y,17.5),(89,y,17.5)],.6,6)
for i in range(8):
    x=-40+i*4.8
    for side in (-1,1):
        sweep('Wire',[(x,-30+side*13,17.8),(x,-30+side*10,17.8),(x,-30+side*8,22),(x,-30+side*6,22)],.8)
pad('Tape',(-23,-30,22),(43,16,7),1.8)
drum('Fold',(-39,-34,25.5),1.25,.42,count=10)
for x in (-81,-64):
    drum('Tape',(x,-31,28),7.5,21)
    for z in (20,38):
        drum('Wire',(x,-31,z),7.4,2)
    for angle in (-.6,.6):
        pad('Tape',(x,-31,39),(9,.59,.6),.22,Matrix.Rotation(angle,3,'Z'))

# Seven-turn enamelled copper choke and three tiny power indicators.
drum('Tape',(22,-30,25.5),10,16)
for z in (19,33):
    drum('Wire',(22,-30,z),13,2)
sweep('Honey',[(22+10.8*cos(i*tau/19),-30+10.8*sin(i*tau/19),20+i*.09) for i in range(134)],.88)
for x in (41,48,55):
    pad('Tape',(x,-40,19.3),(6,5,3.5),.7)
    pad('Lens',(x,-40,21),(4,3,1.5),.6)
for x in (69,83):
    drum('Honey',(x,-30,21),5,8)
for side,material in ((-1,'Tape'),(1,'Oxide')):
    sweep(material,[(side*99,15,54),(side*105,11,61),(side*109,1,62),
          (side*109,-15,52),(side*105,-24,38),(side*91,-26,28),
          (side*83,-30,24)],1.9,10)
g.save('Energy')

# A flat specification insert left with the loose rechargeable cell. It is a
# printed layer on the table, below the character step height.
pad('Leaf',(0,0,.65),(218,148,1.3),.55)
def ink(m, p, d, r, rotation=identity):
    x,y,z=d
    g.add(m,[Vector(p)+rotation@Vector((a*x/2,b*y/2,z/2))
             for a,b in [(-1,-1),(1,-1),(1,1),(-1,1)]],[(0,1,2,3)],False)

ink('Cloth',(0,53,1.45),(218,42,.3),.1)
ink('Gold',(0,28,1.45),(218,6,.3),.1)
ink('Tape',(-4,52,1.68),(69,26,.36),.1)
ink('Tape',(34,52,1.68),(8,12,.36),.1)
for x in (-27,-12,3,18):
    ink('Gold',(x,52,1.94),(11,17,.23),.09)
for i,x in enumerate((-63,63)):
    ink('Leaf',(x,52,1.81),(19,5,.43),.1)
    if i:
        ink('Leaf',(x,52,1.81),(5,19,.43),.1)
for i in range(67):
    ink('Tape',(-95+i*2.85,-62,1.51),(.7+(i*31%7)*.2,12,.39),.1)
for i in range(5):
    ink('Tape',(-65+i*2.2,11+i*1.6,1.51),(7,7,.39),.1)
ink('Tape',(-55,-13,1.51),(8,62,.39),.1)
ink('Tape',(-55,-40,1.51),(27,7,.39),.1)
ink('Tape',(-30,-39,1.51),(8,8,.39),.1)
for z in (14,-13,-40):
    ink('Tape',(0,z,1.51),(33,7,.39),.1)
for x,y in ((13,1),(-13,-26)):
    ink('Tape',(x,y,1.51),(7,28,.39),.1)
for side in (-1,1):
    ink('Tape',(57+side*11,-13,1.51),(8,62,.39),.1,Matrix.Rotation(-side*.35,3,'Z'))
g.save('CellLabel')
