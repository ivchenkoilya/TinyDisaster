"""Bake independent hand shape keys from the original, unchanged rest mesh.
Run in Blender 4.0 in background with --factory-startup. Scene units are cm.
"""
from pathlib import Path
from math import sin, cos
import bpy
from mathutils import Vector

if not bpy.app.background:
    raise RuntimeError('Run in a separate background Blender process')
root = Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
bpy.ops.import_scene.fbx(filepath=str(root/'SK_Explorer.fbx'), use_anim=False)
rig = next(o for o in scene.objects if o.type == 'ARMATURE')
body = next(o for o in scene.objects if o.type == 'MESH')
rig.data.pose_position = 'REST'
bpy.context.view_layer.update()
assert len(rig.data.bones) == 24 and 177 < body.dimensions.z < 185
body.name = 'SK_ExplorerGrip'
body.shape_key_add(name='Basis', from_mix=False)

def smooth(a, b, t):
    x = max(0., min(1., (t-a)/(b-a)))
    return x*x*(3.-2.*x)

def curl(point):
    # Palm coordinates measured from the right wrist. X points towards
    # the palm, negative Y towards the thumb. Mirror before and after.
    x,y,z = point
    thumb = 1.-smooth(-9.4, -8.3, y)
    if x < -2.4:
        thumb *= smooth(-3.1,-2.4,x)
    thumb *= 1.-smooth(14.9,15.8,-z)
    # The thumb opposes the other fingers and folds over the index.
    fold = smooth(6.3, 14.1, -z)
    opposed = point+Vector((3.7*fold,4.45*fold*fold,1.1*fold))
    # Roll the phalanges around the handle, preserving skin thickness
    # and arc length. The little finger knuckle starts nearer the wrist.
    row = y+4.6
    center = Vector((-3.36+.02*row*row,y,-8.7+.027*row*row))
    tangent = Vector((-.176,0,-.98439)).normalized()
    inside = Vector((-tangent.z,0,tangent.x))
    length = (point-center).dot(tangent)
    if length <= 0.:
        return point.lerp(opposed, thumb)
    thickness = (point-center).dot(inside)
    radius = 3.5-.009*row*row
    angle = length/radius
    # Constant-curvature arc gives a continuous tangent across each joint.
    end = center + tangent*((radius-thickness)*sin(angle))
    end += inside*(radius-(radius-thickness)*cos(angle))
    end.y -= row*.074*smooth(1.,7.,length)
    return end.lerp(opposed,thumb)

for name,sign in [('LeftHand',-1.), ('RightHand',1.)]:
    shape = body.shape_key_add(name='Grip'+name, from_mix=False)
    wrist = rig.matrix_world @ rig.data.bones[name].head_local
    group = body.vertex_groups[name].index
    local = body.matrix_world.inverted()
    moved = 0
    for v in body.data.vertices:
        weight = next((g.weight for g in v.groups if g.group==group),0.)
        if weight<.01:
            continue
        d = (body.matrix_world @ v.co)-wrist
        if d.z>-5.:
            continue
        point = Vector((sign*d.x,d.y,d.z))
        # The two wrist pivots on the source rig are not exact mirrors.
        # Align the knuckle rows before flexion, then restore the offset.
        shift = Vector((1.14,.75,1.18)) if sign<0 else Vector()
        hand = point.lerp(curl(point+shift)-shift,smooth(.1,.85,weight))
        if (hand-point).length < .001:
            continue
        shape.data[v.index].co = local @ (wrist+Vector((sign*hand.x,hand.y,hand.z)))
        moved += 1
    print('TD GRIP',name,moved,'vertices')
    assert 1000<moved<3000
    shape.value = 0.
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
body.select_set(True)
bpy.context.view_layer.objects.active=body
bpy.ops.export_scene.fbx(filepath=str(root/'SK_ExplorerGrip.fbx'),use_selection=True,
    object_types={'MESH','ARMATURE'},bake_anim=False,use_mesh_modifiers=False,
    use_armature_deform_only=False,add_leaf_bones=False,mesh_smooth_type='FACE',
    axis_forward='-Y',axis_up='Z')
