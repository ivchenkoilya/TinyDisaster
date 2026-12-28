"""Local cutscene and apartment instruments. Run after ImportPop."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Pop'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
dest='/Game/Pop'
def props(obj,**values):
    for k,v in values.items():obj.set_editor_property(k,v)
    return obj

for key in (['Lab'] if '-TDUpdate' in u.SystemLibrary.get_command_line() else ['Lab','Relay','Wave','Start']):
    name='SM_'+key
    path=dest+'/'+name
    if lib.does_asset_exist(path):
        props(lib.load_asset(path).get_editor_property('asset_import_data'),import_uniform_scale=36.)
    opts=props(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
               import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    props(opts.get_editor_property('static_mesh_import_data'),combine_meshes=True,auto_generate_collision=False,
          generate_lightmap_u_vs=False,build_nanite=False,remove_degenerates=True,import_uniform_scale=36.,convert_scene=True,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task=props(u.AssetImportTask(),filename=str(root/(name+'.fbx')),destination_path=dest,options=opts,factory=u.FbxFactory(),
               automated=True,save=False,replace_existing=True,replace_existing_settings=True)
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,path
    mesh=lib.load_asset(path)
    slots=list(mesh.get_editor_property('static_materials'))
    for i,slot in enumerate(slots):
        label=str(slot.get_editor_property('material_slot_name')).split('.')[0]
        options=['/Game/Pop/M_','/Game/Gear/M_Gear_','/Game/Surfaces/M_']
        mat=next((lib.load_asset(base+label) for base in options if lib.does_asset_exist(base+label)),None)
        assert mat,(key,label)
        slots[i]=props(slot.copy(),material_interface=mat)
    props(mesh,static_materials=slots)
    b=mesh.get_bounds().box_extent
    assert 0.92 < max(b.x,b.y,b.z)/{'Lab':423,'Wave':91,'Relay':87,'Start':6.6}[key] < 1.08
    assert lib.save_loaded_asset(mesh,False)
    u.log('TD_POP_STUDIO '+name+' '+str(b))

if '-TDUpdate' in u.SystemLibrary.get_command_line():
    prints=root.parents[1]/'Tools'/'ImportPrints.py'
    exec(compile(prints.read_text(encoding='utf-8-sig'),str(prints),'exec'),{})
