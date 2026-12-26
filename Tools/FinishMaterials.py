"""Persist the Nanite permutation after FBX mesh sections have their materials."""
import unreal as u
L=u.EditorAssetLibrary
for path in L.list_assets('/Game/Surfaces',recursive=False,include_folder=False):
    mat=L.load_asset(path)
    if not isinstance(mat,u.Material):continue
    u.MaterialEditingLibrary.set_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE)
    L.save_loaded_asset(mat,False)
    print('TD Nanite',mat.get_name())
print('TD finish')
