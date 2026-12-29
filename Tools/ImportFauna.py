"""UE 5.9 legacy FBX import, C++ gait controller uses the rest joint pivots."""
from pathlib import Path
import unreal as u

src = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Art' / 'Fauna'
dest = '/Game/Fauna'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
lib.make_directory(dest)


def assign(obj, **props):
    for key, value in props.items():
        obj.set_editor_property(key, value)
    return obj


def surface(name, silk=False):
    path = dest+'/'+name
    if lib.does_asset_exist(path):
        mat = lib.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
    assign(mat,two_sided=True)
    if not silk:
        mel.set_material_usage(mat,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    vtx = mel.create_material_expression(mat,u.MaterialExpressionVertexColor,-500,0)
    assert mel.connect_material_property(vtx,'',u.MaterialProperty.MP_BASE_COLOR)
    assert mel.connect_material_property(vtx,'A',u.MaterialProperty.MP_ROUGHNESS)
    if silk:
        sheen = assign(mel.create_material_expression(mat,u.MaterialExpressionMultiply,-240,200), const_b=.15)
        assert mel.connect_material_expressions(vtx,'',sheen,'A')
        assert mel.connect_material_property(sheen,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    if '-nullrhi' not in u.SystemLibrary.get_command_line().lower():
        mel.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat


shell = surface('M_Carapace')
thread = surface('M_Silk',True)
for name in ['SK_Wolf','SK_Roach','SM_Cocoon','SM_Silk']:
    skinned = name.startswith('SK_')
    kind = u.FBXImportType.FBXIT_SKELETAL_MESH if skinned else u.FBXImportType.FBXIT_STATIC_MESH
    opt = assign(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=kind,
                 import_as_skeletal=skinned,import_mesh=True,import_materials=False,
                 import_textures=False,import_animations=False,create_physics_asset=False)
    params = opt.get_editor_property(('skeletal' if skinned else 'static')+'_mesh_import_data')
    assign(params,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,import_uniform_scale=1.,
           vertex_color_import_option=u.VertexColorImportOption.REPLACE)
    if not skinned:
        assign(params,combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,
               build_nanite=False,remove_degenerates=True)
    task = assign(u.AssetImportTask(),filename=str(src/(name+'.fbx')),destination_path=dest,
                  automated=True,save=False,replace_existing=True,replace_existing_settings=True,
                  options=opt,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,name
    mesh = lib.load_asset(dest+'/'+name)
    if skinned:
        skeleton = mesh.get_editor_property('skeleton')
        assert skeleton and lib.save_loaded_asset(skeleton,False),name
    key = 'materials' if skinned else 'static_materials'
    slots = list(mesh.get_editor_property(key))
    assert len(slots)==1,slots
    slots[0] = assign(slots[0].copy(),material_interface=thread if name=='SM_Silk' else shell)
    mesh.set_editor_property(key,slots)
    assert lib.save_loaded_asset(mesh,False),name
    print('TD_FAUNA_IMPORT',mesh.get_path_name())
print('TD_FAUNA_IMPORTED')
