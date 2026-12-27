"""Blender 4.0: blender -b --factory-startup -P generate.py

A 100 mm, periodic loop-pile sample for ISM. Place at the rug surface.
Dimensions are in millimetres until the final mesh is created.
"""
from pathlib import Path
from random import Random
from math import cos, sin, pi, tau, sqrt
from itertools import product

import bpy
from mathutils import Vector

bpy.ops.wm.read_factory_settings(use_empty=True)
rng = Random(67238)
width = 100.0
edge = width / 2
verts, faces, texcoords, shading, materials = [], [], [], [], []
index = {}
up = Vector((0., 0., 1.))


def split(poly, axis, sign):
    """Clip to the tile. Preserve UVs and yarn normals across each seam."""
    out = []
    prev = poly[-1]
    a = edge - sign * prev[0][axis]
    for node in poly:
        b = edge - sign * node[0][axis]
        if (a < 0.) != (b < 0.):
            t = a / (a - b)
            hit = tuple(x.lerp(y, t) for x, y in zip(prev, node))
            hit[0][axis] = edge * sign
            out.append(hit)
        if b >= 0.:
            out.append(node)
        a, prev = b, node
    return out


def tri(nodes, slot):
    # A facet crossing a border reappears on the far side. Clip triangles,
    # not whole loops, to preserve exactly the same surface on either side.
    offsets = [[0.], [0.]]
    for axis in range(2):
        if any(node[0][axis] > edge for node in nodes):
            offsets[axis].append(-width)
        if any(node[0][axis] < -edge for node in nodes):
            offsets[axis].append(width)
    for dx, dy in product(*offsets):
        shift = Vector((dx, dy, 0.))
        poly = [(p + shift, uv, normal) for p, uv, normal in nodes]
        for axis, sign in ((0, 1), (0, -1), (1, 1), (1, -1)):
            poly = split(poly, axis, sign)
            if len(poly) < 3:
                break
        for i in range(1, len(poly) - 1):
            points = (poly[0], poly[i], poly[i + 1])
            a, b, c = [n[0] for n in points]
            if (b - a).cross(c - a).length < 1.e-7:
                continue
            face = []
            for p, uv, normal in points:
                key = tuple(round(v, 5) for v in p)
                if key not in index:
                    index[key] = len(verts)
                    verts.append(tuple(v * .001 for v in key))
                face.append(index[key])
            if len(set(face)) == 3:
                faces.append(tuple(face))
                texcoords.extend(tuple(uv * .001) for _, uv, _ in points)
                shading.extend(tuple(n.normalized()) for _, _, n in points)
                materials.append(slot)


def stitch(x, y, angle, slot):
    # Low, interlocking arcs, with a sideways curl and a slight lean.
    along = Vector((cos(angle), sin(angle), 0.))
    side = up.cross(along)
    root = Vector((x, y, 0.))
    spread = rng.uniform(1.85, 2.85)
    rise = rng.triangular(1.18, 2.8, 2.04)
    minor = rng.uniform(.33, .46) * rise
    major = rng.uniform(1.18, 1.95)
    lift = rise - minor
    curl = rng.uniform(-1.65, 1.65)
    lean = rng.uniform(-.68, .68)
    u0, v0 = rng.uniform(.0, 85.), rng.uniform(.0, 85.)
    rings = []
    length = 0.
    prev = root
    for j in range(5):
        t = pi * j / 4
        c, s = cos(t), sin(t)
        p = root + along * (-spread * c + lean * s * s) + side * (curl * s * s) + up * (lift * s)
        if j:
            length += (p - prev).length
        prev = p
        tangent = (along * (spread * s + lean * 2 * s * c) +
                   side * (curl * 2 * s * c) + up * (lift * c)).normalized()
        normal = tangent.cross(side).normalized()
        across = normal.cross(tangent)
        ring = []
        for k in range(4):
            a = tau * k / 3
            direction = normal * cos(a) + across * sin(a)
            pt = p + normal * (minor * cos(a)) + across * (major * sin(a))
            # The tuft roots meet the top face of the rug backing.
            pt.z = min(2.8,max(.0,pt.z))
            if j in (0, 4):
                pt.z = 0.
            ring.append((pt, Vector((u0 + length, v0 + a * (minor + major) * .5)), direction))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for k in range(3):
            tri((a[k], b[k], b[k+1]), slot)
            tri((a[k], b[k+1], a[k+1]), slot)


rows = 18
spacing = width / rows
for j in range(rows):
    for i in range(rows):
        x = spacing * (i + .25 + .5 * (j % 2) + rng.uniform(-.33,.33)) - edge
        y = spacing * (j + .5 + rng.uniform(-.34,.34)) - edge
        nap = .58 * sin(tau * (2*x+y)/width) + .43 * cos(tau * (x-3*y)/width)
        direction = nap + rng.gauss(0., .68) + .12 * ((j % 2) * 2 - 1)
        slot = rng.choices((0,1,2), weights=(23,55,22))[0]
        stitch(x, y, direction, slot)

mesh = bpy.data.meshes.new('Loops')
mesh.from_pydata(verts, [], faces)
mesh.update()
assert not mesh.validate(), 'Invalid pile geometry'
assert 5000 <= len(faces) <= 9000
for name, color in [('PileShadow', (.19,.15,.13,1)), ('PileMid', (.35,.29,.26,1)),
                    ('PileLight', (.48,.42,.36,1))]:
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    mat.roughness = .95
    mesh.materials.append(mat)
uv_layer = mesh.uv_layers.new(name='Metres')
for i, coord in enumerate(texcoords):
    uv_layer.data[i].uv = coord
for face, slot in zip(mesh.polygons, materials):
    face.material_index = slot
    face.use_smooth = True
mesh.use_auto_smooth = True
mesh.normals_split_custom_set(shading)
obj = bpy.data.objects.new('Loops',mesh)
bpy.context.collection.objects.link(obj)
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
bpy.context.view_layer.update()
for axis in (0,1):
    assert abs(obj.dimensions[axis] - .10) < 1e-6
    seam = [{(round(p[1-axis], 7),round(p[2], 7)) for p in verts
             if abs(p[axis]-s*.05)<1e-8} for s in (-1,1)]
    assert seam[0] == seam[1], (axis, seam[0] ^ seam[1])
assert .0024 < obj.dimensions.z < .002801, obj.dimensions
print('Loop pile', obj.dimensions, len(faces),'triangles',len(verts),'verts')
bpy.ops.export_scene.fbx(filepath=str(Path(__file__).resolve().with_name('Loops.fbx')),
                         object_types={'MESH'}, use_selection=True, use_mesh_modifiers=True,
                         bake_anim=False, axis_forward='-Y', axis_up='Z', apply_unit_scale=True,
                         mesh_smooth_type='FACE', use_triangles=True, add_leaf_bones=False)\n