"""Tiny Disaster Pop · isolated Unreal Editor 5.9 PythonScript commandlet."""
import json
from pathlib import Path
import unreal as u

base = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Devices'
folder = '/Game/Devices'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary

lib.make_directory(folder)

def attrs(o, **kw):
    for k, v in kw.items():
        o.set_editor_property(k,v)
    return o

def ingest(path, opt=None):
    task = attrs(u.AssetImportTask(),filename=str(path),destination_path=folder,
                 automated=True,save=False,replace_existing=True,replace_existing_settings=True)
    if opt:
        attrs(task,options=opt,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, path
    out = lib.load_asset(folder+'/'+path.stem)
    assert out, path
    return out

for name in ['Monitor','Board','Key','Remote','Button','SwitchFrame','Rocker','Volume','Hall','PortalShell']:
    opt = attrs(u.FbxImportUI(),automated_import_should_detect_type=False,
                mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,
                import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    attrs(opt.get_editor_property('static_mesh_import_data'),combine_meshes=True,
          auto_generate_collision=False,generate_lightmap_u_vs=False,
          build_nanite=(name=="PortalShell"),remove_degenerates=True,import_uniform_scale=36.,convert_scene=True,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh = ingest(base/('SM_'+name+'.fbx'),opt)
    slots = list(mesh.get_editor_property('static_materials'))
    assert slots,name
    for i,slot in enumerate(slots):
        label = str(slot.get_editor_property('material_slot_name')).split('.')[0]
        if label=='Leaf_001': label='Leaf'
        slots[i] = attrs(slot.copy(),material_interface=lib.load_asset(("/Game/Surfaces/M_" if name=="PortalShell" else "/Game/Gear/M_Gear_")+label))
    attrs(mesh,static_materials=slots)
    assert all(m.material_interface for m in slots)
    extent,origin = mesh.get_bounds().box_extent,mesh.get_bounds().origin
    dims = (extent.x*2,extent.y*2,extent.z*2)
    print('DEVICES',name,dims,origin)
    assert lib.save_loaded_asset(mesh,False)

# One unlit, two-sided vertex colour material for the display and key legends.
matpath=folder+'/M_Display'
if lib.does_asset_exist(matpath):
    mat=lib.load_asset(matpath)
    mel.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset('M_Display',folder,u.Material,u.MaterialFactoryNew())
attrs(mat,two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
src=mel.create_material_expression(mat,u.MaterialExpressionVertexColor,-510,0)
boost=attrs(mel.create_material_expression(mat,u.MaterialExpressionMultiply,-270,0),const_b=1.85)
assert mel.connect_material_expressions(src,'',boost,'A')
assert mel.connect_material_property(boost,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.save_loaded_asset(mat,False)
print('TD_DEVICES_IMPORTED')
