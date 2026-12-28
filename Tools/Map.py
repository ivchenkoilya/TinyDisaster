"""Bake the authored Blender sets, editable lighting, camera and prop plan into UE packages."""
import unreal as u
import json
from pathlib import Path
L=u.EditorAssetLibrary
T=u.AssetToolsHelpers.get_asset_tools()
V=u.Vector
def R(p=0,y=0,r=0):return u.Rotator(roll=r,pitch=p,yaw=y)
def props(o,**kw):
    for k,v in kw.items():o.set_editor_property(k,v)
    return o
def optional(o,**kw):
    for k,v in kw.items():
        try:o.set_editor_property(k,v)
        except Exception as ex:print('TD optional',k,str(ex))
def spawn(typ,name,pos,rot=R()):
    a=actors.spawn_actor_from_class(typ,V(*pos),rot)
    assert a, name
    a.set_actor_label(name)
    return a
world=u.EditorLoadingAndSavingUtils.new_blank_map(False)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
L.make_directory('/Game/Maps')
for name in ['LivingShell','Voile','AreaRug','Console','LoungeChair','MakerDen','Park','PaperTrail','ReadingLamp','ReadingTable','Sofa',
             'Study','ReadingNook','Gallery','LibraryWall','Access','BaseKit','LivedIn','BenchDetail']:
    obj=L.load_asset(('/Game/Room/Set/' if name in ('PaperTrail','ReadingTable') else '/Game/Room/')+name)
    assert obj,name
    if name=='LivingShell':
        b=obj.get_bounds().box_extent
        print('TD living bounds',b)
        # Nanite pads the render bounds. Validate source dimensions during
        # import and reject incorrect unit conversions here too.
        assert abs(b.x/8712-1)<.04 and abs(b.y/20952-1)<.04,('Unexpected apartment scale',str(b))
    print('TD set',name,obj.get_editor_property('body_setup').get_editor_property('collision_trace_flag'))
    position={'ReadingTable':(680,-1310,0)}.get(name,(0,0,0))
    actor=spawn(u.StaticMeshActor,name,position,R(0,90))
    comp=actor.static_mesh_component
    comp.set_mobility(u.ComponentMobility.MOVABLE)
    comp.set_static_mesh(obj)
    comp.set_collision_profile_name('NoCollision' if name in ['Park','PaperTrail','LivedIn','BenchDetail'] else 'BlockAll')
    if name in ['Park','Voile']:
        props(comp,cast_shadow=False,affect_dynamic_indirect_lighting=False,affect_distance_field_lighting=False)
    comp.set_mobility(u.ComponentMobility.STATIC)
    actor.set_folder_path('Apartment')
park=spawn(u.StaticMeshActor,'West window',(-18360,-1440,0),R())
comp=park.static_mesh_component
comp.set_mobility(u.ComponentMobility.MOVABLE)
comp.set_static_mesh(L.load_asset('/Game/Room/Park'))
comp.set_collision_profile_name('NoCollision')
props(comp,cast_shadow=False,affect_dynamic_indirect_lighting=False,affect_distance_field_lighting=False)
comp.set_mobility(u.ComponentMobility.STATIC)
park.set_folder_path('Apartment')
anchors=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Room'/'hem.json'
fringe=spawn(u.ThrowFringe,'Throw • hand-knotted hem',(0,0,0))
props(fringe,roots=[V(y*3600,x*3600,z*3600) for x,y,z in json.loads(anchors.read_text())])
fringe.set_folder_path('Apartment')
pile=spawn(u.RugPile,'Wool • loops',(0,0,0))
pile.set_folder_path('Apartment')
loops=pile.get_component_by_class(u.InstancedStaticMeshComponent)
loops.set_mobility(u.ComponentMobility.MOVABLE)
loops.set_static_mesh(L.load_asset('/Game/Room/Loops'))
loops.set_collision_profile_name('NoCollision')
loops.clear_instances()
tiles=[]
for i in range(22):
    for j in range(19):
        loc=V((-0.805+1.88*(j+.5)/19)*3600,(-1.125+2.16*(i+.5)/22)*3600,31.4)
        tiles.append(u.Transform(location=loc,rotation=R(0,90),scale=V(2.16/2.2,1.88/1.9,1)))
loops.add_instances(tiles,False)
loops.set_mobility(u.ComponentMobility.STATIC)
print('TD loop tiles',loops.get_instance_count())
def light(kind,name,position,rotation,intensity,color=(1,1,1),radius=0,**kw):
    light=spawn(kind,name,position,rotation)
    light.set_folder_path('Light')
    c=light.get_component_by_class(u.LightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    if radius:
        c.set_intensity_units(u.LightUnits.CANDELAS)
        c.set_attenuation_radius(radius)
    c.set_intensity(intensity)
    c.set_light_color(u.LinearColor(*color,1))
    optional(c,**kw)
    return c
sun=light(u.DirectionalLight,'Sun • courtyard',(6200,0,7000),R(-29,173),6.35,(1,.83,.69),
    atmosphere_sun_light=True,light_source_angle=3.8,contact_shadow_length=.025,indirect_lighting_intensity=1.34)
sky=spawn(u.SkyAtmosphere,'Daylight sky',(0,0,0))
sky.set_folder_path('Light')
sky=spawn(u.SkyLight,'Diffuse sky',(0,0,4700))
sky.set_folder_path('Light')
sc=sky.get_component_by_class(u.SkyLightComponent)
sc.set_mobility(u.ComponentMobility.MOVABLE)
optional(sc,real_time_capture=True,intensity=1.1,lower_hemisphere_is_black=False)
light(u.RectLight,'Window • soft key',(6040,0,5070),R(-26,180),11900,(.82,.91,1),22900,
    source_width=7900,source_height=4850,contact_shadow_length=.032,specular_scale=.38)
light(u.RectLight,'Ceiling • reflected daylight',(-1300,-650,8510),R(-87,0),6400,(1,.94,.88),18100,
    source_width=10400,source_height=8300,cast_shadows=True)
light(u.RectLight,'Wall • warm bounce',(-6660,-2000,2670),R(-16,-10),2850,(1,.9,.8),14000,
    source_width=8200,source_height=3400,cast_shadows=False,specular_scale=.13)
light(u.RectLight,'Sofa • reflected fill',(-5640,-4330,900),R(-17,16),285,(1,.9,.8),5100,
    source_width=3340,source_height=1460,cast_shadows=True,specular_scale=.17)
light(u.PointLight,'Reading lamp',(5202,-6674,5310),R(),368,(1,.52,.18),6030,
    source_radius=390,soft_source_radius=540,cast_shadows=False)
for i in range(5):
    light(u.PointLight,'Workbench %02d'%i,((-0.905+.08*i)*3600,-5705,356),R(),5.0,(1,.60,.26),690,
        source_radius=13,soft_source_radius=32,cast_shadows=i==2)
light(u.PointLight,'Salvage tray',(-2005,-5371,365),R(),6.4,(1,.59,.24),860,source_radius=23,cast_shadows=True)
light(u.RectLight,'West • window',(-18360,-7480,5050),R(-27,90),21400,(.86,.93,1),23500,
    source_width=8050,source_height=5080,contact_shadow_length=.02,specular_scale=.52)
for i,x in enumerate((-11000,-21100,-29900)):
    light(u.RectLight,'Gallery • ceiling '+str(i),(x,0,8600),R(-87,0),7240,(1,.92,.81),17100,
        source_width=8110,source_height=9280,cast_shadows=False,specular_scale=.18)
for i,(x,y,z,power) in enumerate(((1.905,-4.47,1.26,470),(-1.54,-4.02,1.18,466),(0,-2.68,1.94,1090),(0,-7.63,1.94,1790))):
    light(u.PointLight,'Warm pool '+str(i),(3600*y,3600*x,3600*z),R(),power,(1,.62,.33),10300,
        source_radius=184,soft_source_radius=285,cast_shadows=False)
pp=spawn(u.PostProcessVolume,'Film • late afternoon',(0,0,200))
props(pp,unbound=True)
s=pp.get_editor_property('settings')
for k,v in dict(motion_blur_amount=0,bloom_intensity=.155,vignette_intensity=.33,auto_exposure_bias=-.73,
                color_saturation=u.Vector4(1.,1.,1.,.94),color_contrast=u.Vector4(1.,1.,1.,1.035),
                color_gain_shadows=u.Vector4(.975,1.,1.04,1.),color_gain_highlights=u.Vector4(1.04,1.,.965,1.),
                film_shoulder=.29,film_toe=.50,screen_space_reflection_intensity=78,screen_space_reflection_quality=64,
                auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,auto_exposure_apply_physical_camera_exposure=False,
                auto_exposure_min_brightness=1,auto_exposure_max_brightness=1,
                lumen_scene_view_distance=39800,lumen_scene_lighting_quality=1.5,
                lumen_scene_detail=1.35,ambient_occlusion_intensity=.75).items():
    optional(s,**{'override_'+k:True,k:v})
props(pp,settings=s)
cam=spawn(u.CameraActor,'Floor • hero',(-4300,-3881,150),R(2.5,20))
props(cam.get_component_by_class(u.CameraComponent),field_of_view=86)
spawn(u.PlayerStart,'Start',(-2980,-5162,112),R(0,-62))
print('TD actors',len(actors.get_all_level_actors()))
assert u.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/LivingRoom')
print('TD saved level')
# x and y are Blender coordinates in mm, z is measured from floor. Convert to UE cm at 36:1.
layout=[
 ('Battery','Батарейка AA',-881,-1414,8,104,9.5),
 ('Clip','Скрепка',-1002,-1422,1.3,51,.7),
 ('Coin','Монета',-1019,-1262,1.5,99,2.5),
 ('BottleCap','Крышка',190,-1140,7.3,105,3.4),
 ('Button','Пуговица',244,-1179,2,30,.65),
 ('Pencil','Карандаш',-218,-1033,4.3,126,4.2),
 ('Dice','Игральный кубик',-293,-937,8,24,1.7),
 ('Eraser','Ластик',-146,-571,13.5,78,3.6),
 ('Spool','Катушка ниток',-1244,-768,14,0,6.2),
 ('Nut','Гайка',-1222,-725,3.6,0,3.4),
 ('Marble','Стеклянный шарик',-111,-1130,8.3,45,2.6),
 ('Cork','Пробка',356,-590,20,105,1.5),
 ('Battery','Батарейка AA',-790,-755,17.4,92,9.5),
 ('Coin','Монета',182,-635,11,0,2.5),
 ('Clip','Скрепка',-1085,-999,1.4,52,.7),
 ('Dice','Игральный кубик',-1220,-694,8.3,71,1.7),
 ('Button','Пуговица',39,24,11.2,11,.65),
 ('Cork','Пробка',1409,295,11,60,1.5),
 ('Pencil','Карандаш',1220,-97,4.6,-7,4.2),
 ('BottleCap','Крышка',-894,145,16.4,55,3.4)]
layout.extend([
 ('Clip','Скрепка',673,-2130,1.5,-17,.7),
 ('Coin','Монета',829,-2360,1.5,37,2.5),
 ('Spool','Катушка ниток',-533,-3780,14,0,6.2),
 ('Button','Пуговица',-447,-3876,2,80,.65),
 ('Cork','Пробка',486,-5032,13,128,1.5),
 ('Pencil','Карандаш',1680,-4515,793,45,4.2),
 ('Eraser','Ластик',1547,-4751,794,54,3.6),
 ('Clip','Скрепка',1450,-4594,790,-17,.7),
 ('Dice','Игральный кубик',-376,-6492,8,31,1.7),
 ('Marble','Стеклянный шарик',-403,-6506,8.5,71,2.6),
 ('Cork','Пробка',585,-7122,14,19,1.5),
 ('BottleCap','Крышка',619,-7182,8,100,3.4)])
seen=set()
items=[]
for model,label,x,y,z,yaw,mass in layout+[('Chip','',0,0,0,0,1),('Gear','',0,0,0,0,1)]:
    if model not in seen:
        sm=L.load_asset('/Game/Props/'+model)
        count=meshes.get_simple_collision_count(sm)+meshes.get_convex_collision_count(sm)
        if count<=0:
            print('TD collision enums',dir(u.ScriptCollisionShapeType))
            ty=next(getattr(u.ScriptCollisionShapeType,n) for n in dir(u.ScriptCollisionShapeType) if '26' in n)
            meshes.add_simple_collisions(sm,ty)
            L.save_loaded_asset(sm,False)
            count=meshes.get_convex_collision_count(sm)
        print('TD shape',model,count)
        assert count>0, model
        seen.add(model)
    if not label:continue
    items.append(props(u.LooseItem(),model=model,label=label,center=V(y*3.6,x*3.6,z*3.6),heading=yaw,mass=mass))
if L.does_asset_exist('/Game/Room/Desk'):data=L.load_asset('/Game/Room/Desk')
else:
    factory=props(u.DataAssetFactory(),data_asset_class=u.TinyLayout)
    data=T.create_asset('Desk','/Game/Room',u.TinyLayout,factory)
props(data,items=items)
L.save_loaded_asset(data,False)
print('TD plan',len(items))
if not L.does_asset_exist('/Game/Room/BP_Explorer'):
    factory=props(u.BlueprintFactory(),parent_class=u.TinyCharacter)
    bp=T.create_asset('BP_Explorer','/Game/Room',None,factory)
    L.save_loaded_asset(bp,False)
print('TD map done')
