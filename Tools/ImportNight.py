"""UE PythonScript commandlet. Only touches the five After Dark sound waves."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
for key in ('Street','Breath','Hiss','Silk','Skitter'):
    sound=root/'Art'/'Audio'/('Night'+key+'.wav')
    task=u.AssetImportTask()
    for k,v in dict(filename=str(sound),destination_path='/Game/Audio',automated=True,replace_existing=True,save=False).items():
        task.set_editor_property(k,v)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.imported_object_paths,sound
    clip=u.EditorAssetLibrary.load_asset('/Game/Audio/'+sound.stem)
    clip.set_editor_property('looping',key in ('Breath','Street'))
    assert u.EditorAssetLibrary.save_loaded_asset(clip,False)
print('TD_NIGHT_SOUND_OK')
