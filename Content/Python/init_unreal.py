"""Optional camera for local editor review, leaves gameplay and the map unchanged."""
import unreal as u
if '-TDPreview' in u.SystemLibrary.get_command_line():
    _timer=0.
    def _frame(dt):
        global _timer
        _timer+=dt
        if _timer < 3: return
        view=u.get_editor_subsystem(u.UnrealEditorSubsystem)
        if view is None or not view.get_editor_world() or 'LivingRoom' not in view.get_editor_world().get_name():return
        view.set_level_viewport_camera_info(u.Vector(-5200,-2610,292),u.Rotator(roll=0,pitch=8,yaw=28))
        u.log('TD editor camera framed')
        u.unregister_slate_post_tick_callback(_handle)
    _handle=u.register_slate_post_tick_callback(_frame)
