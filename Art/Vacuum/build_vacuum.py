"""Blender 4.0 background importer. Run in this folder, scale at import=36.
Chassis and side brush from Grab3D, CC0. Mechanical details and charger by Tiny Disaster.
Source axes after conversion: +Y forward, +X right, Z up, metres.
"""
from pathlib import Path
from math import pi,sin,cos
import bpy,bmesh
from mathutils import Vector, Matrix, Euler
root=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.import_scene.gltf(filepath=str(root/'GrabVacuum.glb'))

palette={'Obsidian':(.032,.03,.028,.34),'Screen':(.006,.009,.014,.15),'Ink':(.029,.023,.025,.68),
'Rubber':(.013,.012,.014,.56),'Steel':(.3,.3,.31,.32),'Sky':(.82,.94,1,.14),
'Bulb':(1,.41,.09,.22),'Brass':(.47,.24,.06,.25),'Blueglass':(.07,.20,.37,.15)}
mats={}
for key,(r,g,b,h) in palette.items():
    m=bpy.data.materials.new(key)
    m.diffuse_color=(r,g,b,1)
    m.roughness=h
    if key in ['Steel','Brass']:m.metallic=.85
    mats[key]=m

def resurface(name,centre,kind):
    ob=bpy.data.objects['robot-vacuum_'+name]
    geo=ob.data.copy()
    # Maintain independent hub pivot and original custom normals.
    geo.transform(Matrix.Scale(.92,4) @ Matrix.Rotation(pi,4,'Z') @ Matrix.Translation(-Vector(centre)) @ ob.matrix_world)
    geo.materials.clear()
    for m in mats.values():geo.materials.append(m)
    for f in geo.polygons:
        x,y,z=f.center*1000
        if kind=='body':
            rho=(x*x+y*y)**.5
            k='Obsidian'
            if z<18.:k='Rubber'
            if abs(x)>97 and abs(x)<125 and abs(y)<37 and z<51:k='Rubber'
            if y>0 and rho>156.2:k='Screen' if 23.<z<52.6 else 'Rubber'
            if z>76.6 and y<0:k='Screen'
            if z>76.6 and y<0 and abs(abs(x)-19)<8:k='Ink'
            if z>78 and y<0 and abs(x-19)<2:k='Sky'
            if z>76.6 and y<0 and abs(x+19)<2:k='Ink'
            if z>77.6 and y<0 and abs(x)<2:k='Steel'
            if z>76.6 and y< -19:k='Screen'
            if z>78 and y< -19:k='Ink'
            if z>77 and y<0 and abs(x)>45:k='Obsidian'
            if z>77 and y< -1 and abs(x)<40:k='Screen' if z<89 else 'Obsidian'
        else:k=kind
        f.material_index=list(mats).index(k)
    return bpy.data.objects.new(kind,geo)

body=resurface('body',(0,.0024,0),'body')
button=resurface('status_led',(0,.0024,0),'Sky')
brush=resurface('side_brush',(-.112,-.1016,0),'Rubber')
for o in list(bpy.context.scene.objects):bpy.data.objects.remove(o,do_unlink=True)
for o in [body,button,brush]:bpy.context.collection.objects.link(o)
pieces=[]
def emit(bm,mat):
    mesh=bpy.data.meshes.new('Trim')
    bm.to_mesh(mesh);bm.free()
    mesh.materials.append(mats[mat])
    uv=mesh.uv_layers.new(name='UVMap')
    for f in mesh.polygons:
        dim=max(range(3),key=lambda k:abs(f.normal[k]))
        f.use_smooth= max(map(abs,f.normal))<.9999
        for i in f.loop_indices:
            v=mesh.vertices[mesh.loops[i].vertex_index].co
            uv.data[i].uv=(v[(dim+1)%3],v[(dim+2)%3])
    obj=bpy.data.objects.new('Trim',mesh)
    bpy.context.collection.objects.link(obj)
    pieces.append(obj)
def plate(mat,coords,size,bevel=0,angle=0):
    bm=bmesh.new();bmesh.ops.create_cube(bm,size=1)
    bm.transform(Matrix.Diagonal(Vector((*size,1))))
    if bevel:bmesh.ops.bevel(bm,geom=list(bm.edges),offset=min(min(size)*.499,bevel),segments=4,affect='EDGES',profile=.5)
    bm.transform(Matrix.Scale(.001,4)@Matrix.Translation(coords)@Matrix.Rotation(angle,4,'Z'))
    emit(bm,mat)
def ring(mat,rad,z,thickness,x=0,y=0,count=144):
    bm=bmesh.new();n=7
    for i in range(count):
        t=i*2*pi/count
        for j in range(n):
            a=j*2*pi/n;r=rad+thickness*cos(a)
            bm.verts.new(Vector((x+r*cos(t),y+r*sin(t),z+thickness*sin(a)))*.001)
    bm.verts.ensure_lookup_table()
    for i in range(count):
        u=i*n;v=((i+1)%count)*n
        for j in range(n):
            q=(j+1)%n
            bm.faces.new(tuple(bm.verts[k] for k in [u+j,v+j,v+q,u+q]))
    emit(bm,mat)
def export(key,base):
    bpy.ops.object.select_all(action='DESELECT')
    for ob in [base]+pieces:ob.select_set(True)
    bpy.context.view_layer.objects.active=base
    if pieces:bpy.ops.object.join()
    pieces.clear()
    base.name=key;base.data.name=key
    bpy.context.view_layer.update()
    print('TD vacuum:',key,tuple(round(x,5) for x in base.dimensions),len(base.data.polygons))
    bpy.ops.export_scene.fbx(filepath=str(root/(key+'.fbx')),use_selection=True,object_types={'MESH'},bake_anim=False,
       axis_forward='-Y',axis_up='Z',apply_unit_scale=True,mesh_smooth_type='FACE',use_triangles=True)
# Front proximity array, light pipe, bumper and rubber mouldings.
pieces.append(button)
for z,rad,r,k in [(18.1,156.4,.95,'Rubber'),(22.4,159,.54,'Ink'),(53.2,159,.54,'Ink'),
                   (67.4,156.2,.69,'Rubber'),(73.6,151.4,.74,'Screen')]:ring(k,rad,z,r)
ring('Steel',38.4,77.3,.6,0,-36.8)
ring('Rubber',32.4,91.8,.65,0,-36.8)
plate('Rubber',(0,159.7,39),(52,3.2,13),1.6)
plate('Screen',(0,161.2,39),(49,2.7,10),1.3)
plate('Sky',(0,162.5,39),(32,2.3,3.6),1.13)
for side in [-1,1]:
    plate('Blueglass',(20*side,162.7,39),(2.8,1.3,2.8),.6)
    for j in range(39):
        a=side*(2.03+j*.019)
        plate('Screen',(156.66*sin(a),156.66*cos(a),44),(1.6,1.6,24),.74,-a)
    for j in range(3):
        a=side*(.84+j*.036)
        plate('Ink',(159.8*sin(a),159.8*cos(a),38),(3.5,1.65,17),.8,-a)
# Height-adjusted intake skirts.
plate('Rubber',(0,60,9),(150,23,8),2.5)
for k in range(22):plate('Ink',((k-10.5)*6.5,70,8),(2,4,10),.7)
export('Robot',body)
# Articulated bristles attached to a single axis. Duplicate at runtime for the second side.
ring('Ink',12.6,9,.6,0,0,40)
for i in range(3):
    a=i*2*pi/3+.05
    for j in range(-5,6):
        b=a+j*.032
        plate('Rubber',(42*sin(b),42*cos(b),1.1+.13*abs(j)),(.67,37,.59),.18,-b)
export('Brush',brush)
# Floor tab and sprung twin contact pads. Dock front is +Y.
plate('Obsidian',(0,-28,53),(164,52,106),11)
pedestal=pieces.pop()
plate('Rubber',(0,-26,7),(170,58,14),5)
plate('Rubber',(0,39,2.1),(166,126,4.2),2)
plate('Ink',(0,39,3.6),(156,119,2),.9)
plate('Screen',(0,-2.7,69),(145,8,56),3.9)
plate('Screen',(0,-2.1,25),(147,6,21),2.9)
for j in [-1,1]:
    plate('Rubber',(j*45,51,4.8),(24,32,5.1),2.5)
    plate('Steel',(j*45,51,7.8),(16,27,3),1.45)
    plate('Brass',(j*45,51,9.4),(12,19,1.1),.5)
    plate('Blueglass',(j*51,1,68),(12,3,16),1.4)
    for i in range(6):plate('Ink',(j*(21+i*5),-20,105.96),(2,16,.8),.39)
plate('Bulb',(0,1.2,82),(18,2.2,3.1),1.05)
plate('Ink',(0,-20,106),(15,9,1.1),.5)
plate('Steel',(0,-20,106.6),(10,3,.4),.17)
export('Dock',pedestal)
brush.location=(.10304,.09568,0)
pedestal.location=(0,-.166,0)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Vacuum.blend'))
