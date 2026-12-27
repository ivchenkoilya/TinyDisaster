"""Concave projection around the window. Photograph by Greg Zaal, see ASSET_LICENSES.md."""
from pathlib import Path
from math import pi,sin,cos
import bpy
root=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
v=[]; uv=[]; faces=[]
n=128
for j in range(61):
    el=-.34+j*.029
    for i in range(n+1):
        lon=(i/n-.5)*pi
        v.append((10*sin(lon)*cos(el),1.72+10*cos(lon)*cos(el),-.44+10*sin(el)))
        uv.append((.556+lon/(2*pi),.505+el/pi))
        if i*j:
            k=len(v)-1
            faces.append((k-n-2,k-n-1,k,k-1))
m=bpy.data.meshes.new('Park')
m.from_pydata(v,[],faces)
m.update()
layer=m.uv_layers.new(name='Panorama')
for loop in m.loops:layer.data[loop.index].uv=uv[loop.vertex_index]
m.materials.append(bpy.data.materials.new('Courtyard'))
ob=bpy.data.objects.new('Park',m)
bpy.context.collection.objects.link(ob)
bpy.ops.export_scene.fbx(filepath=str(root/'Park.fbx'),object_types={'MESH'},bake_anim=False,
   axis_forward='-Y',axis_up='Z',apply_unit_scale=True,mesh_smooth_type='FACE',use_triangles=True)
