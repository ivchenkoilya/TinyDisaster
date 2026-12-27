"""Fit Grab3D's CC0 baseball cap to the Hiker, skin the pack hardware,
and keep the entire character in one material slot (one draw per pass)."""
import bpy
import numpy as np
from mathutils import Vector, kdtree
from pathlib import Path
import hashlib

PAD = 320
# Atlas swatches are in display sRGB. Materials: waxed canvas, gunmetal,
# vegetable-tanned leather, brass, embroidered off-white, stitched edge.
SWATCHES = [(.19,.16,.14),(.32,.30,.27),(.36,.21,.12),(.77,.56,.31),(.88,.79,.59),(.52,.41,.30)]
CAPS = [(.84,.69,.50),(.24,.37,.40),(.37,.38,.39),(.56,.25,.19)]

def load_cap(path):
    expected='949a3a8d68225dc5eb1767714761981e87f32908b9da47066a650ca778c82e82'
    assert hashlib.sha256(path.read_bytes()).hexdigest()==expected, path
    bpy.ops.import_scene.gltf(filepath=str(path))
    return bpy.data.objects['baseball-cap_body']

def atlas(tex, cap_tex, style=None):
    n=tex.size[0]
    # Downsample only the shorter axis. Borders avoid leaks between assets on mips.
    tmp=tex.copy()
    raw=np.empty(n*n*4,dtype=np.float32)
    tex.pixels.foreach_get(raw)
    tmp.pixels.foreach_set(raw)
    tmp.scale(n,n-PAD-8)
    raw=raw.reshape(n,n,4)
    tmp.pixels.foreach_get(raw[:n-PAD-8].ravel())
    bpy.data.images.remove(tmp)
    raw[n-PAD-8:n-PAD]=raw[n-PAD-9]
    src=bpy.data.images[cap_tex]
    src.scale(PAD-16,PAD-16)
    small=np.empty((PAD-16,PAD-16,4),dtype=np.float32)
    src.pixels.foreach_get(small.ravel())
    if style is None:
        small[:,:,1]=1-small[:,:,1]
        raw[n-PAD:,:,:3]=(.5,.5,1.)
    else:
        small[:,:,:3]=small[:,:,:3].mean(axis=2,keepdims=True)*CAPS[style]
        raw[n-PAD:,:,:3]=(.20,.17,.13)
        for i,shade in enumerate(SWATCHES):
            raw[n-PAD:,PAD+128*i:PAD+128*(i+1),:3]=shade
    raw[n-PAD:,:,3]=1
    raw[n-PAD:,:PAD]=np.pad(small,((8,8),(8,8),(0,0)),mode='edge')
    tex.pixels.foreach_set(raw.ravel())

def fit_gear(body,rig,cap):
    n=2048
    for loop in body.data.uv_layers.active.data:
        loop.uv.y *= (n-PAD-8)/n
    for loop in cap.data.uv_layers.active.data:
        loop.uv=(loop.uv.x*(PAD-16)+8)/n,(loop.uv.y*(PAD-16)+n-PAD+8)/n
    # Pull the stray spikes of the source haircut inside the crown.
    for v in body.data.vertices:
        if v.co.z>166:
            k=min(1.,(v.co.z-166)/5)
            v.co.x*=1-.16*k
            v.co.y=-7.8+(v.co.y+7.8)*(1-.18*k)
            v.co.z-=k*1.9
    transform=cap.matrix_world.copy()
    cap.parent=None
    cap.matrix_world.identity()
    for v in cap.data.vertices:
        x,y,z=transform@v.co
        v.co=(x*115,y*122-12.6,166.4+z*110-.045*(y*122-4.8))
    cap.data.materials.clear()
    cap.vertex_groups.new(name='Head').add(list(range(len(cap.data.vertices))),1.0,'REPLACE')
    # Copy skin weights from the nearest point of the pack to each new
    # fastening, so the webbing follows the same bend as the source canvas.
    points=[v for v in body.data.vertices if v.co.y>14 and v.co.z>93]
    tree=kdtree.KDTree(len(points))
    for v in points: tree.insert(v.co,v.index)
    tree.balance()
    parts=[cap]
    def pad(name,loc,size,shade,radius=.1,tilt=0):
        bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
        o=bpy.context.object
        o.name=name
        o.dimensions=size
        bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
        o.rotation_euler.x=tilt
        bevel=o.modifiers.new('Eased edges','BEVEL')
        bevel.segments=3
        bevel.width=radius
        bpy.ops.object.modifier_apply(modifier=bevel.name)
        for loop in o.data.uv_layers.active.data:
            loop.uv=((PAD+32+128*shade+loop.uv.x*64)/n, (n-PAD+100+loop.uv.y*96)/n)
        parts.append(o)
    for sign in (-1,1):
        # The original scan already has molded-in stitching and zipper pulls.
        # Add compression webbing and open-frame double-bar buckles on top.
        for levels in [[(102,21.5),(106,24.1),(111,25.0),(115,26.8),(121,27.9),
                        (128,28.8),(133,29.2),(136,28.3),(139,26.6),(143,24.4),
                        (148,25.1),(153,25.2),(156,23.5),(159,20.8),(160,17.2)]]:
            verts=[]
            faces=[]
            for j,(z,y) in enumerate(levels):
                x=sign*(5.7+max(0,z-142)*.19)
                verts.extend([(x-1.2,y-.78,z),(x-1.2,y+.34,z),(x+1.2,y+.34,z),(x+1.2,y-.78,z)])
                if j:
                    for k in range(4):
                        a=j*4+k
                        b=j*4+(k+1)%4
                        faces.append((a-4,a,b,b-4))
            faces.extend([(0,1,2,3),tuple(range(len(verts)-1,len(verts)-5,-1))])
            data=bpy.data.meshes.new('Webbing')
            data.from_pydata(verts,[],faces)
            o=bpy.data.objects.new('Compression strap',data)
            bpy.context.collection.objects.link(o)
            uv=data.uv_layers.new(name='UVMap')
            for i,loop in enumerate(uv.data):
                loop.uv=((PAD+32+64*(i%4 in (1,2)))/n,(n-PAD+80+90*(i%4>1))/n)
            parts.append(o)
        for x,y,z in [(5.7,29.8,131.5),(7.3,25.8,150.6),(5.7,26.9,115.2)]:
            for dz in (-1.45,0,1.45):
                pad('Ladder lock',(x*sign,y,z+dz),(3.8,.78,.54),1,.18)
            for dx in (-1.62,1.62):
                pad('Guide',(x*sign+dx,y,z),(.56,.78,3.28),1,.18)
    pad('Leather patch',(0,27.7,125.8),(6.8,1.35,4.8),2,.32,-.12)
    for sign in (-1,1):
        pad('Trail insignia',(sign*.83,28.44,125.8),(.68,.22,2.65),4,.09)
    for part in parts[1:]:
        for v in part.data.vertices:
            _,target,_=tree.find(part.matrix_world@v.co)
            for g in body.data.vertices[target].groups:
                key=body.vertex_groups[g.group].name
                group=part.vertex_groups.get(key) or part.vertex_groups.new(name=key)
                group.add([v.index],g.weight,'REPLACE')
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts: o.select_set(True)
    body.select_set(True)
    bpy.context.view_layer.objects.active=body
    bpy.ops.object.join()
    rig.select_set(True)\n