"""Import only the chapter two module. Leave the existing shelter assets intact."""
from pathlib import Path
import runpy
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
runpy.run_path(str(project / 'Tools' / 'ImportHideout.py'), init_globals={'only_energy':True})
