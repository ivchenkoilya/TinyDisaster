"""Blender 4.0 --background --factory-startup --python Art/KitchenGear/field.py
Real metre exports. All design lengths are UU, 36 UU per real centimetre.
"""
from pathlib import Path
import sys
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'Gear'))
import parts
from parts import *
parts.export_dir=root

def sponge():
    # Two skin layers, a ribbed scouring pad, and bands of stitched webbing.
    pad('Gold',(0,0,-13),(134,96,20),8,n=6,puff=1.45)
    pad('Cloth',(0,0,-2.4),(134,95,4.7),2,n=4,puff=.6)
    for x in (-42,42):
        for j in range(-2,3):
            contour('Trim',(x+j*1.63,0,-11.6),96.8,23.6,6,.96)
        thread('Twine',(x+2.6,-43,1.15),(x+2.6,43,1.15),.23,2.)
        for d in (-1,1):
            contour('Honey',(x,d*35,2),13,9,2.2,1.15,ry)
            pad('Hide',(x,d*31,2.2),(7.8,12,2.1),.82)
            ring('Honey',(x,d*31,3.21),1.2,.46,n=14)
    for d in (-1,1):
        # Lobed pores; the rough dark core is set into the lip.
        for j in range(16):
            r=1.2+.58*sin(5.79*j)
            x=-56+j*7.63
            if abs(abs(x)-42)<6: continue
            y=d*(48.03+.22*(1-(x/67)**2))
            z=-12+2.8*sin(j*2.5)
            ring('Gold',(x,y,z),r,.45,rx,n=9,seg=5)
            pad('Hide',(x,y,z),(1.64*r,.5,1.8*r),.24,n=2)
        sweep('Twine',[(-45,d*33,3),(-39,d*36,9),(-30,d*39,14),(-18,d*39,12),(1,d*39,10),
                       (18,d*39,12),(30,d*39,14),(39,d*36,9),(45,d*33,3)],1.65)
        for i in range(5): pad('Trim',(d*(30+i*6),0,.3),(2.86,46,1),.48)
    g.save('Sponge')

def skiff():
    # Recycled cap with a rolled sealing lip, three internal thread starts,
    # scalloped grip around the outside and a bow eye lashed to the deck.
    profile=[(.02,-6),(47,-6),(50,-5.6),(52,-4.4),(53,-1),(53,20),
             (53.3,20.8),(53.1,22.1),(52.5,22.8),(50.4,22.8),(49.85,22),
             (49.8,3),(49.3,1.5),(48.4,.4),(46,0),(.02,0)]
    lathe('Oxide',(0,0,0),profile,n=72)
    for j in range(56):
        a=j*tau/56
        pad('Oxide',(53.16*cos(a),53.16*sin(a),10.3),(2,2.1,18.6),.95,Matrix.Rotation(a,3,'Z'),n=2)
    ring('Leaf',(0,0,22.6),51.7,1,n=72)
    ring('Oxide',(0,0,1),41.7,1.08,n=64)
    for j in range(3):
        path=[]
        for i in range(48):
            a=tau*(i/66+j/3)
            path.append((48.9*cos(a),48.9*sin(a),4.3+i*.288))
        sweep('Oxide',path,1.17)
    for d in (-1,1):
        pad('Wood',(d*32,0,2.5),(11,55,5),2.3)
        for s in (-1,1):
            ring('Honey',(d*32,s*22,5),1.7,.79,n=12)
            pad('Trim',(d*51,14*s,17),(5.2,5,8),1)
            sweep('Twine',[(d*53,14*s,19),(d*55,14*s,25),(d*59,13*s,26),
                (d*63,10*s,25),(d*68,1*s,19),(d*66,0,18)],1.45)
        ring('Honey',(d*67,0,14),5.7,1.28,rx,n=20)
    g.save('Skiff')

def paddle():
    # Whittled wooden shaft. Grip points along local Z at 0 and -52.
    lathe('Wood',(0,0,0),[(.05,-157),(.96,-157),(2.54,-119),(2.68,-109),
        (2.24,-83),(2.35,-28),(2.61,-9),(2.62,6),(1.95,7),(.05,7)],n=20)
    for z in (0,-52):
        lathe('Trim',(0,0,z),[(2.24,-7),(3,-7),(3.34,-6),(3.34,6),(3,7),(2.24,7)],n=20)
        for i in (-1,1): ring('Gold',(0,0,z+i*7),2.88,.64,n=22)
    # Convex blade cut from a spoon. The sides curl under the lip.
    shell=[(-110,3),(-122,8),(-135,14),(-146,16),(-160,16),(-169,14),(-174,11),(-177,6),(-178,1)]
    v=[]; f=[]
    for j,(z,w) in enumerate(shell):
        for i in range(16):
            a=tau*i/16
            v.append((1.45*cos(a)+3.2*sin(a)**2*w/16,w*sin(a),z))
            if j:
                k=(j-1)*16+i; l=(j-1)*16+(i+1)%16
                f.append((k,k+16,l+16,l))
    f.extend([list(range(16)),list(reversed(range(len(v)-16,len(v))))])
    g.add('Wood',v,f)
    for s in (-1,1):
        sweep('Gold',[(3*w/16,s*w,z) for z,w in shell],1.17)
        sweep('Honey',[(1.3,s*w*.27,z) for z,w in shell[:-2]],.57)
    for z in range(-122,-111,2): ring('Reed',(0,0,z),3.2,1,n=20)
    g.save('Paddle')

def vest():
    # Quilted foil insulation and popper closure. Pivot at the sternum.
    for d in (-1,1):
        for j in range(5):
            pad('Wire',(13.8+d*.25+.7*cos(j),d*10.35,-16+j*8),(7,20.3,8.25),
                3.,Matrix.Rotation(-d*.3,3,'Z'),n=4,puff=.44)
        sweep('Oxide',[(17,d*1.56,-19),(18,d*1.56,19),(15,d*8,21),(10,d*14,24),
            (0,d*15,25),(-10,d*15,23),(-15,d*14,17),(-18,d*15,-14)],2.68)
        sweep('Wire',[(12,d*16,19),(5,d*17,21),(-5,d*17,21),(-15,d*17,18)],2.5)
        for z in (9,-14):
            sweep('Trim',[(17,d*5,z),(15,d*13,z),(9,d*20,z),(0,d*21,z),
                          (-15,d*19,z),(-22,d*9,z),(-22,0,z)],1.85)
        thread('Oat',(19,d*2.2,-18),(19,d*2.2,18),.29,2.2)
    for z in (-14,9):
        contour('Honey',(19,0,z),10,6,1.22,.83)
        pad('Hide',(19.62,0,z),(1.7,6,4.5),.72)
        ring('Honey',(20.44,0,z),1.1,.42,ry,n=12)
    g.save('Foil')

def winch():
    # Low-profile hand winch with a live cord channel and bent snap hook.
    for d in (-1,1):
        lathe('Trim',(0,0,d*8.1),[(2.2,-1.56),(14.2,-1.56),(15,-1.05),(15,1),(14.3,1.56),(2.2,1.56)])
        ring('Gold',(0,0,d*9.45),12.6,.6)
        for i in range(6):
            a=i*tau/6
            ring('Wire',(9*cos(a),9*sin(a),d*9.76),1.58,.38,n=12)
    lathe('Wire',(0,0,0),[(.08,-11),(3.4,-11),(3.4,11),(.08,11)])
    lathe('Oxide',(0,0,0),[(3,-7),(11,-7),(11,7),(3,7)])
    path=[]
    for i in range(241):
        a=tau*i/30
        path.append((11.27*cos(a),11.27*sin(a),-6.33+12.25*i/240))
    sweep('Oxide',path+[(13,4,5.8),(16,5,5.6),(18,6,5.6),(17,8,5.6),(15,9,5.6),(13.6,7,5.8),(14,5,5.8)],.94)
    contour('Honey',(22.5,6,5.8),9,15,4.,1.38,ry)
    pad('Wire',(22,10.6,5.84),(7.2,3.3,3.3),1.4)
    pad('Honey',(4.8,0,11.62),(14.5,4.16,1.8),.8)
    lathe('Hide',(10.5,0,14.7),[(.2,-2.8),(1.89,-2.8),(2.19,2.64),(1.75,3),(.2,3)],n=16)
    g.save('Winch')

def sling():
    # Leather tumpline, hip pads, metal load loops, quick release buckles.
    for d in (-1,1):
        for i in range(-2,3):
            sweep('Hide',[(-14,d*(13+i*1.25),21),(-7,d*(14+i*1.25),26),(7,d*(14+i*1.25),26),
                          (15,d*(13+i*1.25),19),(19,d*(14+i*1.25),3),(18,d*(15+i*1.25),-14),
                          (11,d*(17+i*1.25),-20),(-12,d*(18+i*1.25),-19),(-17,d*(17+i*1.25),-6),
                          (-17,d*(14+i*1.25),16)],.8,6,True)
        pad('Cloth',(1,d*19,-19),(31,8,13),3.3,puff=.82)
        contour('Honey',(19.5,d*13,8),10,10,2.5,1.14)
        pad('Trim',(20,d*13,9),(2,8,5),1.)
        ring('Wire',(19.9,d*14,-9),5.6,1.14,ry,n=23)
        for z in (-17,-20): thread('Oat',(-7,d*23.6,z),(9,d*23.6,z),.17)
        sweep('Trim',[(0,d*22,-17),(13,d*19,-17),(19,d*9,-17),(19,0,-17)],2.1)
    contour('Honey',(20,0,-17),10,8,1.8,.93)
    pad('Oxide',(20,0,-17),(3,7,5),1)
    g.save('Sling')

sponge()
skiff()
paddle()
vest()
winch()
sling()

for key,xy in {'Sponge':(-87,0),'Skiff':(78,0),'Paddle':(-128,124),
               'Foil':(-56,124),'Winch':(11,124),'Sling':(82,124)}.items():
    ob=objects[key]
    ob.location=(xy[0]/3600,xy[1]/3600,-min(v.co.z for v in ob.data.vertices))
for image in bpy.data.images:
    if image.filepath and image.users:
        image.filepath='//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
bpy.ops.object.select_all(action='DESELECT')
bpy.ops.wm.save_as_mainfile(filepath=str(root/'KitchenGear.blend'),compress=True)
# Product lighting for transparent inventory artwork. Work on temporary transforms
# only, leaving all pivots and the saved editable scene intact.
sc.render.engine = 'CYCLES'
preview = 'preview' in args
sc.cycles.samples = 5 if preview else 22
sc.cycles.use_denoising = True
sc.cycles.max_bounces = 5
sc.cycles.transparent_max_bounces = 2
sc.render.resolution_percentage = 100
sc.render.resolution_x = sc.render.resolution_y = 256 if preview else 512
sc.render.film_transparent = True
sc.render.image_settings.file_format = 'PNG'
sc.render.image_settings.color_mode = 'RGBA'
sc.view_settings.view_transform = 'AgX'
sc.view_settings.look = 'AgX - Medium High Contrast'
sc.view_settings.exposure = .05

cam = bpy.data.cameras.new('Portrait')
cam.type = 'ORTHO'
camera = bpy.data.objects.new('Camera',cam)
sc.collection.objects.link(camera)
sc.camera = camera
def softbox(p,c,power,size,width):
    light = bpy.data.lights.new('Softbox','AREA')
    light.energy = power
    light.shape = 'RECTANGLE'
    light.size = size
    light.size_y = width
    light.color = c
    o = bpy.data.objects.new('Softbox',light)
    sc.collection.objects.link(o)
    o.location = p
    o.rotation_euler = (-Vector(p)).to_track_quat('-Z','Y').to_euler()

softbox((-3,1.1,3.8),(1,.865,.71),240,2.8,2.3)
softbox((2,-1.6,1.2),(.73,.84,1),96,.78,2.63)
softbox((1.2,2.6,3),(1,.87,.68),230,2.4,.5)
softbox((-2.5,-2.2,-.6),(1,.86,.75),34,.65,2.44)
softbox((-.1,-3,3.2),(.86,.93,1),42,1.86,2.8)

def shoot(name,axis,roll=0):
    if 'mesh' in args or len(set(objects)&set(args)) and name not in args: return
    for k,o in objects.items(): o.hide_render = k!=name
    subject = objects[name]
    scale = 2/max(subject.dimensions)
    subject.scale = (scale,)*3
    subject.location = (0,0,0)
    axis = Vector(axis).normalized()
    rot = axis.to_track_quat('Z','Y').to_matrix()@Matrix.Rotation(radians(roll),3,'Z')
    camera.rotation_euler = rot.to_euler()
    bpy.context.view_layer.update()
    pts = [rot.transposed()@(subject.matrix_world@v.co) for v in subject.data.vertices]
    mid = Vector([(max(c)+min(c))/2 for c in zip(*pts)])
    cam.ortho_scale = 1.116*max(max(c)-min(c) for c in list(zip(*pts))[:2])
    camera.location = rot@mid + 6*axis
    render_dir = base.parents[1]/'Saved'/'GearPreview' if preview else root
    render_dir.mkdir(exist_ok=True)
    sc.render.filepath = str(render_dir/('T_'+name+'.png'))
    bpy.ops.render.render(write_still=True)
    print('TD icon',name,flush=True)


shoot('Sponge',(1.1,-1.9,1.22),-4)
shoot('Skiff',(1.18,-1.56,1.43),-4)
shoot('Paddle',(1.14,.4,.46),-36)
shoot('Foil',(1,-.62,.5),5)
shoot('Winch',(1.1,-1.6,1.08),-8)
shoot('Sling',(1.2,-.85,.33),3)

