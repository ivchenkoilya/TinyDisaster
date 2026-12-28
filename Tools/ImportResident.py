"""Import the resident into UE 5.9. See Art/Resident/SOURCES.md."""
from pathlib import Path
import unreal as ue

base = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'Art' / 'Resident'
folder = '/Game/Resident'
tools = ue.AssetToolsHelpers.get_asset_tools()
lib = ue.EditorAssetLibrary
mel = ue.MaterialEditingLibrary
lib.make_directory(folder)


def attrs(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def ingest(filename, options=None):
    task = attrs(ue.AssetImportTask(), filename=str(base/filename), destination_path=folder,
                 automated=True, replace_existing=True, replace_existing_settings=True, save=True)
    if options:
        attrs(task, options=options, factory=ue.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, filename
    asset = lib.load_asset(folder+'/'+Path(filename).stem)
    assert asset, filename
    return asset


opts = attrs(ue.FbxImportUI(), automated_import_should_detect_type=False,
             mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH,
             import_as_skeletal=True, import_mesh=True, import_materials=False, import_textures=False,
             import_animations=False, create_physics_asset=False)
mesh = ingest('SK_Resident.fbx',opts)
assert isinstance(mesh,ue.SkeletalMesh)
# The legacy FBX factory may leave the associated skeleton dirty in a commandlet.
skeleton = mesh.get_editor_property('skeleton')
assert skeleton and lib.save_loaded_asset(skeleton,False)
albedo = ingest('T_Resident_D.png')
normal = attrs(ingest('T_Resident_N.png'), compression_settings=ue.TextureCompressionSettings.TC_NORMALMAP,
               srgb=False)
orm = attrs(ingest('T_Resident_ORM.png'), compression_settings=ue.TextureCompressionSettings.TC_MASKS,
            srgb=False)
lib.save_loaded_asset(normal)
lib.save_loaded_asset(orm)
name = 'M_Resident'
if lib.does_asset_exist(folder+'/'+name):
    mat = lib.load_asset(folder+'/'+name)
    mel.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset(name,folder,ue.Material,ue.MaterialFactoryNew())
mel.set_material_usage(mat,ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)


def sampler(texture, kind, y):
    node = mel.create_material_expression(mat,ue.MaterialExpressionTextureSample,-450,y)
    return attrs(node, texture=texture, sampler_type=getattr(ue.MaterialSamplerType,'SAMPLERTYPE_'+kind))


def link(node, pin, output):
    assert mel.connect_material_property(node,pin,getattr(ue.MaterialProperty,'MP_'+output))


link(sampler(albedo,'COLOR',-390),'RGB','BASE_COLOR')
packed = sampler(orm,'MASKS',-80)
link(packed,'R','AMBIENT_OCCLUSION')
link(packed,'G','ROUGHNESS')
link(packed,'B','METALLIC')
link(sampler(normal,'NORMAL',230),'RGB','NORMAL')
if '-nullrhi' not in ue.SystemLibrary.get_command_line().lower():
    mel.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
slots = mesh.get_editor_property('materials')
assert slots
slot = slots[0].copy()
slot.set_editor_property('material_interface',mat)
slots[0] = slot
mesh.set_editor_property('materials',slots)
assert lib.save_loaded_asset(mesh,False)
ue.log('TD Resident imported with PBR material and skeleton.')
