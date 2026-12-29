"""Blender 4.0, separate background process. Dimensions in tiny-world units."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parent
sys.path.insert(0, str(root.parent / 'Gear'))
import parts
from parts import *
parts.export_dir = root
parts.tile_scale = 7.0

# A footed, fluted two-handled porcelain ramekin, hollow all the way to its
# depressed bottom. The underside and each rolled rim are visible from below.
lathe('Leaf',(0,0,0),[(1,22),(159,22),(171,19),(177,4),(180,0),(193,0),(199,7),(199,18),
    (210,24),(231,32),(237,43),(269,197),(277,216),(287,221),(289,229),(283,238),
    (264,238),(257,229),(228,65),(216,56),(209,53),(1,53)],n=96)
for i in range(44):
    a=tau*i/44
    sweep('Fold',[(r*cos(a),r*sin(a),z) for r,z in
        [(223,35),(235,49),(251,120),(262,177),(263,201)]],9,9)
for r,z in [(242,59),(271,199),(289,229)]:
    ring('Honey',(0,0,z),r,3.6,n=96)
for s in (-1,1):
    sweep('Leaf',[(s*(254+123*sin(i*pi/28)),105*cos(i*pi/28),186+13*sin(i*pi/28))
                  for i in range(29)],30,n=20)
    sweep('Honey',[(s*(254+123*sin(i*pi/28)),105*cos(i*pi/28),215+13*sin(i*pi/28))
                   for i in range(29)],3.6,n=8)
    for i in (-1,1):
        pad('Fold',(s*257,i*105,182),(74,98,87),31,n=5)
g.save('Ramekin')

# A fruit pudding. Scale about its lower plane as the spoon lifts portions.
lathe('Fold',(0,0,0),[(.2,0),(196,0),(218,9),(238,95),(238,105),
      (227,109),(179,111),(165,114),(82,107),(.2,110)],n=72)
for n in range(17):
    a=n*2.39996
    r=88+119*(n%7)/6
    pos=Vector((r*cos(a),r*sin(a),110))
    b=17+n%4*2
    lathe('Oxide' if n%3 else 'Trim',pos,[(b*sin(pi*i/9)+.5,-b*cos(pi*i/9)*.84) for i in range(10)],n=12)
    ring('Hide',pos+Vector((0,0,b*.8)),b*.27,b*.099,n=10,seg=5)
for n in range(12):
    a=n*2.39996
    pad('Gold',(154*cos(a),154*sin(a),113),(56,19,8),3,Matrix.Rotation(a+pi*.42,3,'Z'))
g.save('Pudding')

# Teaspoon. Two nested ellipsoidal caps joined by the rolled edge, a tapered
# shank and a copper-inlaid rounded handle. Origin at the centre of the scoop.
lathe('Wire',(0,0,0),[(1,1),(30,1),(49,5),(77,15),(99,34),(102,40),(101,43),
    (98,43),(95,37),(76,20),(46,11),(26,7),(1,7)],n=48)
for p in g.v:
    p.y*=.718-.00089*p.x
verts=[]
faces=[]
profile=[(87,35,25,4),(130,46,17,6),(162,58,16,7),(257,67,19,8),
         (328,65,23,10),(388,61,29,11),(458,56,32,12),(505,56,34,12),
         (535,56,26,10),(549,56,12,7),(552,56,1,1)]
for i,(x,h,w,d) in enumerate(profile):
    for j in range(20):
        a=tau*j/20
        verts.append((x,w*cos(a),h+d*sin(a)))
        if i:
            k=(i-1)*20+j
            l=(i-1)*20+(j+1)%20
            faces.append((k,l,l+20,k+20))
g.add('Wire',verts,faces+[(i for i in reversed(range(20))),range(len(verts)-20,len(verts))])
for s in (-1,1):
    sweep('Honey',[(x,s*w*.78,h+d*.56) for x,h,w,d in profile[3:]],2.3,8)
ring('Honey',(488,0,67),13,2.3,n=20)
g.save('Teaspoon')

# Three layers of soft, folded, bound linen. Offset the folds and stitch lines.
for i in range(3):
    pad('Cloth',(0,0,13+i*23),(598,421,26),12,n=5)
for s in (-1,1):
    for i in range(2):
        x=s*(273-23*i)
        pad('Oat',(x,0,72),(13 if i else 6,400,3),1)
        thread('Twine',(x+s*8,-188,73),(x+s*8,188,73),1.6,12.)
    sweep('Cloth',[(-288,s*195,24),(0,s*195,23),(285,s*195,24)],15,10)
    for i in range(2):
        y=s*(205-i*10)
        thread('Reed',(-269,y,68),(269,y,68),1.3,9)
for p in g.v:
    p.z+=.06*p.z*(sin(p.x*.049+p.y*.018)+.62*cos(p.y*.045))
    p.y+=5.*sin(p.x*.025+p.z*.015)
    p.x+=4.*cos(p.y*.018+p.z*.007)
g.save('TeaCloth')
