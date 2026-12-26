"""Choose a low, editable perspective in the local Blender session."""
import bpy
from mathutils import Vector
for screen in [bpy.context.screen]:
    for area in screen.areas:
        if area.type!='VIEW_3D': continue
        space=area.spaces.active
        space.clip_start=.0005
        space.clip_end=90
        space.lens=25
        space.overlay.show_floor=False
        space.overlay.show_axis_x=False
        space.overlay.show_axis_y=False
        space.overlay.show_cursor=False
        space.shading.type='SOLID'
        space.shading.color_type='MATERIAL'
        space.shading.show_cavity=True
        space.shading.cavity_type='BOTH'
        space.shading.show_shadows=True
        eye=Vector((.42,-1.69,.147))
        target=Vector((-.16,0,.395))
        region=space.region_3d
        region.view_perspective='PERSP'
        region.view_rotation=(target-eye).to_track_quat('-Z','Y')
        region.view_location=target
        region.view_distance=(target-eye).length
        area.tag_redraw()
