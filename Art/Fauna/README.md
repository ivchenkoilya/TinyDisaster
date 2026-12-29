# After Dark · floor fauna

See [source credits](SOURCES.md). The two Blender scenes contain the skinned rest poses. The final walk, feeler, alert, rear and pounce poses are evaluated from replicated movement in `FaunaVisual.cpp`. Artists can edit the model and rest joints without baking a new walk for each speed. Keep the joint names and the thorax-to-head distance. The fourth joint in each leg marks foot contact.

## Authoring

Run Blender 4.0 in a disposable factory session. The script overwrites the two local Blender scenes and four FBX exports. With `--preview`, it renders into the ignored `Saved/Fauna` directory. The model scale is already in the expanded game coordinates, including the web. Use an import multiplier of 1 for all four.

```powershell
New-Item -ItemType Directory -Path Saved/Fauna -Force
& "C:\Program Files\Blender Foundation\Blender 4.0\blender.exe" --background --factory-startup --python-exit-code 1 --python Art/Fauna/build.py -- --preview
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\TinyDisaster.uproject" -run=pythonscript "-script=$PWD\Tools\ImportFauna.py" -unattended -nullrhi -nosound -NoP4 -NoLiveCoding
./Tools/Play.ps1 -Scenarios TDFauna -Render -Sound -Width 1920 -Height 1080
```

The FBX files carry sRGB vertex colour. Alpha supplies roughness. There is one material slot per mesh and no per-limb physics. The alternate cocoon is local to the viewing player.

## Encounter rules

* A wolf spider detects vibrations from feet and its silk. Standing still, walking quietly around the web, using a rattle or pointing a charged torch at it can break pursuit. A raised front pair marks a strike at the last observed point. Jump or sidestep. A crouching player can still be discovered at touching distance.
* The cockroach follows floor edges, explores between short pauses and bolts away from light and approaching players. Crossing its escape path costs stamina and health. Direct torchlight suppresses its contact attack.
* A dark phase or blackout enables movement. The shelter and both exit thresholds have a safety margin. Threats use line traces against static geometry, moving panels and physical items. The server checks line of sight and height again before a hit.
* One always-relevant actor sends short quantized movement segments. Only the server selects nests, evaluates perception, tests the next floor contact, changes stamina or applies damage. No client RPC can request an insect hit. Close visible rigs plant toes in world space. Distant rigs sample at reduced frequency. Hidden rigs stop ticking.
