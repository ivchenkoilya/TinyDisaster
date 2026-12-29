"""After Dark · Blender 4.0 --background --factory-startup --python Art/NightGear/night.py"""
from pathlib import Path
import sys
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'Gear'))
import parts
from parts import *
parts.export_dir=root

def searchlight():
    # Aperture follows local +X; the grip pivot is shared with Lamp.
    lathe('Tape',(0,0,0),[(.03,-19),(4.5,-19),(5,-18.6),(5,-14.3),(4.6,-14),
            (4.6,4),(6.4,7),(8,8),(8,14),(7,14),(5,9),(.03,8)],ry)
    lathe('Honey',(0,0,0),[(5,12),(8.4,12),(8.9,12.6),(8.9,19.6),(8.3,20.3),(7.7,20.3),(7.5,20)],ry)
    lathe('Wire',(0,0,0),[(.03,13),(7.6,13),(7.6,19.6),(6.95,19.2),(6.95,15),(.03,15)],ry)
    for i in range(3):
        a=i*tau/3
        p=(16,3.6*sin(a),3.6*cos(a))
        lathe('Tape',p,[(.08,-1),(3,-1),(3,2.6),(2.6,2.6),(1.4,.4),(.08,.2)],ry,n=24)
        lathe('Lens',p,[(.05,.1),(1.66,.1),(1.73,1.3),(1.28,2),(.05,2.35)],ry,n=24)
        ring('Wire',(18.7,*p[1:]),2.76,.24,ry,n=24)
    for i in range(18):
        a=tau*i/18
        pad('Cloth',(-7,-4.61*sin(a),4.61*cos(a)),(11,1,.42),.2,Matrix.Rotation(a,3,'X'),2)
        pad('Trim',(16,-8.82*sin(a),8.82*cos(a)),(4.4,.88,.41),.18,Matrix.Rotation(a,3,'X'),2)
    for x in (8,10,12): ring('Tape',(x,0,0),8.1,.71,ry,n=36)
    for x in (-18,-15,-1,3): ring('Honey',(x,0,0),4.94,.54,ry,n=28)
    pad('Trim',(1,0,5),(5,4,1.8),.75)
    pad('Oxide',(2,0,6),(3,3,.9),.43)
    sweep('Wire',[(-13,-4.4,0),(-13,-5.8,0),(-11,-6.1,0),(-1,-6.1,0),(0,-5,0),(2,-6.4,0)],.47)
    g.save('Searchlight')

def lantern():
    lathe('Cloth',(0,0,0),[(.03,-24),(16,-24),(18,-22),(18,-14),(15,-12),(13,-10),(.03,-10)])
    lathe('Lens',(0,0,0),[(.02,-12),(12,-12),(12,11),(10,13),(.02,13)])
    lathe('Cloth',(0,0,0),[(.04,12),(17,12),(18,13),(17,15),(10,20),(7,22),(.04,22)])
    for i in range(8):
        a=tau*i/8
        sweep('Honey',[(r*cos(a),r*sin(a),z) for r,z in [(13,-13),(14,-10),(14,10),(12,13)]],.73)
    for z in (-10,-4,2,8,12): ring('Honey',(0,0,z),13.8,.51,n=32)
    for z in (-22,-14,13):ring('Gold',(0,0,z),17.93,.77)
    for d in (-1,1):
        ring('Wire',(0,d*14.7,17),2.14,.94,rx,n=18)
    sweep('Wire',[(0,-16,17),(0,-19,19),(0,-17,32),(0,-13,36),(0,13,36),(0,17,32),(0,19,19),(0,16,17)],1.15)
    lathe('Wood',(0,0,36),[(.1,-10),(1.84,-10),(2.27,-9),(2.27,9),(1.84,10),(.1,10)],rx,n=18)
    pad('Trim',(0,-18,-18),(11,3,6),1.4)
    pad('Oxide',(1.7,-19.6,-18),(6,2,4),.8)
    g.save('Lantern')

def beacon():
    lathe('Trim',(0,0,0),[(.01,-4),(19,-4),(21,-2),(21,4),(18,7),(15,9),(.01,9)])
    for z in (-2,3,6):ring('Oxide',(0,0,z),20.6-z*.19,.95)
    for i in range(8):
        a=i*tau/8
        ring('Wire',(15.6*cos(a),15.6*sin(a),8.7),1.16,.48,n=12)
    lathe('Honey',(-8,0,0),[(.04,8),(6,8),(6,12),(2.2,15),(2.2,45),(.04,45)],n=24)
    for z in (15,28,36,44):ring('Trim',(-8,0,z),2.34,.61,n=18)
    lathe('Lens',(-8,0,45),[(.01,-1),(5,-1),(5,5),(4,7),(2,8),(.01,8)],n=24)
    ring('Wire',(-8,0,44),4.94,.8,n=22)
    # Cutout arrow points directly towards the laboratory.
    for mat,w,y in [('Oxide',2.94,0),('Lens',1.11,-2.76),('Lens',1.11,2.76)]:
        sweep(mat,[(-6,y,28),(19,y,28)],w)
        sweep(mat,[(10,y,37),(20,y,28),(10,y,19)],w)
    g.save('Beacon')

def rattle():
    lathe('Gold',(0,0,0),[(.1,-12),(16,-12),(18,-10),(18,10),(15,12),(.1,12)])
    lathe('Trim',(0,0,0),[(.1,12),(16,12),(16,13),(.1,13)])
    for i in range(16):
        a=tau*i/16
        pad('Trim',(18.1*cos(a),18.1*sin(a),0),(.74,3,12),.3,Matrix.Rotation(a,3,'Z'),2)
    for z in (-10,10):ring('Wire',(0,0,z),17.56,1)
    for i in range(5):ring('Wire',(0,0,13.2),3+i*2.6,.61,n=32)
    lathe('Honey',(0,0,0),[(.1,13),(2,13),(2,21),(.1,21)],n=18)
    for d in (-1,1): ring('Honey',(d*4,0,23),4.2,1.31,rx,n=20)
    for d in (-1,1):
        sweep('Trim',[(d*13,0,-11),(d*15,0,-16)],2)
    g.save('Rattle')

def shell():
    # Articulated overlapping brass lames, padded liner, brass rivets.
    for d in (-1,1):
        sweep('Hide',[(18,d*11,14),(8,d*15,25),(-8,d*15,24),(-18,d*13,12),(-19,d*15,-14)],3.54)
        sweep('Trim',[(19,0,-15),(13,d*19,-14),(2,d*24,-14),(-20,d*19,-14),(-24,0,-14)],2.3)
        for i in range(4):
            z=-16+9*i
            pad('Cloth',(17,d*10,z),(7,22,12),3,Matrix.Rotation(-d*.31,3,'Z'),4)
            pad('Honey',(20,d*10,z),(4.4,22,11.1),2,Matrix.Rotation(-d*.31,3,'Z'),4)
            for y in (3,17):
                ring('Wire',(22.2-(y-10)*.33,d*y,z),1.08,.55,ry,n=12)
    sweep('Trim',[(24,0,-21),(24,0,17)],1.26)
    pad('Oxide',(23.4,0,1),(3.4,13,13),1.6,Matrix.Rotation(.785,3,'X'))
    pad('Leaf',(25,0,1),(1,7,7),.44,Matrix.Rotation(.785,3,'X'))
    g.save('Shell')

def felt():
    pad('Trim',(0,0,-2),(29,14,4),2,n=5,puff=.5)
    pad('Cloth',(0,0,.55),(29.3,14.6,4.8),2,n=5,puff=.73)
    for x in (-9,4.2):
        for j in (-1,0,1):
            sweep('Cloth',[(x+j,-6,1),(x+j,-7.3,6),(x+j,-4.8,10),(x+j,4.8,10),(x+j,7.3,6),(x+j,6,1)],.83)
        contour('Honey',(x,-7.7,6),6,5,1,.53,rz)
    for d in (-1,1):
        thread('Oat',(-10,d*7.68,.5),(11,d*7.68,.5),.19,1.5)
    for x in range(-12,13,3):
        pad('Oat',(x,0,-4.1),(1.7,10,.55),.23)
    g.save('Felt')

def battery():
    lathe('Gold',(0,0,0),[(.02,-28),(10,-28),(11,-27),(11,15),(.01,15)],ry)
    lathe('Trim',(0,0,0),[(.02,15),(11,15),(11,26),(10,27),(.02,27)],ry)
    lathe('Wire',(0,0,0),[(.02,27),(9.8,27),(9.8,27.7),(4.4,27.7),(4,30),(.02,30)],ry)
    for x in (-28,14,26): ring('Wire',(x,0,0),10.44,.72,ry,n=36)
    for i in range(4):
        a=tau*i/4
        m=Matrix.Rotation(a,3,'X')
        for size in [(6.8,.8,1.75),(1.75,.8,6.8)]:
            pad('Leaf',m@Vector((20.5,-11.04,0)),size,.29,m)
        pad('Trim',m@Vector((-21,-11,0)),(2,.8,7),.29,m)
        pad('Lens',m@Vector((-3,-11,0)),(17,.76,2.6),.35,m)
    g.save('DryCell')

searchlight()
lantern()
beacon()
rattle()
shell()
felt()
battery()

for j,ob in enumerate(objects.values()):
    ob.location=((j%4)*80/3600,(j//4)*80/3600,-min(v.co.z for v in ob.data.vertices))
for image in bpy.data.images:
    if image.filepath and image.users:
        image.filepath='//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
bpy.ops.object.select_all(action='DESELECT')
bpy.ops.wm.save_as_mainfile(filepath=str(root/'NightGear.blend'),compress=True)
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



shoot('Searchlight',(1.4,-1.66,.98),16)
shoot('Lantern',(1,-1.92,1),-4)
shoot('Beacon',(.8,-2.,1.1),3)
shoot('Rattle',(1.03,-1.7,1.24),8)
shoot('Shell',(1,-.68,.46),-4)
shoot('Felt',(.97,-1.52,1.04),6)
shoot('DryCell',(1.16,-1.84,1.1),15)
