"""Blender 4.0 --background --factory-startup --python tailor.py
Bake garment selectors from the shipped explorer rig, without a mesh reimport.
"""
from pathlib import Path

import bpy
import numpy as np

if not bpy.app.background:
    raise RuntimeError("Use a separate Blender background process")

folder = Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(folder / 'SK_Explorer.fbx'))
mesh = bpy.data.objects['SK_Explorer'].data
mesh.calc_loop_triangles()
loops = np.empty(3 * len(mesh.loop_triangles), np.int32)
mesh.loop_triangles.foreach_get('loops', loops)
uv = np.empty(2 * len(mesh.loops), np.float32)
mesh.uv_layers.active.data.foreach_get('uv', uv)
index = np.empty(len(mesh.loops), np.int32)
mesh.loops.foreach_get('vertex_index', index)
xyz = np.empty(3 * len(mesh.vertices), np.float32)
mesh.vertices.foreach_get('co', xyz)
triangles = xyz.reshape(-1, 3)[index[loops]].reshape(-1, 3, 3)

# Sample barycentric points on each triangle so the dye follows skinning.
# The cap and hardware already have dedicated atlas regions (explorer_gear.py).
size = 1024
atlas = uv.reshape(-1, 2)[loops].reshape(-1, 3, 2) * size
span = np.max(np.ptp(atlas, axis=1), axis=1)
cloth = np.zeros((size, size), dtype=np.uint8)
for n in (2, 4, 8, 16, 32, 64, 128, 256, 512, 1024):
    ids = np.flatnonzero((span <= n) & ((n == 2) | (span > n // 2)))
    if not len(ids):
        continue
    weights = np.array([(i/n, j/n, 1 - (i+j)/n)
                        for i in range(n+1) for j in range(n+1-i)], np.float32)
    for group in np.array_split(ids, 1 + len(ids)*len(weights)//500000):
        x, y, z = (weights @ triangles[group]).reshape(-1, 3).T
        u, v = (weights @ atlas[group]).reshape(-1, 2).astype(int).clip(0, size-1).T
        cloth[v, u] = np.where((y > 11) & (z > 107) & (np.abs(x) < 21), 2, 1)

# Leave a gutter between adjacent islands before generating mips.
for _ in range(4):
    vertical = np.maximum(np.roll(cloth, 1, 0), np.roll(cloth, -1, 0))
    lateral = np.maximum(np.roll(cloth, 1, 1), np.roll(cloth, -1, 1))
    cloth = np.where(cloth, cloth, np.maximum(vertical, lateral))
pixels = np.zeros((size, size, 4), dtype=np.float32)
pixels[:, :, 3] = 1
pixels[:864, :, 0] = cloth[:864] == 2
pixels[864:, :160, 1] = 1       # Cap
pixels[864:, 160:352, 2] = 1    # Straps, ladder locks and patch
assert pixels[:, :, 0].sum() > 10000
image = bpy.data.images.new('T_Threads', size, size, alpha=False, is_data=True)
image.pixels.foreach_set(pixels.ravel())
image.file_format = 'PNG'
image.filepath_raw = str(folder / 'T_Threads.png')
image.save()
print("TD_TAILOR_OK mask coverage", pixels[:, :, :3].mean(axis=(0, 1)))
