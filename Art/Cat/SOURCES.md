# Bengal

[Mint · Bengal Cat](https://mint.gg/free-3d-models/bengal-cat) · [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). The [original GLB](https://mint.gg/free-3d-models/download/bengal-cat.glb) is included. SHA-256 `3e6fb95de86381d9e26b18f004f840a1f26a475c5e87afb6736d730db2d52b1e`.

The original is a static Bengal with three maps. Tiny Disaster adds an articulated skeleton, custom skin weights, guard hairs, whiskers, paw contacts, blinks, ear and tail gestures and procedural motion. The animation code is in [CatVisual.cpp](../../Source/TinyDisaster/CatVisual.cpp). No paid animation pack or third-party rig is used.

Run Blender 4.0 in an empty background session with `--background --factory-startup --python-exit-code 1 --python Art/Cat/bengal.py`. Adding `--addons blender_mcp` before the script enables local scene validation without starting an MCP listener. Then use [ImportCat.py](../../Tools/ImportCat.py) in the UE Python commandlet with the legacy FBX importer. The skeleton and mesh already use game centimetres. Never apply the room's extra ×36 factor.
