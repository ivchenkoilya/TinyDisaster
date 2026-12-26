"""Run inside UnrealEditor-Cmd using -run=pythonscript -script=.../import_explorer.py."""
from pathlib import Path
import unreal as ue

def import_explorer():
    root = Path(__file__).resolve().parent
    package = '/Game/Explorer'
    tools = ue.AssetToolsHelpers.get_asset_tools()
    library = ue.EditorAssetLibrary
    mel = ue.MaterialEditingLibrary
    library.make_directory(package)

    def ingest(filename, options=None):
        t=ue.AssetImportTask()
        for key,value in dict(filename=str(root/filename),destination_path=package,
                automated=True, save=True, replace_existing=True).items():
            t.set_editor_property(key,value)
        if options:
            t.set_editor_property('options',options)
        tools.import_asset_tasks([t])
        path=package+'/'+Path(filename).stem
        assert library.does_asset_exist(path), path
        return library.load_asset(path)

    opts=ue.FbxImportUI()
    opts.set_editor_property('automated_import_should_detect_type',False)
    opts.set_editor_property('mesh_type_to_import',ue.FBXImportType.FBXIT_SKELETAL_MESH)
    opts.set_editor_property('import_as_skeletal',True)
    opts.set_editor_property('import_mesh',True)
    opts.set_editor_property('import_materials',False)
    opts.set_editor_property('import_textures',False)
    opts.set_editor_property('import_animations',False)
    opts.set_editor_property('create_physics_asset',False)
    sk=ingest('SK_Explorer.fbx',opts)
    assert isinstance(sk,ue.SkeletalMesh), sk
    normal=ingest('T_Explorer_N.png')
    normal.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_NORMALMAP)
    normal.set_editor_property('srgb',False)
    library.save_loaded_asset(normal)
    for i in range(4):
        albedo=ingest('T_Explorer_%d.png'%i)
        name='M_Explorer_%d'%i
        path=package+'/'+name
        if library.does_asset_exist(path):
            mat=library.load_asset(path)
            mel.delete_all_material_expressions(mat)
        else:
            mat=tools.create_asset(name,package,ue.Material,ue.MaterialFactoryNew())
        mel.set_material_usage(mat,ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        for tex,y,kind,channel in [(albedo,-200,ue.MaterialSamplerType.SAMPLERTYPE_COLOR,ue.MaterialProperty.MP_BASE_COLOR),
                                   (normal,200,ue.MaterialSamplerType.SAMPLERTYPE_NORMAL,ue.MaterialProperty.MP_NORMAL)]:
            node=mel.create_material_expression(mat,ue.MaterialExpressionTextureSample,-450,y)
            node.set_editor_property('texture',tex)
            node.set_editor_property('sampler_type',kind)
            mel.connect_material_property(node,'RGB',channel)
        node=mel.create_material_expression(mat,ue.MaterialExpressionConstant,-150,90)
        node.set_editor_property('r',.76)
        mel.connect_material_property(node,'',ue.MaterialProperty.MP_ROUGHNESS)
        mel.recompile_material(mat)
        library.save_loaded_asset(mat)
        if i==0:
            slots=sk.get_editor_property('materials')
            if slots:
                slot=slots[0].copy()
                slot.set_editor_property('material_interface',mat)
                slots[0]=slot
                sk.set_editor_property('materials',slots)
                library.save_loaded_asset(sk)
    ue.log('Explorer imported with four outfits.')

import_explorer()
