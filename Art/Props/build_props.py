"""Blender 4.0: blender -b -t 4 --factory-startup -P build_props.py
Dimensions in millimetres. Export FBX in metres for the UE import pass.
"""
import bpy
import json
from math import pi, sin, cos, radians, sqrt
from mathutils import Matrix, Vector
from pathlib import Path

out=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
materials={}
for name,values in json.loads((out.parent/'Room'/'palette.json').read_text()).items():
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*values['linear'],1.)
    m.roughness=values['roughness']
    if name in ('Brass','Steel'): m.metallic=.85
    materials[name]=m
objects=[]
def finish(m,bev=0):
    ob=bpy.context.object
    ob.data.materials.append(materials[m])
    if bev:
        mod=ob.modifiers.new('Edge','BEVEL')
        mod.width=bev
        mod.segments=3
        mod.limit_method='ANGLE'
        bpy.ops.object.modifier_apply(modifier=mod.name)
    objects.append(ob)
    return ob

def block(m,pos,dim,edge):
    bpy.ops.mesh.primitive_cube_add(location=pos,size=1)
    bpy.context.object.scale=dim
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    return finish(m,edge)

def disk(m,radius,z0,z1,edge=.08,n=48,x=0,y=0,top=None):
    bpy.ops.mesh.primitive_cone_add(vertices=n,radius1=radius,radius2=radius if top is None else top,
        depth=z1-z0,location=(x,y,(z1+z0)*.5))
    return finish(m,edge)

def ring(m,r,z,t=.12,n=36):
    bpy.ops.mesh.primitive_torus_add(major_radius=r, minor_radius=t, major_segments=n,
                                    minor_segments=6, location=(0,0,z))
    return finish(m)

def path(m,pts,width):
    cr=bpy.data.curves.new('wire','CURVE')
    cr.dimensions='3D'
    cr.bevel_depth=width
    cr.bevel_resolution=2
    cr.use_fill_caps=True
    spl=cr.splines.new('POLY')
    spl.points.add(len(pts)-1)
    for p,v in zip(spl.points,pts):p.co=(*v,1)
    return curve_mesh(m,cr)
def curve_mesh(m,cr):
    ob=bpy.data.objects.new('stroke',cr)
    scene.collection.objects.link(ob)
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob
    bpy.ops.object.convert(target='MESH')
    return finish(m)

def typeface(m,text,x,y,z,size,wrap=0,phase=0):
    cr=bpy.data.curves.new('type','FONT')
    cr.body=text
    cr.align_x=cr.align_y='CENTER'
    cr.size=size
    cr.extrude=.013
    cr.resolution_u=3
    cr.offset=.007
    ob=curve_mesh(m,cr)
    for v in ob.data.vertices:
        a,b,c=Vector((x,y,z))+v.co
        if wrap:
            th=b/wrap+phase
            v.co=(-(wrap+c)*sin(th),-(wrap+c)*cos(th),a)
        else:v.co=(a,b,c)

def spin(axis,deg,parts=None):
    mat=Matrix.Rotation(radians(deg),4,axis)
    for ob in objects if parts is None else parts:ob.matrix_world=mat@ob.matrix_world

def export(name):
    bpy.ops.object.select_all(action='DESELECT')
    for ob in objects:ob.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    if len(objects)>1:
        bpy.ops.object.join()
    ob=bpy.context.object
    ob.name=ob.data.name=name
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    me=ob.data
    # Keep each prop's geometric pivot at its bounds centre.
    centre=sum((Vector(a) for a in ob.bound_box),Vector())/8
    for v in me.vertices:v.co=(v.co-centre)/1000.
    me.update()
    while len(me.uv_layers):me.uv_layers.remove(me.uv_layers[0])
    uv=me.uv_layers.new(name='Metres')
    for face in me.polygons:
        axis=max(range(3),key=lambda i:abs(face.normal[i]))
        factor=1 if face.normal[axis]>0 else -1
        for li in face.loop_indices:
            co=me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv=(factor*co[(axis+1)%3],co[(axis+2)%3])
    if bpy.app.version >= (4,1,0):
        bpy.ops.object.shade_smooth_by_angle(angle=radians(45))
    else:
        bpy.ops.object.shade_smooth(use_auto_smooth=True,auto_smooth_angle=radians(45))
    mod=ob.modifiers.new('Highlights','WEIGHTED_NORMAL')
    mod.keep_sharp=True
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.context.view_layer.update()
    me.calc_loop_triangles()
    print('PROP',name,[round(d*1000,3) for d in ob.dimensions],len(me.loop_triangles),flush=True)
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},
        apply_unit_scale=True,axis_forward='-Y',axis_up='Z',bake_anim=False,use_triangles=True,
        mesh_smooth_type='FACE',add_leaf_bones=False)
    objects.clear()

# Jacket, insulating rings, rolled steel contact and raised printed markings.
disk('Steel',7.1,-25.25,23.73,.31,64)
disk('Rubber',7.24,-24.94,11.4,.14,64)
disk('Brass',7.24,11.3,23.50,.19,64)
disk('Steel',7.245,10.9,11.18,.04,64)
disk('Rubber',6.35,23.6,23.88)
disk('Steel',5.85,23.77,24,.08)
disk('Steel',2.72,23.92,25.25,.19)
ring('Steel',5.98,-25.10,.14)
ring('Ink',6.36,-25.08,.11)
for phase in (0,pi):
    for txt,x,y,sz in [('AA',0,1.2,6.7),('LR6  1.5V',0,-2.2,2.1),('+',18,0,6.5),('-',-20,0,6.5)]:
        typeface('Ivory',txt,x,y,.044,sz,7.24,phase)
    typeface('Canvas','ALKALINE',-1,0,.044,2.8,7.24,phase+pi/2)
spin('Y',90)
export('Battery')

# Nested steel wire with a slight preload on the inner tongue.
pts=[(9,-1.83,.18)]
for x,r,s,z in [(-10.8,1.83,-1,.14),(11.5,2.97,1,0),(-10.9,4.02,-1,-.14)]:
    for j in range(25):
        a=j*pi/24
        pts.append((x+s*r*sin(a),s*r*cos(a),z))
pts.append((7,4.02,-.14))
path('Steel',pts,.48)
export('Clip')

disk('Brass',10.89,-.84,.84,.14,80)
for side in (-1,1):
    ring('Brass',10.24,.79*side,.13,72)
    ring('Steel',7.45,.78*side,.11,72)
    disk('Steel',7.3,.72*side-.15,.72*side+.15,.05,64)
    if side>0:
        typeface('Brass','5',0,.45,.89,11)
        typeface('Brass','2026',0,-4.2,.89,1.9)
    else:
        for i in range(8):
            a=i*pi/4
            disk('Brass',.6,-.93,-.86,.02,16,5*sin(a),5*cos(a))
for i in range(68):
    a=2*pi*i/68
    disk('Brass',.17,-.59,.59,0,6,10.82*sin(a),10.82*cos(a))
export('Coin')

disk('Midnight',15,-6.5,6.5,.64,72)
for i in range(72):
    a=2*pi*i/72
    disk('Midnight',.48,-5.98,5.55,0,8,14.98*sin(a),14.98*cos(a))
ring('Midnight',13.33,6.37,.18,64)
ring('Ceramic',14.9,-5.19,.22,64)
for i in range(3):
    path('Ceramic',[(x*.45,2*i-2+sin(x*.32)*.69,6.5) for x in range(-15,16)],.17)
export('BottleCap')

ob=disk('Rust',9,-1.5,1,.53,56)
ring('Rust',7.93,.91,.59,56)
for x in (-1.68,1.68):
    for y in (-1.68,1.68):
        bpy.ops.mesh.primitive_cylinder_add(vertices=20,radius=.94,depth=5,location=(x,y,0))
        tool=bpy.context.object
        bpy.context.view_layer.objects.active=ob
        mod=ob.modifiers.new('Thread','BOOLEAN')
        mod.operation='DIFFERENCE'
        mod.object=tool
        bpy.ops.object.modifier_apply(modifier=mod.name)
        bpy.data.objects.remove(tool,do_unlink=True)
export('Button')

disk('Brass',3.55,-23.3,21.7,.09,6)
disk('Oak',3.53,21.61,30.11,.06,6,top=.94)
disk('Ink',.94,30.09,32.5,.03,18,top=.11)
disk('Steel',3.33,-28.8,-22.67,.17)
for i in (0,1,5,6):ring('Steel',3.31,-28.12+i*.73,.16)
disk('Rust',3.16,-32.5,-28.53,.46)
typeface('Ink','2B',-10,0,3.12,2.3)
spin('Y',-90,[objects[-1]])
spin('Y',90)
export('Pencil')

block('Ivory',(0,0,0),(14,14,14),1.41)
pattern={1:[(0,0)],2:[(-1,-1),(1,1)],4:[(a,b) for a in (-1,1) for b in (-1,1)]}
pattern[3]=pattern[2]+pattern[1]
pattern[5]=pattern[4]+pattern[1]
pattern[6]=pattern[4]+[(-1,0),(1,0)]
for count,axis,angle in [(1,'X',0),(6,'X',180),(2,'X',90),(5,'X',-90),(3,'Y',90),(4,'Y',-90)]:
    for i,j in pattern[count]:
        p=disk('Ink' if count!=1 else 'Rust',1.06,6.97,7.03,0,20,i*3.64,j*3.64)
        spin(axis,angle,[p])
export('Dice')

block('Ivory',(-1.88,0,0),(24.24,13,7),1.09)
block('Midnight',(12,0,0),(4,13,7),.65)
block('Rust',(1.4,0,0),(14,13.32,7.31),.62)
typeface('Ivory','SOFT',1.4,.31,3.71,3.94)
export('Eraser')

disk('Rust',8.57,-11,11,.4)
for z in (-12,12):
    disk('Oak',11,z-1,z+1,.29)
    disk('Ink',2.2,z-1.04,z+1.04,.04)
    ring('Oak',2.46,z+(1 if z>0 else -1),.18)
for i in range(35):ring('Rust',8.59,-10.43+i*.61,.34,32)
for i in range(3):
    ob=ring('Terra',8.9,-5+i*5,.14,48)
    ob.rotation_euler.x=.24*(-1)**i
export('Spool')

ob=disk('Steel',6.75,-2.5,2.5,.42,6)
bpy.ops.mesh.primitive_cylinder_add(vertices=36,radius=3.09,depth=8)
cut=bpy.context.object
bpy.context.view_layer.objects.active=ob
mod=ob.modifiers.new('Bore','BOOLEAN')
mod.operation='DIFFERENCE'
mod.object=cut
bpy.ops.object.modifier_apply(modifier=mod.name)
bpy.data.objects.remove(cut,do_unlink=True)
for i in range(6):ring('Steel',3.06,-2+i*.80,.22,32)
export('Nut')

bpy.ops.mesh.primitive_uv_sphere_add(segments=48,ring_count=32,radius=7.5)
ob=finish('Blueglass')
ob.data.materials.append(materials['Ceramic'])
ob.data.materials.append(materials['Midnight'])
for f in ob.data.polygons:
    x,y,z=f.center
    s=z+2.7*sin(x*.42)+1.6*sin(y*.49)
    f.material_index=1 if abs(s)<.63 else 2 if abs(s+2)<1.5 else 0
export('Marble')

disk('Cardboard',9.98,-18.5,18.5,.74,48,top=9.63)
for z in (-15.1,-13.8,13.8,15.1):ring('Leather',9.81-z*.009,z,.103)
typeface('Leather','2026',0,0,.03,4.3,9.87)
spin('Y',90)
export('Cork')

for i,ob in enumerate(scene.objects):
    ob.location=((i%4)*.08,(i//4)*.054,0)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Props.blend'),compress=True)
