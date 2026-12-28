"""Orthographic lettering for the control rack. Blender 4.0 --background.
Set TD_TYPE to a directory containing Ubuntu-B.ttf and Ubuntu-M.ttf.
Only the printed enamel is exported. The font binaries are not embedded.
"""
import bpy,os
from pathlib import Path
from math import sin,cos,pi
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
here=Path(__file__).resolve().parent
default=Path.home()/'.cache/codex-runtimes/codex-primary-runtime/dependencies/native/poppler/Library/share/fonts'
fonts=Path(os.environ.get('TD_TYPE',default))
bold,medium=[bpy.data.fonts.load(str(fonts/('Ubuntu-'+n+'.ttf'))) for n in ['B','M']]
sc=bpy.context.scene
sc.render.engine='CYCLES'
sc.cycles.samples=7
sc.cycles.max_bounces=0
sc.cycles.use_denoising=False
sc.render.threads_mode='FIXED'
sc.render.threads=5
sc.render.resolution_x=sc.render.resolution_y=2048
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG'
sc.render.image_settings.color_mode='RGB'
sc.view_settings.view_transform='Standard'
sc.world=bpy.data.worlds.new('Backdrop')
sc.world.color=(.008,.015,.032)
cam=bpy.data.cameras.new('Print')
camera=bpy.data.objects.new('Print',cam)
sc.collection.objects.link(camera)
sc.camera=camera
camera.location=(0,140,10)
cam.type='ORTHO'
cam.ortho_scale=448
ink={}
for name,rgb in {'N':'17233A','A':'FA8053','F':'FFF3D7','P':'D0DEF0','B':'96BEEE','K':'091325','D':'375070','Q':'253757'}.items():
    m=bpy.data.materials.new(name);m.use_nodes=True
    e=m.node_tree.nodes.new('ShaderNodeEmission')
    e.inputs[0].default_value=(*[(v/255.)**2.2 for v in bytes.fromhex(rgb)],1)
    m.node_tree.links.new(e.outputs[0],m.node_tree.nodes.get('Material Output').inputs[0])
    ink[name]=m
def poly(c,z,pts):
    m=bpy.data.meshes.new(c)
    m.from_pydata([(x,y,z) for x,y in pts],[],[tuple(range(len(pts)))])
    m.materials.append(ink[c])
    sc.collection.objects.link(bpy.data.objects.new(c,m))
def rect(c,z,x,y,w,h,r=0):
    r=min(w*.49,h*.49,r)
    pts=[]
    for i,(a,b) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)]):
        for j in range(7 if r else 1):
            t=(i+j/6.)*pi/2
            pts.append((x+a*(w/2-r)+r*cos(t),y+b*(h/2-r)+r*sin(t)))
    poly(c,z,pts)
def note(text,x,y,w,h,c='F',font=bold):
    t=bpy.data.curves.new('Typeface','FONT')
    t.font=font;t.body=text;t.align_x='CENTER';t.align_y='CENTER';t.size=h
    t.resolution_u=9
    obj=bpy.data.objects.new(text,t)
    sc.collection.objects.link(obj)
    t.materials.append(ink[c])
    bpy.context.view_layer.update()
    xs,ys,ds=zip(*obj.bound_box)
    k=min(w/(max(xs)-min(xs)),h/(max(ys)-min(ys)))
    obj.location=(x-k*(max(xs)+min(xs))/2,y-k*(max(ys)+min(ys))/2,4.)
    obj.scale=(k,k,k)
    print('Plated',text,x,y,round(k*(max(xs)-min(xs)),2),round(k*(max(ys)-min(ys)),2))
# 440 x 262 in the scene, centred at 232. The second UV island
# supplies the delivery slot sign on the shelf below.
rect('N',1,0,232,448,272)
rect('A',1.5,0,357,434,5)
rect('D',1.5,0,312,397,.87)
note('Как собрать преобразователь',0,339,363,21)
for i,s in enumerate(['Батарейка','Микрочип','Шестерня']):
    x=138*(i-1)
    rect('P',1.5,x,234,129,155,5)
    rect('K',2,x,249,121,111,4)
    rect('N',2.2,x,249,117,107,3)
    for j in range(-4,5):
        rect('Q',2.3,x+j*12,249,.56,97)
        rect('Q',2.4,x,249+j*11,111,.56)
    for dx in [-1,1]:
        for dy in [-1,1]:
            x1=x+dx*50;y1=249+dy*43
            rect('B',2.5,x1-dx*4,y1,9,1)
            rect('B',2.6,x1,y1-dy*4,1,9)
    rect('N',1.8,x,164,32,6,2)
    note(s,x,180,108,15,'N')
rect('A',1.5,-181,128,31,29,6)
poly('N',2,[(-192,128),(-182,138),(-182,132),(-171,132),(-171,124),(-182,124),(-182,118)])
note('Найдите детали в комнате и бросьте',17,138,321,14,'F',medium)
note('их в приёмный лоток слева',17,117,321,14,'F',medium)
rect('N',1,0,0,224,79,2)
rect('A',1.6,0,29,180,2)
note('Приём деталей',0,9,169,18)
note('Бросьте в лоток сверху',0,-17,179,12,'B',medium)
sc.render.filepath=str(here/'Enamel.png')
bpy.ops.render.render(write_still=True)
