"""Tiny Disaster · Little Survivors. Run under Blender 4.0 in background only.
Dimensions are game-space centimetres. Static props enter the FBX in real metres.
"""
import bpy, bmesh, sys, json
from pathlib import Path
from mathutils import Matrix, Vector, Euler
from math import sin, cos, pi, tau, radians

if not bpy.app.background:
    raise RuntimeError('Use a separate Blender --background --factory-startup process')
base = Path(__file__).resolve().parent
export_dir = base
tile_scale=1.
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
palette = json.loads((base / 'palette.json').read_text())
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
sc = bpy.context.scene
sc.unit_settings.system = 'METRIC'
sc.unit_settings.length_unit = 'MILLIMETERS'
sc.world = bpy.data.worlds.new('Cloudy afternoon')
sc.world.use_nodes = True
sc.world.node_tree.nodes.get('Background').inputs[0].default_value = (.57,.63,.73,1.)
sc.world.node_tree.nodes.get('Background').inputs[1].default_value = .63

# Optional in-process check via the Blender MCP add-on, without a network listener.
mcp = None
if 'blender_mcp' in sys.modules:
    import blender_mcp
    for callback in ('_addon_update_check_on_startup', '_blendermcp_ensure_server_running'):
        tick = getattr(blender_mcp, callback, None)
        if tick and bpy.app.timers.is_registered(tick):
            bpy.app.timers.unregister(tick)
    mcp = blender_mcp.BlenderMCPServer('127.0.0.1')
    assert not mcp.running

def swatch(key):
    source, tint, gloss, metallic, _ = palette[key]
    mat = bpy.data.materials.new(key)
    mat.use_nodes = True
    mat.diffuse_color = (*tint,1)
    nodes, wire = mat.node_tree.nodes, mat.node_tree.links.new
    bs = nodes.get('Principled BSDF')
    bs.inputs['Metallic'].default_value = metallic
    if key == 'Lens':
        bs.inputs['Emission Color'].default_value = (1,.82,.61,1)
        bs.inputs['Emission Strength'].default_value = 2.5
    if key in ['Twine','Reed','Trim','Cloth','Oat']:
        bs.inputs['Sheen Weight'].default_value = .12
    directory = base.parent / ('PropMaps' if source in ('Nickel','Cap') else 'Surfaces')
    def texture(suffix,y):
        t = nodes.new('ShaderNodeTexImage')
        t.location = (-1150,y)
        t.image = bpy.data.images.load(str(directory/(source+'_'+suffix+'.jpg')), check_existing=True)
        if suffix!='BaseColor': t.image.colorspace_settings.name = 'Non-Color'
        return t.outputs['Color']
    col = nodes.new('ShaderNodeMixRGB')
    col.location = (-610,475)
    col.blend_type = 'MULTIPLY'
    col.inputs[0].default_value = 1
    col.inputs[2].default_value = (*tint,1)
    wire(texture('BaseColor',490),col.inputs[1])
    wire(col.outputs[0],bs.inputs['Base Color'])
    r = nodes.new('ShaderNodeMath')
    r.operation = 'MULTIPLY'
    r.location = (-650,100)
    r.inputs[1].default_value = gloss
    wire(texture('Roughness',130),r.inputs[0])
    wire(r.outputs[0],bs.inputs['Roughness'])
    inv = nodes.new('ShaderNodeVectorMath')
    inv.operation = 'MULTIPLY_ADD'
    inv.location = (-750,-230)
    inv.inputs[1].default_value = (1,-1,1)
    inv.inputs[2].default_value = (0,1,0)
    wire(texture('NormalDX',-240),inv.inputs[0])
    nm = nodes.new('ShaderNodeNormalMap')
    nm.location = (-465,-230)
    wire(inv.outputs[0],nm.inputs['Color'])
    wire(nm.outputs[0],bs.inputs['Normal'])
    return mat

mats = {k: swatch(k) for k in palette}
objects = {}
identity = Matrix.Identity(3)
rx = Matrix.Rotation(pi/2,3,'X')
ry = Matrix.Rotation(pi/2,3,'Y')
rz = Matrix.Rotation(pi/2,3,'Z')

class Parts:
    def __init__(self):
        self.v, self.f, self.style = [], [], []

    def add(self, mat, points, faces, smooth=True):
        start = len(self.v)
        self.v.extend(Vector(p) for p in points)
        for face in faces:
            self.f.append([start + i for i in face])
            self.style.append((mat,smooth))

    def save(self, name):
        me = bpy.data.meshes.new('SM_'+name)
        me.from_pydata([v/3600 for v in self.v],[],self.f)
        me.update()
        for mat in dict.fromkeys(m for m,_ in self.style):
            me.materials.append(mats[mat])
        uv = me.uv_layers.new(name='UV0')
        for face,(mat,smooth) in zip(me.polygons,self.style):
            face.material_index = me.materials.find(mat)
            face.use_smooth = smooth
            axis = max(range(3),key=lambda i:abs(face.normal[i]))
            sign = 1 if face.normal[axis] > 0 else -1
            tile = palette[mat][4]*tile_scale
            for li in face.loop_indices:
                p = self.v[me.loops[li].vertex_index]
                uv.data[li].uv = (.5+sign*p[(axis+1)%3]/tile,.5+p[(axis+2)%3]/tile)
        assert not me.validate(verbose=True),name
        me.update()
        obj = bpy.data.objects.new(me.name,me)
        sc.collection.objects.link(obj)
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        me.use_auto_smooth = True
        me.auto_smooth_angle = radians(48)
        bpy.context.view_layer.update()
        me.calc_loop_triangles()
        print('TD Gear',name,len(me.loop_triangles),'tris',list(round(d*3600,3) for d in obj.dimensions),flush=True)
        if mcp:
            reply = mcp.execute_command({'type':'get_object_info','params':{'name':me.name}})
            assert reply['status']=='success' and reply['result']['type']=='MESH',reply
            assert not mcp.running
        if 'preview' not in args and 'icons' not in args:
            bpy.ops.export_scene.fbx(filepath=str(export_dir/(me.name+'.fbx')),use_selection=True,
                object_types={'MESH'},axis_forward='-Y',axis_up='Z',bake_anim=False,
                mesh_smooth_type='FACE',apply_unit_scale=True,use_triangles=True,add_leaf_bones=False)
        objects[name] = obj
        self.__init__()

g = Parts()

def pad(mat,p,d,r,rot=identity,n=3,puff=0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm,size=1)
    if puff:
        # A regular quad cage lets each stuffed panel bow without splitting the seams.
        bmesh.ops.subdivide_edges(bm,edges=list(bm.edges),cuts=10,use_grid_fill=True)
        radii = Vector((min(r,d[0]*.46),min(r*1.48,d[1]*.46),min(r*1.4,d[2]*.46)))
        for v in bm.verts:
            u = 2*v.co
            pt = Vector((u[i]*d[i]/2 for i in range(3)))
            inner = Vector((min(max(pt[i],radii[i]-d[i]/2),d[i]/2-radii[i]) for i in range(3)))
            delta = Vector(((pt[i]-inner[i])/radii[i] for i in range(3))).normalized()
            v.co = inner + Vector((delta[i]*radii[i] for i in range(3)))
            a,b,c = v.co
            v.co.x += puff*u.x*(1-u.y*u.y)*(1-u.z*u.z)
            v.co.y += puff*u.y*(1-u.x*u.x)*(1-u.z*u.z)
            v.co.x += puff*.087*sin(.91*b+.4*c)
            v.co.z += puff*.14*cos(.57*b+.17*c)
    else:
        bm.transform(Matrix.Diagonal(Vector((*d,1))))
        if r: bmesh.ops.bevel(bm,geom=list(bm.edges),offset=min(r,.49*min(d)),segments=n,affect='EDGES')
    bm.verts.index_update()
    g.add(mat,[Vector(p)+rot@v.co for v in bm.verts],[[v.index for v in f.verts] for f in bm.faces])
    bm.free()

def sweep(mat,points,r,n=8,loop=False):
    path = [Vector(p) for p in points]
    verts,faces,basis = [],[],None
    count = len(path)
    for i,p in enumerate(path):
        tangent = (path[(i+1)%count if i<count-1 or loop else i]-path[i-1 if i or loop else i]).normalized()
        if basis is None or abs(tangent.dot(basis))>.98: basis=tangent.orthogonal().normalized()
        side = tangent.cross(basis).normalized()
        basis = side.cross(tangent).normalized()
        for j in range(n):
            t = tau*j/n
            verts.append(p+r*(basis*cos(t)+side*sin(t)))
            if loop or i<count-1:
                a,b = n*i+j,n*i+(j+1)%n
                faces.append((a,b,(b+n)%(n*count),(a+n)%(n*count)))
    if not loop:
        faces.extend([list(reversed(range(n))),list(range(len(verts)-n,len(verts)))])
    g.add(mat,verts,faces)

def ring(mat,p,r,t,rot=identity,n=40,seg=7):
    sweep(mat,[Vector(p)+rot@Vector((r*cos(tau*i/n),r*sin(tau*i/n),0)) for i in range(n)],t,seg,True)

def lathe(mat,p,section,rot=identity,n=48):
    # Closed radial profile in (radius, height), swept around local Z.
    verts,faces = [],[]
    count = len(section)
    for i,(r,z) in enumerate(section):
        for j in range(n):
            a = tau*j/n
            verts.append(Vector(p)+rot@Vector((r*cos(a),r*sin(a),z)))
            b,c = i*n+j,i*n+(j+1)%n
            faces.append((b,c,(c+n)%(n*count),(b+n)%(n*count)))
    g.add(mat,verts,faces)

def contour(mat,p,width,height,r,cord,rot=identity,n=6):
    pts = []
    for k in range(4):
        a = k*pi/2
        y = (1 if k in (0,3) else -1)*(width/2-r)
        z = (1 if k<2 else -1)*(height/2-r)
        for j in range(n+1):
            t = a+j*pi/2/n
            pts.append(Vector(p)+rot@Vector((0,y+r*cos(t),z+r*sin(t))))
    sweep(mat,pts,cord,7,True)

def thread(mat,a,b,r=.13,step=1.25):
    p = Vector(a)
    v = Vector(b)-p
    n = max(1,int(v.length/step))
    for j in range(n):
        sweep(mat,[p+v*((j+.16)/n),p+v*((j+.84)/n)],r,5)
