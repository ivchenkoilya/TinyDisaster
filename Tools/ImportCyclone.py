"""Enable instancing on shared dust chamber finishes after importing the room and props."""
import unreal as u

for finish in "Obsidian Brass Steel Rubber Bulb Canvas P_Nickel P_Resin P_Cork Leather P_Thread P_Cap P_Ivory Paper".split():
    material = u.EditorAssetLibrary.load_asset('/Game/Surfaces/M_' + finish)
    assert material, finish
    flag = 'used_with_instanced_static_meshes'
    if not material.get_editor_property(flag):
        material.set_editor_property(flag, True)
        assert u.EditorAssetLibrary.save_loaded_asset(material, False), finish
    assert material.get_editor_property(flag)
u.log('TD cyclone materials PASS')
