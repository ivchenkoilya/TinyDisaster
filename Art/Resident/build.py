"""Blender 4.0. Source, license, rebuild instructions in SOURCES.md."""
import bpy
import hashlib
import math
import sys
from pathlib import Path

import numpy as np
from mathutils import Quaternion, Vector, Matrix

D = Path(__file__).resolve().parent
src = Path(sys.argv[sys.argv.index('--') + 1])
assert hashlib.sha256(src.read_bytes()).hexdigest() == 'fd28741177f5dda9942aa444b3035d11d07d80f7b70044445ececb1586d98d5f'
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(src))
bpy.data.objects.remove(bpy.data.objects['Icosphere'], do_unlink=True)
rig = bpy.data.objects['Armature']
body = bpy.data.objects['char1']
scene = bpy.context.scene
view = bpy.context.view_layer
bones = list(rig.data.bones)
anchors = {b.name: b.head_local.copy() for b in bones}


def export_textures():
    for source, suffix in [('rig_normal', 'N'), ('rig_basecolor', 'D'), ('rig_metallic-rig_roughness', 'ORM')]:
        texture = bpy.data.images[source]
        if suffix == 'N':
            pixels = np.empty(texture.size[0]*texture.size[1]*4, dtype=np.float32)
            texture.pixels.foreach_get(pixels)
            pixels[1::4] = 1.-pixels[1::4]  # OpenGL to DirectX
            texture.pixels.foreach_set(pixels)
        texture.filepath_raw = str(D/f'T_Resident_{suffix}.png')
        texture.file_format = 'PNG'
        texture.save()


def floor_z():
    obj = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
    coords = np.empty(len(obj.data.vertices)*3, dtype=np.float32)
    obj.data.vertices.foreach_get('co', coords)
    return float(coords[2::3].min())


def frame(loc, qs):
    # Source +X is the character's left. Convert offsets into UE actor space.
    def encode(q):
        return '{%d,%d,%d,%d}' % tuple(round(v*32767) for v in (q.y, q.x, -q.z, q.w))
    return '{%d,%d,%d,{%s}}' % (
        round(-loc.y*100), round(-loc.x*100), round(loc.z*100), ','.join(encode(qs[b.name]) for b in bones))


def walk(i):
    scene.frame_set(i)
    qs = {b.name: (rig.pose.bones[b.name].matrix @ b.matrix_local.inverted()).to_quaternion().normalized()
          for b in bones}
    loc = rig.pose.bones['Hips'].matrix.translation.copy()
    loc.x -= 1.6
    loc.y += 4.2
    loc.z -= floor_z()
    return frame(loc,qs)


def pose(mode):
    qs = {b.name: Quaternion() for b in bones}
    sit = mode in ['Sofa', 'TV', 'Desk']
    # Contact height is measured from the floor to the hip pivot, above the cushion.
    height, lean, hip, head = {
        'Idle': (97.5,2,0,-3), 'Sofa': (60.5,-13,-4,11), 'TV': (60.5,-6,0,-3),
        'Desk': (62.5,19,4,11), 'Switch': (96.,16,6,15), 'Pick': (73.,61,34,42),
        'Clean': (85.,42,22,35), 'Look': (96.,10,3,31), 'Carry': (97.5,-4,-2,11)
    }[mode]
    center = Vector((0, 8 if mode=='Pick' else 5 if mode=='Clean' else 0, height))

    def tilt(name, angle):
        qs[name] = Quaternion((1,0,0), math.radians(angle))

    def solve(a, b, c, reach, pole):
        v1, v2 = anchors[b]-anchors[a], anchors[c]-anchors[b]
        u = reach.normalized()
        d = min(v1.length+v2.length-.08, max(abs(v1.length-v2.length)+.2,reach.length))
        along = (v1.length_squared-v2.length_squared+d*d)/(2*d)
        bend = Vector(pole)
        axis = (bend-bend.project(u)).normalized()
        first = u*along+axis*math.sqrt(max(0, v1.length_squared-along*along))
        qs[a] = v1.rotation_difference(first)
        qs[b] = v2.rotation_difference(u*d-first)

    tilt('Hips',hip)
    for b in ['Spine02','Spine01','Spine','LeftShoulder','RightShoulder','neck']:
        tilt(b,lean)
    tilt('Head',head)

    def location(name):
        bone = rig.data.bones[name]
        if not bone.parent:
            return center.copy()
        parent = bone.parent.name
        return location(parent) + qs[parent] @ (anchors[name]-anchors[parent])

    for s, side in [(1,'Left'),(-1,'Right')]:
        thigh, shin, foot = [side+name for name in ('UpLeg','Leg','Foot')]
        step = 4*s
        if sit:
            step = (44 if mode=='Desk' else 52)+5*s
        if mode in ('Clean','Pick'):
            step = 4-12*s
        ankle = Vector((s*(16.5 if sit else 13),-step,anchors[foot].z))
        solve(thigh,shin,foot,ankle-location(thigh),(s*.11,-1,0))

        arm, elbow, wrist = [side+name for name in ('Arm','ForeArm','Hand')]
        shoulder = location(arm)
        targets = {
            'Idle': shoulder+Vector((s*5,-4,-50)),
            'TV': Vector((s*19,-29,65 if s==1 else 68)),
            'Sofa': Vector((s*28,-12,61)),
            'Desk': Vector((s*13,-50 if s==1 else -52,81.4)),
            'Switch': Vector((s*16,-53,119)) if s<0 else shoulder+Vector((s*6,3,-49)),
            'Pick': Vector((s*14,-42,47)) if s<0 else Vector((s*22,-22,65)),
            'Clean': Vector((s*18,-49,77)) if s<0 else Vector((s*17,-24,77)),
            'Look': shoulder+Vector((s*7,-10,-48)),
            'Carry': Vector((s*20,-33,105))
        }
        solve(arm,elbow,wrist,targets[mode]-shoulder,(s*.42,.7,-1))
        qs[wrist] = qs[elbow]
        if mode in ('TV','Desk','Sofa','Carry'):
            palm = Vector((-.15*s,-1,-.26 if mode!='Desk' else -.1))
            qs[wrist] = Vector((s*.5,-.10,-.87)).rotation_difference(palm)

    # Validate each generated pose against the skinned sole, then bake its offset.
    for b in bones:
        m = qs[b.name].to_matrix().to_4x4() @ b.matrix_local
        m.translation = location(b.name)
        rig.pose.bones[b.name].matrix = m
        view.update()
    floor = floor_z()
    print('POSE',mode,'floor adjustment',floor,'ankle',location('LeftFoot'))
    center.z -= floor
    return frame(center,qs)


rig.animation_data_clear()
rig.animation_data_create()
rig.data.pose_position = 'POSE'
view.update()
with (D/'ResidentPose.inl').open('w', encoding='utf8', newline='\n') as out:
    print('// Generated by Art/Resident/build.py from CC0 source data. See SOURCES.md.',file=out)
    print('constexpr int32 Count = %d;' % len(bones),file=out)
    print('const FName Names[] = {%s};' % ','.join('TEXT("%s")'%b.name for b in bones),file=out)
    print('struct FKey { int16 X, Y, Z; int16 Q[Count][4]; };', file=out)
    rig.animation_data.action = bpy.data.actions["walk_Armature"]
    print('constexpr FKey Walk[] = {',file=out)
    for i in range(25):
        print(walk(i)+',',file=out)
    print('};',file=out)
    rig.animation_data_clear()
    for mode in ['Idle','Sofa','TV','Desk','Switch','Pick','Clean','Look','Carry']:
        print('constexpr FKey %s = %s;' % (mode,pose(mode)), file=out)

if '--motion-only' in sys.argv:
    sys.exit(0)

export_textures()
rig.data.pose_position = 'REST'
view.update()
view.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
for b in rig.data.edit_bones:
    b.length = max(1, b.length*.01)
# Add two independent hem joints. Preserve most of the base skin weighting
# and reserve only a small envelope around the bottom of the T-shirt.
for s, side in ((1,'Left'),(-1,'Right')):
    b = rig.data.edit_bones.new(side+'Hem')
    b.head = (s*10,3,114)
    b.tail = (s*10,3,91)
    b.parent = rig.data.edit_bones['Spine02']
bpy.ops.object.mode_set(mode='OBJECT')
for p in rig.pose.bones:
    p.matrix_basis = Matrix.Identity(4)
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
rig.scale = (1,1,1)
body.data.materials.clear()
body.name = 'SK_Resident'
view.objects.active = body
bpy.ops.object.select_all(action='DESELECT')
body.select_set(True)
rig.select_set(True)
view.update()
decimate = body.modifiers.new('Game mesh','DECIMATE')
decimate.ratio = .39
decimate.use_collapse_triangulate = True
bpy.ops.object.modifier_move_to_index(modifier=decimate.name,index=0)
bpy.ops.object.modifier_apply(modifier=decimate.name)
groups = [body.vertex_groups.new(name=side+'Hem') for side in ('Left','Right')]
for v in body.data.vertices:
    x,y,z = v.co
    if abs(x)>23 or abs(z-98)>9 or y< -15 or y>20:
        continue
    strength = .27*max(0,1-abs(z-98)/9)*max(0,1-max(0,abs(x)-18)/5)
    if strength>.02:
        for item in v.groups:
            item.weight *= 1-strength
        groups[0 if x>0 else 1].add([v.index],strength,'REPLACE')
view.update()
assert abs(body.dimensions.z-178.)<.6, body.dimensions
if 'blender_mcp' in sys.modules:
    from blender_mcp import BlenderMCPServer
    info = BlenderMCPServer().get_object_info(body.name)
    print('Blender MCP geometry audit',info['mesh'])
    assert 100000 < info['mesh']['polygons'] < 130000
print('REST DIM',body.dimensions,len(body.data.polygons))
bpy.ops.export_scene.fbx(filepath=str(D/'SK_Resident.fbx'), use_selection=True, object_types={'MESH','ARMATURE'},
    bake_anim=False, use_armature_deform_only=False,add_leaf_bones=False,mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z')
