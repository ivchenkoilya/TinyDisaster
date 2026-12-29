"""The Hideout. Unreal 5.9 PythonScript commandlet, legacy FBX static mesh import.
Uses existing PBR materials and never opens or writes the living room map.
"""
from pathlib import Path
import unreal as u

base = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Hideout'
folder = '/Game/Hideout'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lib.make_directory(folder)

def attrs(obj,**fields):
    for key,value in fields.items():
        obj.set_editor_property(key,value)
    return obj

# Catch accidental axis changes or imported scene-unit transforms before saving.
bounds = {
    'ToolChest': (324,176,94), 'Outfitter': (239,153,290),
    'Vault': (230,32,97), 'Clinic': (169,130,299), 'AtlasBoard': (460,36,256),
    'Resizer': (225,130,199), 'Locker': (267,148,301), 'Showcase': (247,115,129),
    'Badge': (50,11,62), 'Loupe': (236,102,194), 'Switchgear': (1496,704,94),
    'Analyzer': (252,128,134), 'Gimbal': (107,15,119),
    'Energy': (221.69,99,70.24), 'CellLabel': (218,148,2.06)
}
if globals().get('only_energy',False):
    bounds={key:bounds[key] for key in ('Energy','CellLabel')}
for key,expected in bounds.items():
    path=base/('SM_'+key+'.fbx')
    options=attrs(u.FbxImportUI(),automated_import_should_detect_type=False,
                  mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
                  import_as_skeletal=False,import_mesh=True,import_materials=False,
                  import_textures=False,import_animations=False)
    attrs(options.get_editor_property('static_mesh_import_data'),combine_meshes=True,
          auto_generate_collision=False,generate_lightmap_u_vs=False,
          build_nanite=False,remove_degenerates=True,import_uniform_scale=36.,
          convert_scene=True,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task=attrs(u.AssetImportTask(),filename=str(path),destination_path=folder,
               options=options,factory=u.FbxFactory(),automated=True,save=False,
               replace_existing=True,replace_existing_settings=True)
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,path
    mesh=lib.load_asset(folder+'/'+path.stem)
    slots=list(mesh.get_editor_property('static_materials'))
    assert slots,key
    for index,slot in enumerate(slots):
        label=str(slot.get_editor_property('material_slot_name')).split('.')[0]
        pbr=lib.load_asset('/Game/Gear/M_Gear_'+label)
        assert pbr,(key,label)
        slots[index]=attrs(slot.copy(),material_interface=pbr)
    attrs(mesh,static_materials=slots)
    ext=mesh.get_bounds().box_extent
    dimensions=(2*ext.x,2*ext.y,2*ext.z)
    assert max(abs(a-b) for a,b in zip(dimensions,expected))<1.,(key,dimensions,expected)
    assert lib.save_loaded_asset(mesh,False),key
    print('TD_HIDEOUT_MESH',key,dimensions,len(slots))
print('TD_HIDEOUT_IMPORTED',len(bounds))
