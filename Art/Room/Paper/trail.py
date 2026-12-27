"""Tiny Disaster paper dressing. Blender 4.0 --background --factory-startup --python trail.py"""
from pathlib import Path
from math import cos, sin, pi, exp, sqrt
import bpy, random, json

bpy.ops.wm.read_factory_settings(use_empty=True)
out=Path(__file__).resolve().parent
palette=json.loads((out.parent/'palette.json').read_text())
mats=['Paper','Ivory','Ink','Velvet']
rng=random.Random(61)
verts=[];faces=[];tags=[]
def add(vs,fs,material,smooth=True):
    offset=len(verts)
    verts.extend(vs)
    for face in fs:
        faces.append(tuple(i+offset for i in face))
        tags.append((mats.index(material),smooth))
def grid(fn,m,n,material,back=None,smooth=True):
    points=[fn(i/m,j/n) for j in range(n+1) for i in range(m+1)]
    quads=[]
    for j in range(n):
        for i in range(m):
            k=j*(m+1)+i
            quads.append((k,k+1,k+m+2,k+m+1))
    add(points,quads,material,smooth)
    if back:add(points,[f[::-1] for f in quads],back,smooth)
def slip(x,y,w,h,a,z):
    def pt(u,v,lift=0):
        i=u/w; j=v/h
        px=u-.5*w+.00042*sin(j*13+i)
        py=v-.5*h+.00017*cos(i*91)*(j**8+(1-j)**8)
        curl=.0105*j**10+.0041*(1-i)**7*(1-j)**4
        curl+=.0019*exp(-((j-.548+.064*i)/.042)**2)
        curl+=.0011*exp(-((j-.349-.134*i)/.053)**2)
        bend=.00023*(1+sin(i*3+j*14))+curl+z+lift
        return x+px*cos(a)-py*sin(a),y+px*sin(a)+py*cos(a),bend
    grid(lambda u,v:pt(u*w,v*h),40,96,'Ivory','Paper')
    def bar(l,b,width,height,mat='Ink'):
        grid(lambda u,v:pt(l+u*width,b+v*height,.000103),max(1,int(400*width)),max(1,int(height*1200)),mat)
    def line(text,l,b,sz,mat='Ink'):
        font=bpy.data.curves.new('Type','FONT')
        font.resolution_u=2
        font.body=text
        font.size=sz
        obj=bpy.data.objects.new('Type',font)
        bpy.context.collection.objects.link(obj)
        bpy.context.view_layer.update()
        me=obj.to_mesh()
        vs=[pt(l+v.co.x,b+v.co.y,.000135) for v in me.vertices]
        add(vs,[tuple(p.vertices) for p in me.polygons],mat)
        obj.to_mesh_clear()
        bpy.data.objects.remove(obj,do_unlink=True)
        bpy.data.curves.remove(font)
    line('ORBIT',.013,.129,.014,'Velvet')
    line('DIY  /  COMPONENTS',.009,.122,.00355)
    for y0 in [.117,.061,.042]:bar(.004,y0,.05,.00031)
    for i,(name,price) in enumerate([('AA  1.5V   4 PCS','3.40'),('LED  3 MM','0.85'),('WIRE   2 M','1.59'),
                              ('TAPE  CLEAR','1.30'),('IC   8 PIN','0.80'),('FUSE  5 A','0.51')]):
        line(name,.005,.109-i*.0085,.00365)
        line(price,.044,.109-i*.0085,.00365)
    line('TOTAL',.005,.051,.0058)
    line('8.45',.041,.051,.0058)
    x0=.008
    while x0<.05:
        width=rng.choice([.00034,.00064,.00086,.00038])
        bar(x0,.021,width,.014)
        x0+=width+rng.uniform(.0003,.00078)
    line('0  91824    07551  01',.013,.016,.0036)
    line('KEEP YOUR RECEIPT',.013,.008,.0032,'Velvet')
def wad(x,y,r,angle):
    # A partly opened paper ball. Broad fold lines and curled lips around a
    # compressed central sheet. Give the underside a flat contact patch.
    start=len(verts)
    for layer in range(2):
        def point(u,v):
            a=angle+u*2*pi*1.12+layer*1.57+.11*sin(5*v+4*u)
            b=(v-.5)*pi*(.81+.10*layer)+.23*sin(7*u+2*layer)*((v-.5)*2)**4
            q=.90+.13*abs(sin(11*u-4*v+angle))-.11*abs(cos(9*v+5*u))
            q+=.12*sin(a*3+b*2)+.08*(2*u-1)+.05*abs(sin(18*u+10*v))
            q+=.145*exp(-((v-.38-.22*sin(a+angle))/.053)**2)
            q-=.163*exp(-((v-.68+.115*cos(3*a))/.048)**2)
            rad=r*q*(1-.25*layer)
            px=1.22*rad*cos(a)*cos(b)
            py=.80*rad*sin(a)*cos(b)
            h=.57*rad*sin(b)+px*.076-py*.11+.12*r*(u**8)*sin(3*v+angle)
            return x+px,y+py,h
        grid(point,27,15,'Ivory','Paper',False)
    verts[start:]=[(xx,yy,max(.00004,zz+.393*r)) for xx,yy,zz in verts[start:]]
slip(-1.175,-.99,.058,.148,-.46,.000123)
wad(-.630,-.912,.017,1.48)
wad(-.607,-.930,.0094,4.02)
me=bpy.data.meshes.new('PaperTrail')
me.from_pydata(verts,[],faces)
me.update()
for m in mats:
    mat=bpy.data.materials.new(m)
    mat.diffuse_color=(*palette[m]['linear'],1)
    mat.roughness=palette[m]['roughness']
    me.materials.append(mat)
uv=me.uv_layers.new(name='Metres')
for f,(m,s) in zip(me.polygons,tags):
    f.material_index=m; f.use_smooth=s
    axis=max(range(3),key=lambda k:abs(f.normal[k]))
    for i in f.loop_indices:
        p=verts[me.loops[i].vertex_index]
        uv.data[i].uv=(p[(axis+1)%3],p[(axis+2)%3])
ob=bpy.data.objects.new('PaperTrail',me)
bpy.context.collection.objects.link(ob)
bpy.context.view_layer.update()
print('PaperTrail',len(verts),len(faces),list(ob.dimensions))
bpy.ops.export_scene.fbx(filepath=str(out/'PaperTrail.fbx'),object_types={'MESH'},
        bake_anim=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
        mesh_smooth_type='FACE',use_triangles=True,add_leaf_bones=False)
