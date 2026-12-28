"""Import the additive closed-hand shapes beside the original explorer."""
from pathlib import Path
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
folder='/Game/Explorer'
name='SK_ExplorerGrip'
lib=ue.EditorAssetLibrary
opts=ue.FbxImportUI()
for field,value in dict(automated_import_should_detect_type=False,
        mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH,import_as_skeletal=True,
        import_mesh=True,import_materials=False,import_textures=False,
        import_animations=False,create_physics_asset=False).items():
    opts.set_editor_property(field,value)
data=opts.get_editor_property('skeletal_mesh_import_data')
data.set_editor_property('import_morph_targets',True)
task=ue.AssetImportTask()
for field,value in dict(filename=str(root/'Art'/'Explorer'/(name+'.fbx')),
        destination_path=folder,automated=True,save=True,replace_existing=True,options=opts).items():
    task.set_editor_property(field,value)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh=lib.load_asset(folder+'/'+name)
assert isinstance(mesh,ue.SkeletalMesh)
assert lib.save_loaded_asset(mesh.get_editor_property('skeleton'),False)
slots=mesh.get_editor_property('materials')
for i in range(4):
    mat=lib.load_asset(folder+'/M_Explorer_'+str(i))
    ue.MaterialEditingLibrary.set_material_usage(mat,ue.MaterialUsage.MATUSAGE_MORPH_TARGETS)
    lib.save_loaded_asset(mat,False)
    if i==0:
        slot=slots[0].copy()
        slot.set_editor_property('material_interface',mat)
        slots[0]=slot
mesh.set_editor_property('materials',slots)
assert lib.save_loaded_asset(mesh,False)
ue.log('TD_GRIP imported SK_ExplorerGrip beside SK_Explorer')
