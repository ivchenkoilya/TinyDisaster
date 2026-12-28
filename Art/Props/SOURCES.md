# Floor props

## Redistributable source models

Grab3D provides the following source files under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). The originals in Sources retain their license and author metadata in GLB node extras. build_props.py extracts a single item per set in Blender and fits it to the existing collision bounds.

- [Dice](https://grab3d.com/models/toys/dice/) – historical 0.3 source. POP replaces the cropped mesh with one manifold cube and 21 recessed pips. Opposite sides total seven. Run the script below with `-- --die-only` to replace just Dice.fbx.
- [Eraser](https://grab3d.com/models/props/eraser/) – rounded eraser with a separate paper sleeve.
- [Pencil](https://grab3d.com/models/props/pencil/) – shortened lacquered shaft with the point and ferrule retained.
- [Spool of thread](https://grab3d.com/models/props/spool-of-thread/) – isolated spool with winding and central bore.

For the eraser, pencil and spool, the game uses the base color, green roughness and converted tangent-space normal channels of these atlases at 1024 px. The scalar metallic setting approximates the mixed surfaces of the pencil.

## Surface scans

[ambientCG](https://ambientcg.com/license) provides CC0 materials. The source archives are the 1K-JPG downloads for [Cork001](https://ambientcg.com/view?id=Cork001), [Plastic013B](https://ambientcg.com/view?id=Plastic013B) and [SurfaceImperfections008](https://ambientcg.com/view?id=SurfaceImperfections008). [Metal032](https://ambientcg.com/view?id=Metal032) is reused from Art/Surfaces. The supplied maps include adjusted tint, gloss, surface wear and DirectX normals.

## Original meshes

The AA and water multipacks examined had unlabelled pastel cells and low-detail caps. The project uses its own printed AA sleeve and moulded screw cap with internal thread. The four-hole button, cork, clip, coin, nut and marble use custom geometry at gameplay scale. build_props.py holds the modelling operations. The sleeve artwork uses rendered Arial and Arial Narrow from Windows. No font files are included.

## Rebuild

1. Keep the supplied Art/PropMaps or regenerate it on Windows with Python, NumPy and Pillow. Name the three archives Cork001.zip, Plastic013B.zip and SurfaceImperfections008.zip. Run `python build_maps.py path/to/archives`.
2. From Art/Props run `blender --factory-startup -b -t 4 -P build_props.py` in Blender 4.0. Measurements are authored in millimetres and converted to metres at export.
3. Keep the PropMaps directory next to Props for relative texture paths. FBX slot names starting with P_ refer to Art/PropMaps/slots.json. Remaining slots reference Art/Room/palette.json. The UV scale is baked in UV0.
