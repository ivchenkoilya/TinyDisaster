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
    if name in ('P_Alloy','P_Nickel'): m.metallic=.85
    materials[name]=m
import bmesh
from math import atan2, hypot
maps=out.parent/'PropMaps'
for name,opts in json.loads((maps/'slots.json').read_text()).items():
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    m.metallic=opts['metallic']
    ns=m.node_tree.nodes
    link=m.node_tree.links.new
    bs=ns.get('Principled BSDF')
    bs.inputs['Metallic'].default_value=m.metallic
    def texture(channel,y):
        t=ns.new('ShaderNodeTexImage')
        t.location=(-1050,y)
        t.image=bpy.data.images.load(str(maps/(opts['maps']+'_'+channel+'.jpg')),check_existing=True)
        if channel!='BaseColor':t.image.colorspace_settings.name='Non-Color'
        # Convert to relative paths only after all shared images have loaded.
        return t.outputs['Color']
    col=ns.new('ShaderNodeMixRGB')
    col.location=(-650,400)
    col.blend_type='MULTIPLY'
    col.inputs[0].default_value=1
    col.inputs[2].default_value=(*opts['tint'],1.)
    link(texture('BaseColor',430),col.inputs[1])
    link(col.outputs[0],bs.inputs['Base Color'])
    rough=ns.new('ShaderNodeMath')
    rough.location=(-650,100)
    rough.operation='MULTIPLY'
    rough.inputs[1].default_value=opts['roughness']
    link(texture('Roughness',100),rough.inputs[0])
    link(rough.outputs[0],bs.inputs['Roughness'])
    flip=ns.new('ShaderNodeVectorMath')
    flip.location=(-700,-200)
    flip.operation='MULTIPLY_ADD'
    flip.inputs[1].default_value=(1,-1,1)
    flip.inputs[2].default_value=(0,1,0)
    link(texture('NormalDX',-230),flip.inputs[0])
    nm=ns.new('ShaderNodeNormalMap')
    nm.location=(-440,-200)
    link(flip.outputs[0],nm.inputs['Color'])
    link(nm.outputs[0],bs.inputs['Normal'])
    materials[name]=m
for image in bpy.data.images:
    if image.filepath and image.users: image.filepath='//../PropMaps/'+Path(image.filepath).name
objects=[]
def finish(m,bev=0):
    ob=bpy.context.object
    ob.data.materials.append(materials[m])
    if bev:
        mod=ob.modifiers.new('Edge','BEVEL')
        mod.width=bev
        mod.segments=2 if m=='P_Cap' else 3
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

def export(name,imported=False):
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
    if not imported:
        while len(me.uv_layers): me.uv_layers.remove(me.uv_layers[0])
        uv=me.uv_layers.new(name='UVMap')
        for face in me.polygons:
            if face.material_index>=len(me.materials):face.material_index=0
            mat=me.materials[face.material_index].name
            axis=max(range(3),key=lambda i:abs(face.normal[i]))
            factor=1 if face.normal[axis]>0 else -1
            x0,y0,z0=face.center*1000
            mid=atan2(z0,-y0)
            for li in face.loop_indices:
                co=me.vertices[me.loops[li].vertex_index].co*1000
                x,y,z=co
                if mat in ('P_Sleeve','P_Cork') and abs(face.normal.x)<.81:
                    th=atan2(z,-y)
                    th+=2*pi*round((mid-th)/(2*pi))
                    if mat=='P_Sleeve':uv.data[li].uv=((x+24.99)/48.5,.25+th/(2*pi))
                    else:uv.data[li].uv=(.5+x/62,th/(2*pi)+.5)
                else:
                    scale=42. if mat.startswith('P_') else 1000.
                    uv.data[li].uv=(.5+factor*co[(axis+1)%3]/scale,.5+co[(axis+2)%3]/scale)
    if imported:
        for f in me.polygons:f.use_smooth=True
    elif bpy.app.version >= (4,1,0):
        bpy.ops.object.shade_smooth_by_angle(angle=radians(45))
    else:
        bpy.ops.object.shade_smooth(use_auto_smooth=True,auto_smooth_angle=radians(45))
    if not imported:
        mod=ob.modifiers.new('Highlights','WEIGHTED_NORMAL')
        mod.keep_sharp=True
        bpy.ops.object.modifier_apply(modifier=mod.name)
    if name=='Dice':
        # A spherical dimple meets the flat shell at an acute edge. Do not let
        # weighted normals spread its curvature across the surrounding face.
        me.calc_normals_split()
        normals=[loop.normal.copy() for loop in me.loops]
        for face in me.polygons:
            if face.material_index==0 and max(map(abs,face.normal))>.99999:
                n=Vector()
                axis=max(range(3),key=lambda i:abs(face.normal[i]))
                n[axis]=1 if face.normal[axis]>0 else -1
                for i in face.loop_indices:normals[i]=n
        me.normals_split_custom_set(normals)
    bpy.context.view_layer.update()
    me.calc_loop_triangles()
    print('PROP',name,[round(d*1000,3) for d in ob.dimensions],len(me.loop_triangles),flush=True)
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},
        apply_unit_scale=True,axis_forward='-Y',axis_up='Z',bake_anim=False,use_triangles=True,
        mesh_smooth_type='FACE',add_leaf_bones=False)
    objects.clear()

def imported(stem,name,dims,slots):
    # Strip set dressing and rotate the selected object back onto its game axes.
    bpy.ops.import_scene.gltf(filepath=str(out/'Sources'/(stem+'.glb')))
    meshes=[ob for ob in bpy.context.selected_objects if ob.type=='MESH']
    meshes.sort(key=lambda ob:ob.name)
    for ob,slot in zip(meshes,slots):
        w=ob.matrix_world.copy()
        ob.parent=None
        ob.matrix_world=Matrix.Identity(4)
        bm=bmesh.new()
        bm.from_mesh(ob.data)
        for vert in bm.verts:vert.co=w@vert.co*1000
        remove=[]
        for v in bm.verts:
            x,y,z=v.co
            if name=='Eraser' and y>0:remove.append(v)
            if name=='Spool' and hypot(x+4.726,y-16.715)>16.51:remove.append(v)
        bmesh.ops.delete(bm,geom=remove,context='VERTS')
        bm.to_mesh(ob.data)
        bm.free()
        ob.data.materials.clear()
        ob.data.materials.append(materials['P_'+slot])
        objects.append(ob)
    # Select minimum-area rectangle orientation within +/- 45 deg.
    verts=[v for ob in objects for v in ob.data.vertices]
    def bounds(angle):
        rot=Matrix.Rotation(radians(angle),3,'Z')
        c=[rot@v.co for v in verts]
        lo=Vector(tuple(min(p[j] for p in c) for j in range(3)))
        hi=Vector(tuple(max(p[j] for p in c) for j in range(3)))
        span=hi-lo
        return span.x*span.y,rot,(lo+hi)*.5,span
    chosen=min(range(-45,46),key=lambda a:bounds(a)[0]) if name=='Eraser' else 0
    _,rot,center,span=bounds(chosen)
    print('source',name,chosen,center,span)
    for v in verts:
        p=rot@v.co-center
        if name=='Pencil' and abs(p.x)>61:
            p.x=(1 if p.x>0 else -1)*(13+(abs(p.x)-61)*.681)
        elif name=='Pencil':p.x*=13/61
        v.co=tuple(p[j] if j==0 and name=='Pencil' else p[j]*dims[j]/span[j] for j in range(3))
    export(name,True)

# A partial vertex selection from the three-die source cut holes through the
# old shell. Make a single die in its own coordinate system instead.
def die():
    body=block("Ivory",(0,0,0),(14.06,)*3,1.08)
    body.data.materials.append(materials["Ink"])
    bpy.context.view_layer.objects.active=body
    indent=bmesh.new()
    pair=[(-1,-1),(1,1)]
    opposite=[(1,-1),(-1,1)]
    patterns=[[(0,0)],pair,pair+[(0,0)],pair+opposite,pair+opposite+[(0,0)],pair+opposite+[(-1,0),(1,0)]]
    for side,pips in enumerate(patterns):
        axis=min(side,5-side)
        for x,y in pips:
            centre=Vector()
            centre[axis]=8.25*(1 if side<3 else -1)
            centre[(axis+1)%3]=x*3.45
            centre[(axis+2)%3]=y*3.45
            bmesh.ops.create_uvsphere(indent,u_segments=24,v_segments=12,radius=1.68,
                                      matrix=Matrix.Translation(centre))
    punch=bpy.data.meshes.new("Pips")
    for face in indent.faces:face.material_index=1
    punch.materials.append(materials["Ivory"])
    punch.materials.append(materials["Ink"])
    indent.to_mesh(punch)
    indent.free()
    ob=bpy.data.objects.new("Punch",punch)
    scene.collection.objects.link(ob)
    diff=body.modifiers.new("Twenty-one recessed pips","BOOLEAN")
    diff.operation='DIFFERENCE'
    diff.solver='EXACT'
    diff.object=ob
    bpy.ops.object.modifier_apply(modifier=diff.name)
    bpy.data.objects.remove(ob,do_unlink=True)
    # Rounded outer edges, concave pips, no detachable disks.
    check=bmesh.new()
    check.from_mesh(body.data)
    bmesh.ops.remove_doubles(check,verts=list(check.verts),dist=.001)
    bmesh.ops.recalc_face_normals(check,faces=list(check.faces))
    assert all(e.is_manifold and e.is_contiguous for e in check.edges)
    for e in check.edges:
        if e.link_faces[0].material_index != e.link_faces[1].material_index:e.smooth=False
    assert len(check.verts)-len(check.edges)+len(check.faces)==2
    assert sum(f.material_index==1 for f in check.faces)>500
    assert 2450 < check.calc_volume(signed=True) < 2780
    print('POP die manifold',len(check.faces),'faces',check.calc_volume(),'mm3')
    bmesh.ops.triangulate(check,faces=list(check.faces))
    check.to_mesh(body.data)
    check.free()
    export("Dice")
die()
if '--die-only' in __import__('sys').argv:
    print('POP_DIE_OK')
else:
    imported('eraser','Eraser',(28,13.32,7.38),['Rubber','Wrap'])
    imported('pencil','Pencil',(65,7.05,6.94),['Pencil'])
    imported('spool-of-thread','Spool',(22,22,26.31),['Thread'])
    for empty in [ob for ob in scene.objects if ob.type=='EMPTY']:
        bpy.data.objects.remove(empty,do_unlink=True)

    # Rolled AA steel can, printed shrink film, gasket, welded button and cathode.
    disk('P_Nickel',7.105,-25.25,23.73,.31,96)
    disk('P_Sleeve',7.27,-24.94,23.50,.22,96)
    disk('Rubber',6.35,23.6,23.88)
    disk('P_Nickel',5.85,23.77,24,.08)
    disk('P_Nickel',2.72,23.92,25.25,.19)
    ring('P_Nickel',5.98,-25.10,.14,80)
    ring('P_Nickel',4.61,-25.19,.07,80)
    ring('P_Nickel',5.25,23.99,.06,80)
    ring('P_Nickel',2.86,23.98,.07,80)
    ring('Ink',6.36,-25.08,.11,80)
    spin('Y',90)
    export('Battery')


    # Nested steel wire with a slight preload on the inner tongue.
    pts=[(9,-1.83,.18)]
    for x,r,s,z in [(-10.8,1.83,-1,.14),(11.5,2.97,1,0),(-10.9,4.02,-1,-.14)]:
        for j in range(25):
            a=j*pi/24
            pts.append((x+s*r*sin(a),s*r*cos(a),z))
    pts.append((7,4.02,-.14))
    path('P_Nickel',pts,.48)
    export('Clip')

    disk('P_Alloy',10.89,-.84,.84,.14,80)
    for side in (-1,1):
        ring('P_Alloy',10.24,.79*side,.13,72)
        ring('P_Nickel',7.45,.78*side,.11,72)
        disk('P_Nickel',7.3,.72*side-.15,.72*side+.15,.05,64)
        if side>0:
            typeface('P_Alloy','5',0,.45,.89,11)
            typeface('P_Alloy','2026',0,-4.2,.89,1.9)
        else:
            for i in range(8):
                a=i*pi/4
                disk('P_Alloy',.6,-.93,-.86,.02,16,5*sin(a),5*cos(a))
    for i in range(68):
        a=2*pi*i/68
        disk('P_Alloy',.17,-.59,.59,0,6,10.82*sin(a),10.82*cos(a))
    export('Coin')

    def revolve(mat,profile,segments=96):
        # CCW section (r,z) with a continuous rounded lip. Leave openings unfilled.
        verts=[]
        for radius,z in profile:
            for j in range(segments):
                a=2*pi*j/segments
                verts.append((radius*cos(a),radius*sin(a),z))
        faces=[]
        for i in range(len(profile)-1):
            b=i*segments
            for j in range(segments):
                a=b+j
                c=b+(j+1)%segments
                faces.append((a,c,c+segments,a+segments))
        if profile[0]==profile[-1]:
            verts=verts[:-segments]
            faces=[tuple(v%len(verts) for v in face) for face in faces]
        else:
            faces.extend([tuple(reversed(range(segments))),tuple(range(len(verts)-segments,len(verts)))])
        me=bpy.data.meshes.new(mat)
        me.from_pydata(verts,[],faces)
        me.update()
        ob=bpy.data.objects.new(mat,me)
        scene.collection.objects.link(ob)
        bpy.context.view_layer.objects.active=ob
        return finish(mat)

    # Injection-moulded water cap with concentric liner, lead-in screw and grip flutes.
    revolve('P_Cap',[(13.9,5.24),(14.04,5.08),(14.04,-6.28),(14.16,-6.48),
        (14.79,-6.48),(14.97,-6.33),(15,-5.69),(14.91,-5.62),(14.91,-5.43),
        (15,-5.35),(15,5.58),(14.92,5.96),(14.72,6.26),(14.41,6.46),
        (14.04,6.5),(13.68,6.5),(13.46,6.39),(12.43,6.39),(12.25,6.47),(1.1,6.47)])
    for i in range(90):
        a=2*pi*i/90
        rib=disk('P_Cap',.41,-5.11,5.43,.15,8,15.08*sin(a),15.08*cos(a))
    for i in range(3):
        path('P_Cap',[(13.95*cos(t*.057+i*2*pi/3),13.95*sin(t*.057+i*2*pi/3),-5.32+t*.080) for t in range(109)],.49)
    revolve('P_Ivory',[(11.41,3.12),(11.64,3.05),(11.83,3.11),(11.89,5.35),(11.39,5.35),(11.41,3.12)])
    ring('P_Cap',13.13,6.44,.13,96)
    # Embossed drop emblem.
    path('P_Cap',[(sin(a)*3.14*(1-.53*cos(a)),cos(a)*4.5,6.5) for a in [j*2*pi/64 for j in range(65)]],.18)
    path('P_Cap',[(2.28*cos(a),2.34*sin(a)-1.07,6.5) for a in [3.08+j*.067 for j in range(20)]],.18)
    export('BottleCap')

    # Concave face with rounded ridge, stepped button back and countersunk eyelets.
    ob=revolve('P_Resin',[(3.3,-.96),(4.23,-1.10),(6.58,-1.4),(7.65,-1.42),
        (8.21,-1.38),(8.62,-1.24),(8.88,-.91),(9,-.46),(9,.29),
        (8.92,.78),(8.77,1.07),(8.5,1.32),(8.11,1.48),(7.77,1.50),
        (7.4,1.4),(7.09,1.15),(6.95,.86),(6.8,.66),(6.38,.45),
        (5.83,.36),(4.62,.31),(3.6,.29)],96)
    for x in (-1.68,1.68):
        for y in (-1.68,1.68):
            tool=revolve('P_Resin',[(1.26,-2),(1.26,-1.03),(1.11,-.95),(.98,-.86),(.94,-.71),(.94,.04),(.99,.17),(1.07,.24),(1.24,.315),(1.24,2)],32)
            tool.location=(x,y,0)
            bpy.context.view_layer.objects.active=ob
            mod=ob.modifiers.new('Thread','BOOLEAN')
            mod.operation='DIFFERENCE'
            mod.object=tool
            bpy.ops.object.modifier_apply(modifier=mod.name)
            objects.remove(tool)
            bpy.data.objects.remove(tool,do_unlink=True)
    ring('P_Resin',6.12,.405,.042,80)
    ring('P_Resin',7.9,1.47,.044,80)
    export('Button')


    ob=disk('P_Nickel',6.75,-2.5,2.5,.42,6)
    bpy.ops.mesh.primitive_cylinder_add(vertices=36,radius=3.09,depth=8)
    cut=bpy.context.object
    cut.data.materials.append(materials['P_Nickel'])
    bpy.context.view_layer.objects.active=ob
    mod=ob.modifiers.new('Bore','BOOLEAN')
    mod.operation='DIFFERENCE'
    mod.object=cut
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(cut,do_unlink=True)
    path('P_Nickel',[(3.04*cos(i*.16),3.04*sin(i*.16),-2.23+i*.020) for i in range(222)],.233)
    export('Nut')

    bpy.ops.mesh.primitive_uv_sphere_add(segments=96,ring_count=64,radius=7.5)
    ob=finish('Blueglass')
    ob.data.materials.append(materials['P_Ivory'])
    ob.data.materials.append(materials['Midnight'])
    for f in ob.data.polygons:
        z=f.center.z
        f.material_index=1 if 0<z<.78 or -3<z<-2.66 else 2 if -2.5<z<-.12 else 0
    for vert in ob.data.vertices:
        x,y,z=vert.co
        # Twist the latitude bands around a second axis while preserving the sphere.
        vert.co=Matrix.Rotation(.84*sin(x*.41),3,'X')@vert.co
    export('Marble')

    disk('P_Cork',9.98,-18.5,18.5,.74,48,top=9.63)
    for z in (-15.1,-13.8,13.8,15.1):ring('Leather',9.81-z*.009,z,.103)
    typeface('Leather','2026',0,0,.03,4.3,9.87)
    spin('Y',90)
    export('Cork')

    for i,ob in enumerate(scene.objects):
        ob.location=((i%4)*.08,(i//4)*.054,0)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(out/'Props.blend'),compress=True)
