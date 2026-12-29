"""Chapter props and gear. Run using the UE5.9 PythonScript commandlet."""
import runpy
from pathlib import Path
import unreal as u
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
for script in ('ImportKitchenGear.py','ImportEnergy.py','ImportService.py'):
    runpy.run_path(str(base/'Tools'/script))
lib=u.EditorAssetLibrary
for sound in (base/'Art'/'Audio').glob('Kitchen*.wav'):
    task=u.AssetImportTask()
    for k,v in dict(filename=str(sound),destination_path='/Game/Audio',automated=True,replace_existing=True,save=False).items():
        task.set_editor_property(k,v)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.imported_object_paths,sound
    clip=lib.load_asset('/Game/Audio/'+sound.stem)
    clip.set_editor_property('looping',sound.stem[7:] in ('Hum','Sizzle','Motor','Boil','Pour'))
    assert lib.save_loaded_asset(clip,False)
print('TD_KITCHEN_EXTRAS_OK')
