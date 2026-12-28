"""UE 5.9 PythonScript. Import just the two Hideout one-shots."""
import unreal as u
from pathlib import Path

base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Audio'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
for name in ('Change','Ratchet'):
    task=u.AssetImportTask()
    task.set_editor_property('filename',str(base/(name+'.wav')))
    task.set_editor_property('destination_path','/Game/Audio')
    task.set_editor_property('automated',True)
    task.set_editor_property('replace_existing',True)
    task.set_editor_property('save',False)
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,name
    cue=lib.load_asset('/Game/Audio/'+name)
    assert isinstance(cue,u.SoundWave),name
    cue.set_editor_property('looping',False)
    assert lib.save_loaded_asset(cue,False),name
    print('TD_HIDEOUT_SOUND',name)
