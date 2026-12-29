"""Opponent thumb and grip shapes for the original CC0 resident. Units cm."""
from pathlib import Path
from math import sin, cos
import bpy, sys
from mathutils import Vector

if not bpy.app.background:
    raise RuntimeError('Run in a separate background Blender process')
root = Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
bpy.ops.import_scene.fbx(filepath=str(root/'SK_Resident.fbx'), use_anim=False)
rig = next(o for o in scene.objects if o.type == 'ARMATURE')
body = next(o for o in scene.objects if o.type == 'MESH')
rig.data.pose_position = 'REST'
bpy.context.view_layer.update()

assert 177. < body.dimensions.z < 179.
service = '--service' in sys.argv
body.name = 'SK_ResidentService' if service else 'SK_ResidentHands'
body.shape_key_add(name='Basis', from_mix=False)
wrist = rig.matrix_world @ rig.data.bones['RightHand'].head_local
idx = body.vertex_groups['RightHand'].index
inverse = body.matrix_world.inverted()

def ease(low, high, v):
    f = min(1., max(0., (v-low)/(high-low)))
    return f*f*(3.-2.*f)

# The right hand, viewed edge-on. Fingers rest below the object and the
# thumb opposes from above. The book extends to the right of the spine.
def grip(d, book):
    x, y, z = -d.z-11.5, -d.y, d.x+3.5
    thumb = ease(2.35,4.5,y)*ease(-4.4,-2.9,d.x)
    top = 1.8 if book else 2.45
    bottom = -1.8 if book else 0.
    edge = 0. if book else -2.68
    # Ease the thumb around the binding, spreading it away from the index.
    f = ease(-8.,-.6,x)
    thumb_tip = Vector((x+1.8*f, y-1.15*f*f, top+.95+.72*(z-2.25)))
    thumb_tip.z = max(thumb_tip.z,top+.08+.14*z)
    thumb_tip = Vector((x,y,z)).lerp(thumb_tip,f)
    # Preserve a rounded profile on the finger pads. A shallow concave arc
    # narrows the grip around the ABS case as the fingers wrap its far edge.
    h = z+1.72
    shape = Vector((x,y,bottom-1.10+.72*h))
    if not book and x>1.82:
        r = 2.33
        a = (x-1.82)/r
        shape.x = 1.82+(r-.72*h)*sin(a)
        shape.z = bottom-1.10+r-(r-.72*h)*cos(a)
    shape.y -= y*.06*ease(0.,6.,x)
    shape = Vector((x,y,z)).lerp(shape,ease(-7.8,edge-.4,x))
    shape = shape.lerp(thumb_tip,thumb)
    # Keep solids outside the grip rather than cutting through fingertips.
    if shape.x>edge-.35 and (book or shape.x<3.04):
        amount = ease(edge-.35,edge,shape.x)
        if not book:
            amount *= 1.-ease(2.68,3.04,shape.x)
        low = bottom-.03-.13*max(0.,.75-h)
        high = top+.03+.13*max(0.,z-1.)
        limit = max(shape.z, high) if thumb>.55 else min(shape.z, low)
        shape.z += (limit-shape.z)*amount
    return Vector((shape.z-3.5,-shape.y,-shape.x-11.5))

for book, label in [(False,'HoldRemote'),(True,'HoldVolume')]:
    shape = body.shape_key_add(name=label,from_mix=False)
    changed = 0
    for v in body.data.vertices:
        weight = next((g.weight for g in v.groups if g.group==idx),0.)
        if weight<.01:
            continue
        d = body.matrix_world @ v.co-wrist
        target = d.lerp(grip(d,book),ease(.05,.8,weight))
        if (target-d).length<.001:
            continue
        shape.data[v.index].co = inverse @ (wrist+target)
        changed += 1
    # Relax the web where the opposable thumb shares skin with the index.
    # Work only on the local one-ring neighbourhood of overstretched edges.
    links = {}
    for e in body.data.edges:
        a,b = e.vertices
        if max((body.data.vertices[k].co-wrist).z for k in (a,b))>-4.:
            continue
        links.setdefault(a,set()).add(b)
        links.setdefault(b,set()).add(a)
    spikes = {a for a,ns in links.items() if any((shape.data[a].co-shape.data[b].co).length>max(1.05,1.65*(body.data.vertices[a].co-body.data.vertices[b].co).length) for b in ns)}
    patch = spikes.union(*(links[i] for i in spikes))
    for step in range(9):
        means = {i:sum((shape.data[j].co for j in links[i]),Vector())/len(links[i]) for i in patch}
        for i,mean in means.items():
            shape.data[i].co = shape.data[i].co.lerp(mean,.48 if i in spikes else .18)
    assert changed>2300
    print(label, changed, 'affected vertices')
    shape.value = 0.

if service:
    # Generate a third pose without touching either approved living-room
    # shape. Keep split UV islands, but give coincident vertices one shared
    # motion around the thumb web. Relax the ring around each repaired seam.
    remote = body.data.shape_keys.key_blocks['HoldRemote']
    target = body.shape_key_add(name='HoldService',from_mix=False)
    copies = {}
    for v in body.data.vertices:
        i = v.index
        target.data[i].co = remote.data[i].co
        if any(item.group==idx and item.weight>.03 for item in v.groups):
            copies.setdefault(tuple(round(x,4) for x in v.co),[]).append(i)
    groups = [ids for ids in copies.values() if len(ids)>1]
    def maximum_gap(points):
        return max((points[ids[0]].co-points[j].co).length for ids in groups for j in ids[1:])
    before = maximum_gap(target.data)
    seam = set()
    for ids in groups:
        if any((target.data[ids[0]].co-target.data[i].co).length>.002 for i in ids):
            seam.update(ids)
    active = seam.union(*(links.get(i,set()) for i in seam))
    for step in range(5):
        for ids in groups:
            if not any(i in active for i in ids):
                continue
            avg = sum((target.data[i].co for i in ids),Vector())/len(ids)
            for i in ids:
                target.data[i].co = avg
                active.add(i)
        if step<4:
            means = {i:sum((target.data[j].co for j in links[i]),Vector())/len(links[i]) for i in active if i in links}
            for i,p in means.items():
                target.data[i].co = target.data[i].co.lerp(p,.35 if i in seam else .15)
    after = maximum_gap(target.data)
    print('TD_SERVICE_HAND',len(seam),'seam vertices, max split cm',before,after)
    assert before>.5 and after<.01
    target.value = 0.

bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
body.select_set(True)
bpy.context.view_layer.objects.active=body
destination = root.parent/'Service'/'SK_ResidentService.fbx' if service else root/'SK_ResidentHands.fbx'
bpy.ops.export_scene.fbx(filepath=str(destination),use_selection=True,
    object_types={'MESH','ARMATURE'},bake_anim=False,use_mesh_modifiers=False,
    use_armature_deform_only=False,add_leaf_bones=False,mesh_smooth_type='FACE',
    axis_forward='-Y',axis_up='Z')
