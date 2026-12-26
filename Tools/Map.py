"""Bake the authored Blender sets, editable lighting, camera and prop plan into UE packages."""
import unreal as u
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
for name in ['Apartment','AreaRug','Console','LoungeChair','MakerDen','Neighbourhood','ReadingLamp','ReadingTable','Sofa']:
    obj=L.load_asset('/Game/Room/'+name)
    assert obj,name
    print('TD set',name,obj.get_editor_property('body_setup').get_editor_property('collision_trace_flag'))
    actor=spawn(u.StaticMeshActor,name,(0,0,0),R(0,90))
    comp=actor.static_mesh_component
    comp.set_mobility(u.ComponentMobility.MOVABLE)
    comp.set_static_mesh(obj)
    comp.set_collision_profile_name('BlockAll')
    comp.set_mobility(u.ComponentMobility.STATIC)
    actor.set_folder_path('Apartment')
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
sun=light(u.DirectionalLight,'Sun • courtyard',(6200,0,7000),R(-24,164),6.8,(1,.88,.74),
    atmosphere_sun_light=True,light_source_angle=3.1,contact_shadow_length=.025,indirect_lighting_intensity=1.35)
sky=spawn(u.SkyAtmosphere,'Daylight sky',(0,0,0))
sky.set_folder_path('Light')
sky=spawn(u.SkyLight,'Diffuse sky',(0,0,4700))
sky.set_folder_path('Light')
sc=sky.get_component_by_class(u.SkyLightComponent)
sc.set_mobility(u.ComponentMobility.MOVABLE)
optional(sc,real_time_capture=True,intensity=1.1,lower_hemisphere_is_black=False)
light(u.RectLight,'Window • soft key',(6360,0,5070),R(-26,180),15900,(.86,.92,1),22900,
    source_width=7900,source_height=4850,contact_shadow_length=.032)
light(u.RectLight,'Ceiling • reflected daylight',(-1300,-650,8510),R(-87,0),5300,(1,.92,.8),18100,
    source_width=10400,source_height=8300,cast_shadows=True)
light(u.RectLight,'Wall • warm bounce',(-6530,2000,2030),R(-16,-10),2450,(1,.9,.81),14000,
    source_width=8200,source_height=3400,cast_shadows=False)
for i in range(5):
    light(u.PointLight,'Workbench %02d'%i,((-0.905+.08*i)*3600,-5705,356),R(),5.0,(1,.60,.26),690,
        source_radius=13,soft_source_radius=32,cast_shadows=i==2)
pp=spawn(u.PostProcessVolume,'Film • neutral interior',(0,0,200))
props(pp,unbound=True)
s=pp.get_editor_property('settings')
for k,v in dict(motion_blur_amount=0,bloom_intensity=.18,vignette_intensity=.24,auto_exposure_bias=0,
                auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,auto_exposure_apply_physical_camera_exposure=False,
                auto_exposure_min_brightness=1,auto_exposure_max_brightness=1,
                lumen_scene_view_distance=21000,lumen_scene_lighting_quality=1.5,
                lumen_scene_detail=1.35,ambient_occlusion_intensity=.75).items():
    optional(s,**{'override_'+k:True,k:v})
props(pp,settings=s)
cam=spawn(u.CameraActor,'Floor • hero',(-5160,32,187),R(4,0))
props(cam.get_component_by_class(u.CameraComponent),field_of_view=86)
spawn(u.PlayerStart,'Start',(-4860,0,94))
print('TD actors',len(actors.get_all_level_actors()))
assert u.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/LivingRoom')
print('TD saved level')
# x and y are Blender coordinates in mm, z is measured from floor. Convert to UE cm at 36:1.
layout=[
 ('Battery','Батарейка AA',42,-1301,8,103,9.5),
 ('Clip','Скрепка',-71,-1304,1.3,64,.7),
 ('Coin','Монета',-140,-1220,1.5,99,2.5),
 ('BottleCap','Крышка',190,-1140,7.3,105,3.4),
 ('Button','Пуговица',244,-1179,2,30,.65),
 ('Pencil','Карандаш',-218,-1033,4.3,126,4.2),
 ('Dice','Игральный кубик',-293,-937,8,24,1.7),
 ('Eraser','Ластик',-166,-571,13.5,78,3.6),
 ('Spool','Катушка ниток',-1244,-768,14,0,6.2),
 ('Nut','Гайка',-1293,-720,3.6,0,3.4),
 ('Marble','Стеклянный шарик',-111,-1130,8.3,45,2.6),
 ('Cork','Пробка',356,-590,20,105,1.5),
 ('Battery','Батарейка AA',128,-699,17.4,82,9.5),
 ('Coin','Монета',182,-635,11,0,2.5),
 ('Clip','Скрепка',-1150,-864,1.4,17,.7),
 ('Dice','Игральный кубик',-1220,-694,8.3,71,1.7),
 ('Button','Пуговица',39,24,11.2,11,.65),
 ('Cork','Пробка',1409,295,11,60,1.5),
 ('Pencil','Карандаш',1220,-97,4.6,-7,4.2),
 ('BottleCap','Крышка',-894,145,16.4,55,3.4)]
seen=set()
items=[]
for model,label,x,y,z,yaw,mass in layout:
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
