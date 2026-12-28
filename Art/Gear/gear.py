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
            tile = palette[mat][4]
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
            bpy.ops.export_scene.fbx(filepath=str(base/(me.name+'.fbx')),use_selection=True,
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

def hook():
    # Bent paperclip, with doubled shank and crimped eye.
    path = [(1.95,0,-10),(2.12,0,-18.7)]
    path += [(2.12*cos(pi*i/14),0,-18.7-3.02*sin(pi*i/14)) for i in range(1,15)]
    path += [(-1.03,0,-11),(-.88,0,-8),(-.88,0,15)]
    for i in range(1,20):
        t = pi*i/19
        path.append((6.12-7*cos(t),0,15+7*sin(t)))
    path.extend([(13,0,12),(11,0,4.2)])
    sweep('Wire',path,1.08,12)
    tine = [(.96,0,-14),(.96,0,13.2)]
    tine += [(-5.5+6.46*cos(pi*i/17),0,13.2+6.46*sin(pi*i/17)) for i in range(1,18)]
    tine += [(-11.88,0,10),(-10.3,0,5.5)]
    sweep('Wire',tine,1.06,12)
    for sign in (-1,1):
        arm = [(0,1.07*sign,-13),(0,1.07*sign,9.5)]
        arm += [(0,sign*(6.46-5.39*cos(pi*i/14)),9.5+5.39*sin(pi*i/14)) for i in range(1,15)]
        arm += [(0,sign*11.8,8.1),(0,sign*10.3,3.5)]
        sweep('Wire',arm,.88,10)
    # Uneven wraps with the last turn tucked under the crossing strand.
    turns = 9
    strand=[]
    for i in range(turns*23+1):
        a = tau*i/23
        r = 2.9+.13*sin(a*.36)
        strand.append((r*cos(a),r*sin(a),-15.8+1.32*i/23+.11*cos(2*a)))
    sweep('Twine',strand,.74)
    sweep('Reed',[(2.4,0,-15.7),(3.2,-1,-14),(3.1,-1.1,-7.3),(2.7,-1.18,-5.7),(.9,-1.8,-4.1)],.72)
    ring('Honey',(0,0,-2.8),2.04,.32)
    ring('Honey',(0,0,8.2),1.95,.34)
    g.save('Hook')

def spool():
    # A wooden bobbin with a bored spindle and rolled edges.
    section = [(3.25,-15.6),(3.73,-16),(13.6,-16),(14.29,-15.74),(14.5,-15.29),
               (14.5,-14.45),(14.3,-14.04),(13.76,-13.77),(6.4,-13.77),(6.1,-13.48)]
    lathe('Wood',(0,0,0),section+[(r,-z) for r,z in reversed(section)],n=56)
    for d in (-1,1):
        for r in (5.4,11.9,12.42):
            ring('Reed',(0,0,d*16),r,.11,n=48,seg=5)
    lathe('Reed',(0,0,0),[(6,-13.68),(11.69,-13.67),(11.84,-11.3),(11.52,1),(11.85,11.72),(11.55,13.7),(6,13.71)])
    strand = []
    for i in range(20*36+1):
        a = tau*i/36
        z = -13.11+1.3*i/36+.14*sin(3*a)+.125*sin(a*.7)
        r = 11.99+.25*sin(z*.37)+.19*cos(a*.4)
        strand.append((r*cos(a),r*sin(a),z))
    sweep('Twine',strand,.81,7)
    tail = [(12.4,0,12.9)]
    for i in range(1,106):
        a = tau*i/40
        z = 12.7-.237*i+.36*sin(a)
        r = 13.19-.23*sin(z*.37)
        tail.append((r*cos(a),r*sin(a),z))
    tail += [(-7.3,-12.32,-13.9),(-4,-14.32,-15),(.2,-15.2,-15),(4,-15.9,-14.9),(9,-18.4,-15)]
    sweep('Twine',tail,.76,8)
    g.save('Rope')

def line():
    # Low-cost twisted cord. Centre on the segment so its length can stretch.
    for k in range(3):
        path = []
        for i in range(49):
            a = tau*(k/3+i/8)
            path.append((.49*cos(a),.49*sin(a),-49.88+99.76*i/48))
        sweep('Twine' if k else 'Reed',path,.706,6)
    g.save('Line')

def lamp():
    def barrel(m,section):
        lathe(m,(0,0,0),section,ry)
    # A salvaged bottle-cap reflector and a graphite sleeve around the cell.
    barrel('Tape',[(.06,-17.53),(4.04,-17.53),(4.55,-17.37),(4.88,-16.96),(4.91,-14.6),
                   (4.57,-14.24),(4.46,-14.16),(4.46,3.4),(5.21,3.65),(5.23,5.57),(4.72,6.11),(.06,6.11)])
    barrel('Tape',[(3.98,5.8),(4.62,5.8),(5,6.05),(5.08,7.2),(6.13,9.7),(6.45,10.16),
                   (6.51,15.9),(6.11,16.03),(5.5,15.8),(4.3,11)])
    barrel('Wire',[(1.1,9.9),(5.34,10.06),(5.85,17.01),(5.46,17.01),(5.33,16.14),
                   (4.91,14.08),(4.45,12.62),(3.97,11.95),(2.88,11.04),(1.11,10.49)])
    barrel('Tape',[(5.51,15.32),(6.55,15.32),(6.84,15.65),(6.84,17.5),(6.52,17.92),(6.01,17.92),(5.71,17.69)])
    barrel('Gold',[(4.99,3.7),(5.39,3.7),(5.44,4.05),(5.44,5.67),(5.22,5.94),(4.99,5.94)])
    barrel('Gold',[(5.73,10.28),(6.72,10.28),(6.76,10.58),(6.76,11.61),(6.54,11.73),(5.93,11.73)])
    # Face of a warm LED inside the reflector bowl.
    barrel('Gold',[(.04,10.02),(2.26,10.12),(2.26,11.23),(1.68,11.48),(.04,11.49)])
    barrel('Lens',[(.025,11.42),(1.51,11.45),(1.52,13.15),(1.31,13.49),(.8,13.87),(.02,14.04)])
    for a in (-14.3,-12.12,-11.64,-4.95,-4.45,2.03,2.51,6.64):
        ring('Tape',(a,0,0),4.61,.24,ry)
    for i in range(28):
        a = tau*i/28
        rot = Matrix.Rotation(a,3,'X')
        pad('Tape',(-8.4,-4.48*sin(a),4.48*cos(a)),(6.11,.4,.4),.11,rot,2)
        pad('Tape',(13.54,-6.43*sin(a),6.43*cos(a)),(3.21,.45,.43),.12,rot,2)
    pad('Tape',(-1.08,0,4.31),(5.68,3.63,1.23),.56)
    pad('Gold',(-.49,0,4.9),(3.09,2.43,.78),.38)
    for i in range(4):
        pad('Gold',(-1.27+i*.56,0,5.28),(.28,1.69,.2),.08,n=2)
    ring('Wire',(-17.54,0,0),3.56,.23,ry)
    g.save('Lamp')

def kit():
    # Plump zip case with two piping beads, domed front and a stitched-in aid symbol.
    for d in (-1,1):
        pad('Oat',(d*3.15,0,0),(5.65,39.2,28),2.75,n=5,puff=.82)
        contour('Hide',(d*2.62,0,0),39.34,28.1,3.6,.42)
    pad('Hide',(0,0,0),(4,38.79,27.7),1.92,n=5)
    contour('Trim',(0,0,0),39.26,28.22,3.7,.86)
    contour('Honey',(0,0,0),39.45,28.55,3.65,.6)
    for d in (-1,1):
        thread('Hide',(-5.95,-14,10.67*d),(-5.95,14,10.67*d),.095,1.13)
    # An orange first aid mark on warm linen.
    for i in range(2):
        pad('Oxide',(-6.83-.041*i,0,0),(.53,5.77,17.1),.23,Matrix.Rotation(pi*i/2,3,'X'))
    pad('Honey',(0,-15.1,14.52),(2.88,4.68,1.22),.52)
    contour('Honey',(0,-18.22,15.04),4.11,2.36,1.04,.46)
    contour('Hide',(0,-20.51,11.53),2.4,8.86,1.04,.75,rz)
    pad('Hide',(0,-20.51,9.83),(2.67,.81,4.86),.37)
    ring('Honey',(0,-20.96,10.9),.43,.19,rx,n=12,seg=6)
    g.save('Kit')

def pack():
    # Waxed teal canvas with two saddle pockets, straps and a double-bar clasp.
    pad('Cloth',(1,0,-1.42),(21.35,36.14,49.89),8.62,n=6,puff=1.41)
    pad('Hide',(.5,0,-22.38),(21.62,35.07,8.37),4.06,n=4,puff=.76)
    pad('Cloth',(-1,0,17.89),(22.04,36.79,14.26),6.97,n=6,puff=1.83)
    pad('Cloth',(-9.21,0,11.41),(9.8,35.67,17.5),4.61,n=5,puff=1.19)
    pad('Cloth',(-9.5,0,-10.48),(10.03,30.74,22.21),4.92,n=6,puff=.94)
    contour('Trim',(-12.9,0,-10.31),27.82,19.32,4.7,.56)
    pad('Cloth',(-12.45,0,-3.08),(5.87,30.17,7.49),2.74,n=5,puff=.62)
    contour('Trim',(3.14,0,24.68),15.21,12.8,5.54,1.09)
    for s in (-1,1):
        pad('Cloth',(0,s*16.91,-10.92),(15.7,9.71,20.71),4.81,n=4,puff=.89)
        pad('Trim',(0,s*17.11,-4.6),(14.64,8.28,3.18),1.49,n=4)
        for x,y,z,f in [(0,21.61,-10.26,rz),(-15.41,10.11,.11,identity)]:
            core = Vector((x,s*y,z))
            orient = f if not x==0 else Matrix.Rotation(-s*pi/2,3,'Z')
            pad('Trim',core,(1.32,3.7,27.55 if x else 15.23),.48,orient)
            anchor = core+orient@Vector((-.88,0,3))
            contour('Honey',anchor,5.02,5.73,1.25,.46,orient,n=4)
            sweep('Honey',[anchor+orient@Vector((0,-2.32,0)),anchor+orient@Vector((0,2.32,0))],.45)
            pad('Hide',anchor+orient@Vector((-.55,0,-3.1)),(.88,3.49,8.03),.41,orient)
            pad('Honey',anchor+orient@Vector((-1.03,0,-5.25)),(.31,.88,.88),.15,orient)
        sweep('Trim',[(-15.71,s*10,12),(-14.33,s*10,17.4),(-11.1,s*10,21.21),(-8.33,s*10,23.56),(0,s*10,24.46),(5,s*10,23.54)],1.39)
        # Rear shoulder loops.
        sweep('Trim',[(5,s*10,21.4),(12,s*10,20),(16,s*10,14),(18,s*10,6),(18,s*10,-2),(16,s*11,-11.8),(8,s*13,-21)],1.99)
        thread('Oat',(-16.15,s*10+1.21,7),(-16.15,s*10+1.21,12.81),.095,1.)
        thread('Oat',(-16.15,s*10-1.21,7),(-16.15,s*10-1.21,12.81),.095,1.)
    pad('Hide',(-15.27,0,11.86),(1.37,10.41,6.66),.52)
    for s in (-1,1):
        pad('Oat',(-16,1.29*s,11.86),(.21,1.04,3.51),.09)
    g.save('Pack')

def canopy():
    # Twelve gores from cream stationery. Alternating ridge/valley creases
    # catch the skylight and the scalloped hem tensions each suspension line.
    count = 12
    def point(k,u,v):
        a = tau*(k+u+.5)/count
        r = (144+4*sin(pi*u))*v
        ripple = 1-abs(2*u-1)
        z = 230-25*v-60*v**3 + (13*v**2+4*v)*ripple
        z += (.91*cos(4*a)+1.8*sin(3*a))*v
        return Vector((r*cos(a),r*sin(a),z))
    for k in range(count):
        for i in range(2):
            u=i*.5
            for j in range(4):
                v,w = j*.25,(j+1)*.25
                quad = [point(k,u,v),point(k,u,w),point(k,u+.5,w),point(k,u+.5,v)]
                index = [[0,1,2]] if not j else [[0,1,2],[0,2,3]]
                g.add('Leaf' if (j+k+i)%5 else 'Fold',quad,index,False)
        hem = [point(k,u,1) for u in (0,.5,1)]
        sweep('Reed',hem,1.01)
        edge = [point(k,0,j/4) for j in range(5)]
        sweep('Fold',edge,.89)
        # Kraft tape takes the load around the punched-through eyelet.
        patch = [point(k,-.076,.93),point(k,-.076,1),point(k,.076,1),point(k,.076,.93)]
        patch = [p+Vector((0,0,1.48)) for p in patch]
        g.add('Reed',patch,[(0,1,2),(0,2,3)],False)
        anchor = edge[-1]-Vector((0,0,1.85))
        ring('Honey',anchor,2.49,.72,ry,n=17)
        s = 1 if anchor.y>0 else -1
        end = Vector((0,s*44,8))
        sweep('Twine',[anchor,anchor+Vector((0,0,-3)),end],.79,7)
        sweep('Reed',[anchor+Vector((0,0,-2)),anchor.lerp(end,.058)],1.24,8)
    for s in (-1,1):
        contour('Honey',(0,s*44,7.2),7.2,11,2.35,.99,rz)
        pad('Hide',(0,s*44,1.33),(8.41,2.19,4.74),1.05)
    g.save('Chute')

def folded():
    for i in range(7):
        tilt = Matrix.Rotation((i-3)*.019,3,'X')
        pad('Leaf' if i%2 else 'Fold',((i-3)*1.21,.47*sin(i),0),(1.24,36,22.96),.58,tilt)
    for y in (-9,9):
        for i in range(3): contour('Reed',(0,y+i*.96,0),10.81,24.58,2,.58,rz)
    contour('Twine',(0,0,2.86),37.85,10.72,2,.82,ry)
    for s in (-1,1):
        contour('Twine',(-5.83,-7.89+s*2.71,4.07),4.67,9.2,2.27,.53,Matrix.Rotation(-s*.79,3,'X'))
    g.save('Folded')

hook()
spool()
line()
lamp()
kit()
pack()
canopy()
folded()

# Store objects side by side with independent pivots. Exports above remain unshifted.
for key,xy in {'Chute':(0,210),'Hook':(-145,0),'Lamp':(-93,0),'Line':(-47,0),
               'Rope':(0,0),'Kit':(57,0),'Pack':(114,0),'Folded':(177,0)}.items():
    ob = objects[key]
    ob.location = (xy[0]/3600,xy[1]/3600,-min(v.co.z for v in ob.data.vertices))

if 'preview' not in args and 'icons' not in args:
    for image in bpy.data.images:
        if image.filepath and image.users:
            image.filepath = '//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.wm.save_as_mainfile(filepath=str(base/'Gear.blend'),compress=True)
if 'mesh' in args: print('TD meshes ready',flush=True)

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
    render_dir = base.parents[1]/'Saved'/'GearPreview' if preview else base
    render_dir.mkdir(exist_ok=True)
    sc.render.filepath = str(render_dir/('T_'+name+'.png'))
    bpy.ops.render.render(write_still=True)
    print('TD icon',name,flush=True)

bpy.ops.import_scene.fbx(filepath=str(base.parent/'Props'/'Nut.fbx'),use_image_search=False)
nut = next(o for o in bpy.context.selected_objects if o.type=='MESH')
for s in nut.material_slots: s.material = mats['Wire']
objects['Nut'] = nut
shoot('Nut',(-.25,-1,.86),-18)
shoot('Lamp',(1.24,1.21,.46),-11)
shoot('Hook',(-.44,-1,.25),35)
shoot('Chute',(-1,.32,.04),9)
shoot('Rope',(-.45,-1,.54),-7)
shoot('Kit',(-1,-.43,.34),-2)
shoot('Pack',(-1,-.47,.27),-1)
