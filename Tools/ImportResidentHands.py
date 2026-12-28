"""Import the additive closed-hand shapes beside the original resident."""
from pathlib import Path
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
folder='/Game/Resident'
name='SK_ResidentHands'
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
for field,value in dict(filename=str(root/'Art'/'Resident'/(name+'.fbx')),
        destination_path=folder,automated=True,save=True,replace_existing=True,options=opts).items():
    task.set_editor_property(field,value)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh=lib.load_asset(folder+'/'+name)
assert isinstance(mesh,ue.SkeletalMesh)
assert lib.save_loaded_asset(mesh.get_editor_property('skeleton'),False)
slots=mesh.get_editor_property('materials')

mat=lib.load_asset(folder+'/M_Resident')
mel=ue.MaterialEditingLibrary
mel.set_material_usage(mat,ue.MaterialUsage.MATUSAGE_MORPH_TARGETS)
lib.save_loaded_asset(mat,False)
slot=slots[0].copy()
slot.set_editor_property('material_interface',mat)
slots[0]=slot
mesh.set_editor_property('materials',slots)
assert lib.save_loaded_asset(mesh,False)

# The original vines had constant emissive fill even during blackouts.
# Use the same opaque, two-sided base colour and roughness as the main importer.
import json
palette=json.loads((root/'Art'/'Room'/'palette.json').read_text())
for name in ('Leaf','Moss'):
    mat=lib.load_asset('/Game/Surfaces/M_'+name)
    mel.delete_all_material_expressions(mat)
    tone=mel.create_material_expression(mat,ue.MaterialExpressionConstant3Vector,-390,-300)
    tone.set_editor_property('constant',ue.LinearColor(*palette[name]['linear'],1.))
    assert mel.connect_material_property(tone,'',ue.MaterialProperty.MP_BASE_COLOR)
    rough=mel.create_material_expression(mat,ue.MaterialExpressionConstant,-300,50)
    rough.set_editor_property('r',palette[name]['roughness'])
    assert mel.connect_material_property(rough,'',ue.MaterialProperty.MP_ROUGHNESS)
    assert lib.save_loaded_asset(mat,False)
ue.log('TD_HANDS_OK resident grips and non-emissive plant materials')
