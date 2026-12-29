"""Kitchen service set. Use the legacy FBX commandlet flags from ImportGear.py."""
from pathlib import Path
import unreal as u

source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Service'
folder = '/Game/KitchenService'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lib.make_directory(folder)

def attrs(o, **kw):
    for k, v in kw.items():
        o.set_editor_property(k, v)
    return o

sizes = {'Ramekin':(814,585,238),'Pudding':(476,476,131),
         'Teaspoon':(656,148,74),'TeaCloth':(600,429,81)}
for name, expected in sizes.items():
    path = source/('SM_'+name+'.fbx')
    opt = attrs(u.FbxImportUI(), automated_import_should_detect_type=False,
                mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,
                import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    attrs(opt.get_editor_property('static_mesh_import_data'),combine_meshes=True,
          auto_generate_collision=False,generate_lightmap_u_vs=False,build_nanite=False,
          remove_degenerates=True,import_uniform_scale=36.,convert_scene=True,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task = attrs(u.AssetImportTask(),filename=str(path),destination_path=folder,options=opt,
                 automated=True,save=False,replace_existing=True,replace_existing_settings=True,
                 factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, path
    mesh = lib.load_asset(folder+'/'+path.stem)
    slots = list(mesh.get_editor_property('static_materials'))
    assert slots, path
    for i,slot in enumerate(slots):
        label = str(slot.get_editor_property('material_slot_name')).split('.')[0]
        mat = lib.load_asset('/Game/Gear/M_Gear_'+label)
        assert mat, label
        slots[i] = attrs(slot.copy(),material_interface=mat)
    attrs(mesh,static_materials=slots)
    e = mesh.get_bounds().box_extent
    dims = (e.x*2,e.y*2,e.z*2)
    assert max(abs(a-b) for a,b in zip(dims,expected)) < 1., (name,dims)
    assert lib.save_loaded_asset(mesh,False),name
    print('TD_SERVICE',name,dims)
print('TD_SERVICE_OK')
