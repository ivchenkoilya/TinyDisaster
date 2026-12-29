"""Kitchen Chaos · UE 5.9 PythonScript commandlet. Uses the original Gear materials."""
from pathlib import Path
import unreal as u

source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Art' / 'KitchenGear'
dest = '/Game/Gear'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()

def attrs(o, **values):
    for key, value in values.items():
        o.set_editor_property(key, value)
    return o

def ingest(path, options=None):
    assert path.exists(), path
    task = attrs(u.AssetImportTask(), filename=str(path), destination_path=dest, automated=True,
                 save=False, replace_existing=True, replace_existing_settings=True)
    if options:
        attrs(task, options=options, factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, path
    obj = lib.load_asset(dest + '/' + path.stem)
    assert obj, path
    return obj

sizes = dict(Sponge=(137.09,98.85,39.93), Skiff=(147.94,108.32,33.44),
             Paddle=(8.39,34.33,186.78), Foil=(44.59,45.65,47.86),
             Winch=(46.38,30.,28.7), Sling=(39.26,48.09,52.21))
for name, expected in sizes.items():
    opt = attrs(u.FbxImportUI(), automated_import_should_detect_type=False,
                mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH, import_as_skeletal=False,
                import_mesh=True, import_materials=False, import_textures=False, import_animations=False)
    attrs(opt.get_editor_property('static_mesh_import_data'), combine_meshes=True, auto_generate_collision=False,
          generate_lightmap_u_vs=False, build_nanite=False, remove_degenerates=True,
          import_uniform_scale=36., convert_scene=True,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh = ingest(source / ('SM_' + name + '.fbx'), opt)
    slots = list(mesh.get_editor_property('static_materials'))
    assert slots, name
    for i, slot in enumerate(slots):
        label = str(slot.get_editor_property('material_slot_name')).split('.')[0]
        material = lib.load_asset(dest + '/M_Gear_' + label)
        assert material, (name, label)
        slots[i] = attrs(slot.copy(), material_interface=material)
    attrs(mesh, static_materials=slots)
    box = mesh.get_bounds()
    dims = tuple(2*v for v in (box.box_extent.x, box.box_extent.y, box.box_extent.z))
    print('TD_KITCHEN_GEAR', name, dims, box.origin, len(slots))
    assert max(abs(a-b) for a,b in zip(dims,expected)) < .65, (name,dims,expected)
    if name == 'Paddle':
        assert box.origin.z < -80, box.origin
    assert lib.save_loaded_asset(mesh,False), name
    icon = ingest(source / ('T_' + name + '.png'))
    attrs(icon, compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
          lod_group=u.TextureGroup.TEXTUREGROUP_UI, srgb=True, never_stream=True,
          mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    assert lib.save_loaded_asset(icon,False), name

print('TD_KITCHEN_GEAR_OK', len(sizes), 'meshes and icons')
