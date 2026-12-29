"""Blender 4.0 --background --factory-startup --python Art/Fauna/build.py [-- --preview].
All dimensions are expanded game centimetres. See SOURCES.md for attribution.
"""
import hashlib, json, random, struct, sys
from pathlib import Path
from math import cos, sin, pi, tau
import bpy
from mathutils import Vector as V

D = Path(__file__).resolve().parent
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)


def blender(p):
    x, y, z = p
    return V((-y, -x, z))


def export(name, vertices, faces, colors, rig, weights):
    """Rigged and static meshes share a single draw call material."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([blender(v) for v in vertices], [], faces)
    mesh.update()
    for face in mesh.polygons:
        face.use_smooth = True
    uv = mesh.uv_layers.new()
    for loop in mesh.loops:
        x, y, z = vertices[loop.vertex_index]
        uv.data[loop.index].uv = (x/400+.5, (y*.8+z*.2)/400+.5)
    paint = mesh.color_attributes.new(name='Shell', type='FLOAT_COLOR', domain='POINT')
    for c, data in zip(colors, paint.data):
        data.color = c
    model = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(model)
    mat = bpy.data.materials.new('Carapace')
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    base = nodes.get('Principled BSDF')
    paint = nodes.new('ShaderNodeVertexColor')
    paint.layer_name = 'Shell'
    mat.node_tree.links.new(paint.outputs['Color'], base.inputs['Base Color'])
    mat.node_tree.links.new(paint.outputs['Alpha'], base.inputs['Roughness'])
    model.data.materials.append(mat)
    bpy.ops.object.select_all(action='DESELECT')
    if rig:
        bones = bpy.data.armatures.new(name + '_Rig')
        arm = bpy.data.objects.new('Armature', bones)
        scene.collection.objects.link(arm)
        bpy.context.view_layer.objects.active = arm
        bpy.ops.object.mode_set(mode='EDIT')
        for bone, (p, parent) in rig.items():
            joint = bones.edit_bones.new(bone)
            joint.head = blender(p)
            children = [v for v, par in rig.values() if par == bone]
            joint.tail = blender(children[0]) if len(children) == 1 else joint.head + V((0,0,4))
            if parent:
                joint.parent = bones.edit_bones[parent]
        bpy.ops.object.mode_set(mode='OBJECT')
        model.parent = arm
        model.modifiers.new('Articulation','ARMATURE').object = arm
        groups = {k:model.vertex_groups.new(name=k) for k in rig}
        for i, influences in enumerate(weights):
            for key, value in influences.items():
                groups[key].add([i],value,'REPLACE')
        arm.select_set(True)
    model.select_set(True)
    bpy.context.view_layer.objects.active = model
    bpy.context.view_layer.update()
    print('TD_FAUNA', name, len(vertices), len(faces), len(rig), list(model.dimensions))
    bpy.ops.export_scene.fbx(filepath=str(D/(name+'.fbx')), use_selection=True, object_types={'MESH','ARMATURE'},
        axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False,
        colors_type='SRGB', use_armature_deform_only=False, path_mode='STRIP')
    # Reserve the origin for the next export.
    if rig:
        arm.name = name + '_Rig'
    return model


def spider():
    data = (D/'WolfSpider.glb').read_bytes()
    assert hashlib.sha256(data).hexdigest() == '3ca3e069dcec0d071ed2d09f0eb0450babda03bb920a24bcfa85e261423dd755'
    end = 20 + int.from_bytes(data[12:16], 'little')
    glb = json.loads(data[20:end])

    def read(i):
        a = glb['accessors'][i]
        b = glb['bufferViews'][a['bufferView']]
        fmt = '<'+{5121:'B',5123:'H',5125:'I',5126:'f'}[a['componentType']]*{'SCALAR':1,'VEC3':3,'VEC4':4}[a['type']]
        offset = end+8+a.get('byteOffset',0)+b.get('byteOffset',0)
        step = b.get('byteStride',struct.calcsize(fmt))
        return [struct.unpack_from(fmt,data,offset+k*step) for k in range(a['count'])]

    # glTF +Z nose, +X left. Keep the exact skin and all 35 original joint pivots.
    def pos(x, y, z):
        return V((z,-x,y))*4480
    nodes = glb['nodes']
    rig, v, f, colors, w = {}, [], [], [], []
    def add_joint(i, origin, parent):
        node = nodes[i]
        loc = origin + pos(*node['translation'])
        rig[node['name']] = (loc,parent)
        for child in node.get('children',[]):
            add_joint(child,loc,node['name'])
    add_joint(0,V((0,0,0)),None)
    for part in glb['meshes'][0]['primitives']:
        count = len(v)
        a = {key:read(i) for key,i in part['attributes'].items()}
        v.extend(pos(*p) for p in a['POSITION'])
        roughness = glb['materials'][part['material']]['pbrMetallicRoughness']['roughnessFactor']
        colors.extend(tuple(t/65535 for t in rgb[:3])+(roughness,) for rgb in a['COLOR_0'])
        for j, values in zip(a['JOINTS_0'],a['WEIGHTS_0']):
            w.append({nodes[index]['name']:weight/65535 for index,weight in zip(j,values) if weight})
        idx = [count+t[0] for t in read(part['indices'])]
        f.extend(idx[k:k+3] for k in range(0,len(idx),3))
        if part['material'] == 2:
            for bone in list(rig):
                if not (bone.startswith('Leg_') and bone.endswith('c')):
                    continue
                tip = min((p for p,weight in zip(v,w) if weight.get(bone,0)>.8), key=lambda p:p.z)
                rig[bone[:-1]+'d'] = (V((tip.x,tip.y,0)), bone)
    return export('SK_Wolf', v, f, colors, rig, w)


class Carve:
    """Lofts with varying cross-sections, per-ring colour and tangent frames."""
    def __init__(self):
        self.v, self.f, self.c, self.w, self.rig = [], [], [], [], {}

    def bone(self, key, loc, parent):
        self.rig[key] = (V(loc),parent)
        return key

    def loft(self, rings, tint, joint='', n=14, upright=False):
        origin = len(self.v)
        prev = None
        for i,(p,a,b) in enumerate(rings):
            delta = V(rings[min(i+1,len(rings)-1)][0])-V(rings[max(0,i-1)][0])
            normal = delta.normalized()
            if upright:
                u = V((0,1,0))
                h = V((0,0,1))
            else:
                u = normal.orthogonal().normalized() if prev is None else (prev-normal*prev.dot(normal)).normalized()
                h = normal.cross(u).normalized()
            prev = u
            for j in range(n):
                self.v.append(V(p)+u*(cos(tau*j/n)*a)+h*(sin(tau*j/n)*b))
                self.c.append(tint(i,j) if callable(tint) else tint)
                self.w.append({joint:1.} if joint else {})
                if i:
                    k = origin+i*n+j
                    m = origin+i*n+(j+1)%n
                    self.f.extend(((k-n,m-n,m),(k-n,m,k)))
        for i in range(1,n-1):
            k = origin + (len(rings)-1)*n
            self.f.extend(((origin,origin+i+1,origin+i),(k,k+i,k+i+1)))

    def strand(self, points, tint, joint='', n=7):
        self.loft([(p,r,r) for p,r in points],tint,joint,n)

    def finish(self,name):
        # UE-to-Blender swaps X and Y, so reverse the loft winding once.
        return export(name,self.v,[t[::-1] for t in self.f],self.c,self.rig,self.w)


def roach():
    g = Carve()
    root = g.bone('Root',(0,0,0),None)
    thorax = g.bone('Thorax',(10,0,15),root)
    head = g.bone('Head',(36,0,11),thorax)
    abdomen = g.bone('Abdomen_1',(-6,0,14),thorax)
    dark = (.044,.009,.004,.32)
    umber = (.145,.038,.009,.29)
    amber = (.34,.133,.041,.37)
    lacquer = (.26,.066,.014,.22)
    eye = (.008,.004,.002,.07)
    bone = (.69,.37,.105,.36)
    # Tergites show in profile under the overlapping tegmina.
    for i in range(8):
        x = -52+i*6.4
        r = 9+10*sin((i+1)*pi/12)
        g.loft([((x+dx,0,13),r*f,f*8.5) for dx,f in [(-1,.74),(0,.97),(2,1),(6,.96),(7,.8)]],
               lambda k,j:amber if k==1 and j%8==0 else (dark if k in (0,1) else umber),abdomen,16,True)
    g.loft([((x,0,z),a,b) for x,z,a,b in [(-10,14,16,7),(12,14,18,10),(25,13,15,9),(33,12,13,6)]],umber,thorax,22,True)
    g.loft([((x,0,z),a,b) for x,z,a,b in [(28,11,10,5),(37,12,13,10),(44,11,11,9),(49,9,8,5),(51,8,2,1)]],dark,head,20,True)
    for s, side in [(-1,'L'),(1,'R')]:
        # Paired wing cases, rolled edge and longitudinal vein ridges.
        path = [(-61,1,16),(-56,5,18),(-46,8.5,20),(-22,10,21),(-5,10,22),(7,9,22),(17,6,22)]
        g.loft([((x,s*(r-.8),z),r+.6,r*.48) for x,r,z in path],
               lambda i,j:amber if j in (0,12) else (dark if i<2 else lacquer),abdomen,24,True)
        for j in range(6):
            f = (j-2.5)/3.2
            g.strand([((x,s*(r-.8+f*r),z+r*.48*(1-f*f)**.5),.17 if i else .07)
                      for i,(x,r,z) in enumerate(path)],amber if j%3 else umber,abdomen,5)
        g.strand([((-47,s*10,11),2),((-55,s*14,10),1.3),((-62,s*17,12),.18)],umber,abdomen)
        # Faceted lateral eyes, mandibles, palps.
        g.loft([((x,s*y,z),r,h) for x,y,z,r,h in [(35,10,13,.7,1),(39,12,14,3,5),(43,11,13,3.5,4),(46,9,11,1,1)]],eye,head,12,True)
        g.strand([((42,s*6,8),2.7),((49,s*6,6),2),((53,s*2,4),.45)],umber,head)
        g.strand([((42,s*9,9),1.3),((47,s*15,6),.92),((56,s*16,5),.82),((60,s*13,7),.29)],amber,head)
        # Long, tapering feelers with distinct scape, pedicel and flagellum.
        antenna = [(42,s*9,16),(57,s*17,24),(86,s*27,33),(117,s*39,31),(146,s*56,19)]
        parent = head
        for i,(p,q) in enumerate(zip(antenna,antenna[1:])):
            parent = g.bone('Feel'+side+str(i),p,parent)
            g.strand([(V(p).lerp(V(q),k/9),(1.12-.22*i)*(1-.22*k/9)*(.86 if k%2 else 1))
                      for k in range(10)],lambda k,j:amber if k%3==0 else umber,parent)
        for i,(x,knee,ankle,toe) in enumerate([(23,(35,23,19),(30,37,3),(44,40,1)),
                                               (9,(5,29,21),(-10,43,3),(-4,50,1)),
                                               (-4,(-34,29,22),(-53,45,3),(-66,51,1))]):
            joints = [V((x,10*s,11))] + [V((u,s*v,w)) for u,v,w in (knee,ankle,toe)]
            parent = thorax
            for j,p in enumerate(joints):
                parent = g.bone(f'Leg_{i+1}_{side}'+chr(97+j),p,parent)
                if j==3:
                    g.strand([(p,.97),(p+V((0,s*2,0)),.66),(p+V((1,s*3,-.6)),.16)],dark,parent)
                    continue
                q = joints[j+1]
                r = [2.5+i*.36,1.6,1.04][j]
                g.loft([(p.lerp(q,t),r*m,r*m*(.77 if j==0 else .95)) for t,m in
                        [(0,.68),(.07,1),(.22,.97),(.55,.85),(.88,.62),(.95,.85),(1,.62)]],
                       lambda k,n:amber if k in (1,5) else umber,parent,12)
                if j==1:
                    for k in range(9):
                        a = p.lerp(q,.1+k*.096)
                        end = a + (q-p).normalized()*3 + V(((-1)**k*2,s*2.8,1.2))
                        g.strand([(a,.67),(a.lerp(end,.5),.39),(end,.045)],dark,parent,5)
    # Broad pronotal shield with pale border and paired dark stripes.
    g.loft([((x,0,z),a,b) for x,z,a,b in [(7,21,13,1),(10,20,19,5),(15,20,20,8),
             (24,21,19,8),(32,21,17,6),(39,20,12,3),(41,20,6,1)]],
           lambda i,j:bone if i in (1,5) or j in (0,16) else (dark if j in (4,5,6,10,11,12) else amber),
           thorax,32,True)
    return g.finish('SK_Roach')


def silk():
    g = Carve()
    rng = random.Random(2107)
    thread = (.46,.61,.68,.31)
    radials = []
    for i in range(17):
        a = (i+rng.uniform(-.29,.29))*tau/17
        p = V((cos(a),sin(a),0))*rng.uniform(193,244)
        p.z = rng.uniform(2,5)
        radials.append(p)
        g.strand([((0,0,3),.86),(p*.64+V((0,0,.66)),.53),(p,.31)],thread,n=4)
    for i,p in enumerate(radials):
        for j in range(1,9):
            if rng.random() < j*.035:
                continue
            a = p*(j*.106)
            b = radials[(i+1)%17]*(j*.106)
            mid = (a+b)*.485
            mid.z += .46
            g.strand([(a,.32),(mid,.29),(b,.32)],thread,n=3)
    return g.finish('SM_Silk')


def cocoon():
    g = Carve()
    g.loft([((x,0,z),r,h) for x,z,r,h in [(-67,42,1,1),(-49,40,26,21),(-24,36,42,31),
            (2,35,48,34),(25,31,43,29),(49,27,26,19),(57,26,1,1)]],
           lambda i,j:(.83,.315,.051,.41) if i==4 or j%7==1 else (.068,.094,.158,.47),n=20,upright=True)
    return g.finish('SM_Cocoon')


for build in (spider,roach,silk,cocoon):
    obj = build()
    if obj.parent:
        bpy.ops.wm.save_as_mainfile(filepath=str(D/(obj.name+'.blend')), compress=True)
    if '--preview' in sys.argv:
        scene.render.engine='CYCLES'
        scene.cycles.samples=5
        scene.cycles.use_denoising=True
        scene.world.use_nodes=True
        scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.72,.78,.85,1)
        scene.render.resolution_x=800
        scene.render.resolution_y=560
        bpy.ops.object.camera_add(location=blender((276,-292,193)))
        cam=bpy.context.object
        cam.data.lens=22 if build==silk else 49
        target = blender((28,0,20)) if build==roach else V((0,0,20))
        cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
        scene.camera=cam
        bpy.ops.object.light_add(type='SUN',location=(0,0,250))
        bpy.context.object.rotation_euler=(.43,-.6,-.59)
        bpy.context.object.data.energy=2.5
        bpy.context.object.data.angle=.44
        scene.render.filepath=str(D.parents[1]/'Saved'/'Fauna'/(obj.name+'.png'))
        bpy.ops.render.render(write_still=True)
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
