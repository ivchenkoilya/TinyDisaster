"""Run in UE 5.9 via -run=PythonScript -AllowCommandletRendering after Art/Explorer/tailor.py."""
from pathlib import Path

import unreal as u

folder = '/Game/Explorer'
source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Art' / 'Explorer'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary


def props(obj, **values):
    for k, v in values.items():
        obj.set_editor_property(k, v)
    return obj


job = props(u.AssetImportTask(), filename=str(source / 'T_Threads.png'),
            destination_path=folder, automated=True, replace_existing=True, save=False)
tools.import_asset_tasks([job])
assert job.imported_object_paths
maps = props(assets.load_asset(folder + '/T_Threads'), srgb=False,
             compression_settings=u.TextureCompressionSettings.TC_MASKS)
assert assets.save_loaded_asset(maps, False)
if assets.does_asset_exist(folder + '/M_Threads'):
    mat = assets.load_asset(folder + '/M_Threads')
    edit.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset('M_Threads', folder, u.Material, u.MaterialFactoryNew())
edit.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)


def node(kind, x, y, **kw):
    cls = getattr(u, 'MaterialExpression' + kind)
    return props(edit.create_material_expression(mat, cls, x, y), **kw)


def link(src, dst, target, pin=''):
    assert edit.connect_material_expressions(src, pin, dst, target), (src, pin, dst, target)


def output(src, target, pin=''):
    assert edit.connect_material_property(src, pin, getattr(u.MaterialProperty, 'MP_' + target))


atlas = node('TextureSampleParameter2D', -1980, -970, parameter_name='Outfit',
             texture=assets.load_asset(folder + '/T_Explorer_0'),
             sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
mask = node('TextureSample', -1960, -490, texture=maps,
            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
normal = node('TextureSample', -420, 360, texture=assets.load_asset(folder + '/T_Explorer_N'),
              sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
lightness = node('DotProduct', -1570, -720)
link(atlas, lightness, 'A', 'RGB')
link(node('Constant3Vector', -1920, -1190, constant=u.LinearColor(.299, .587, .114, 1)), lightness, 'B')

# Keep the scanned fabric's local shading. Zero strength retains each seat's original outfit.
result = atlas
for i, (zone, channel) in enumerate(zip(('Bag', 'Cap', 'Trim'), 'RGB')):
    y = -535 + 540 * i
    dye = node('VectorParameter', -1500, y, parameter_name=zone, default_value=u.LinearColor(1, 1, 1, 1))
    opacity = node('ScalarParameter', -1500, y + 230, parameter_name=zone + 'Mix', default_value=0.)
    tinted = node('Multiply', -1130, y)
    weight = node('Multiply', -1130, y + 225)
    link(lightness, tinted, 'A')
    link(dye, tinted, 'B')
    link(mask, weight, 'A', channel)
    link(opacity, weight, 'B')
    layer = node('LinearInterpolate', -900 + i * 225, -940 + i * 270)
    link(result, layer, 'A', 'RGB' if i == 0 else '')
    link(tinted, layer, 'B')
    link(weight, layer, 'Alpha')
    result = layer

output(result, 'BASE_COLOR')
output(normal, 'NORMAL', 'RGB')
output(node('Constant', -275, 140, r=.76), 'ROUGHNESS')
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)
print('TD_THREADS_OK', mat.get_path_name())
