"""Pop art only. Use the UE PythonScript commandlet, legacy FBX, no map writes."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
folder='/Game/Pop'
lib.make_directory(folder)
def props(obj,**kw):
    for k,v in kw.items():obj.set_editor_property(k,v)
    return obj
def material(name):
    path=folder+'/'+name
    if lib.does_asset_exist(path):
        m=lib.load_asset(path)
        mel.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
def node(kind,x,y,**kw):
    return props(mel.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**kw)
def out(v,name,pin=''):assert mel.connect_material_property(v,pin,getattr(u.MaterialProperty,'MP_'+name))
def link(a,b,target,pin=''):assert mel.connect_material_expressions(a,pin,b,target)
def vec(x,y,c):return node('Constant3Vector',x,y,constant=u.LinearColor(*c,1.))
def fetch(path):
    obj=lib.load_asset(path)
    assert obj,path
    return obj

# Yarn normal at tabletop scale. A second, contrasting scan breaks up the repeat.
m=material('M_Twill')
def sample(name,y,uv,kind):
    tex=node('TextureSample',-1090,y,texture=fetch('/Game/Textures/'+name),
             sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
    link(uv,tex,'UVs')
    return tex
xy=node('ComponentMask',-2180,90,r=True,g=True,b=False,a=False)
link(node('WorldPosition',-2500,90),xy,'')
def projected(scale,y):
    uv=node('Multiply',-1540,y,const_b=scale/3600.)
    link(xy,uv,'A')
    return uv
fine=projected(7.35,140)
mix=node('LinearInterpolate',-740,-365,const_alpha=.165)
link(sample('Pile_BaseColor',-345,fine,'COLOR'),mix,'A','RGB')
link(sample('Rug_BaseColor',-688,projected(2.1,-690),'COLOR'),mix,'B','RGB')
tint=node('Multiply',-300,-280)
link(mix,tint,'A')
link(vec(-680,-128,(.48,.52,.60)),tint,'B')
out(tint,'BASE_COLOR')
out(sample('Pile_NormalDX',358,fine,'NORMAL'),'NORMAL','RGB')
out(sample('Pile_Roughness',40,fine,'MASKS'),'ROUGHNESS','R')
out(node('Constant',-300,257,r=.19),'SPECULAR')
mel.set_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE)
mel.set_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
assert lib.save_loaded_asset(m,False)

materials={name:fetch('/Game/Surfaces/M_'+suffix) for name,suffix in
           dict(Kraft='Cardboard',Ivory='Ivory',Ink='Ink',Moss='Moss',Cork='P_Cork').items()}
for key,rgb in dict(Teal=(.070,.083,.155),Vermilion=(.69,.077,.021),Beacon=(1.,.5,.18),
                     Azure=(.23,.51,.96),Night=(.019,.034,.046),Indigo=(.14,.154,.178),
                     Sky=(.42,.57,.66),Palm=(.02,.18,.196),Ocean=(.07,.36,.34),
                     Coral=(.796,.28,.10),Sun=(.965,.66,.245),Sand=(.93,.85,.67),
                     NaturalNap=(.248,.208,.17),AmberNap=(.32,.267,.21),CharcoalNap=(.18,.155,.139)).items():
    m=material('M_'+key)
    ring=key in ('Teal','Vermilion','Night')
    props(m,two_sided=not ring)
    out(vec(-430,-270,rgb),'BASE_COLOR')
    out(node('Constant',-320,-64,r=.32 if ring else .87),'ROUGHNESS')
    if ring:out(node('Constant',-320,70,r=.26),'METALLIC')
    if key=='Beacon':out(vec(-470,180,(10.,5.,1.8)),'EMISSIVE_COLOR')
    if key=='Azure':out(vec(-470,180,(.37,1.65,3.5)),'EMISSIVE_COLOR')
    if key.endswith('Nap'):mel.set_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    assert lib.save_loaded_asset(m,False)
    materials[key]=m

# ImportPrints.py supplies normalized, individually lit artwork.
posters=[]
for index in range(1,4):
    key='Print'+str(index)
    materials[key]=fetch(folder+'/M_'+key)
    posters.append('SM_'+key)
materials['Structure']=materials['Ink']
models=['SM_Den','SM_Iris','SM_Cell','SM_Selvage','SM_Nap','Dice','SM_DeskProps','SM_Structure']+posters
if '-TDInterior' in u.SystemLibrary.get_command_line():models=['SM_Den','SM_DeskProps','SM_Structure']+posters

if '-TDPopDice' in u.SystemLibrary.get_command_line():models=['Dice']
if '-TDRefreshPile' in u.SystemLibrary.get_command_line():models=['SM_Nap','Dice']
for name in models:
    die=name=='Dice'
    dest=folder
    path=root/('Props' if die else 'Pop')/(name+'.fbx')
    if lib.does_asset_exist(dest+'/'+name):
        info=fetch(dest+'/'+name).get_editor_property('asset_import_data')
        if isinstance(info,u.FbxStaticMeshImportData):props(info,import_uniform_scale=36.)
    opts=props(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
               import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    props(opts.get_editor_property('static_mesh_import_data'),combine_meshes=True,auto_generate_collision=False,
          generate_lightmap_u_vs=False,build_nanite=False,remove_degenerates=True,import_uniform_scale=36.,convert_scene=True,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task=props(u.AssetImportTask(),filename=str(path),destination_path=dest,options=opts,factory=u.FbxFactory(),
               automated=True,save=False,replace_existing=True,replace_existing_settings=True)
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,path
    mesh=fetch(dest+'/'+name)
    slots=list(mesh.get_editor_property('static_materials'))
    assert slots,name
    keys=[]
    for i,slot in enumerate(slots):
        label=str(slot.get_editor_property('material_slot_name')).split('.')[0]
        keys.append(label)
        if name=='SM_Nap':
            mat=fetch('/Game/Pop/M_Twill')
        else:
            mat=materials.get(label) or fetch('/Game/Gear/M_Gear_'+label)
        slots[i]=props(slot.copy(),material_interface=mat)
    props(mesh,static_materials=slots)
    if name in ('SM_DeskProps','SM_Structure'):
        props(mesh.get_editor_property('body_setup'),collision_trace_flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE,
              double_sided_geometry=True)
    bounds=mesh.get_bounds()
    print('TD_POP_ASSET',name,keys,bounds.origin,bounds.box_extent)
    if name=='SM_Nap':
        assert abs(bounds.box_extent.x-180)<.1 and abs(bounds.box_extent.y-180)<.1
    if die:
        assert abs(bounds.box_extent.x-25.308)<.2 and {'Ivory','Ink'}.issubset(keys),keys
        meshes.remove_collisions(mesh)
        meshes.add_simple_collisions(mesh,u.ScriptCollisionShapeType.BOX)
        assert meshes.get_simple_collision_count(mesh)==1
    assert lib.save_loaded_asset(mesh,False)
if '-TDInterior' in u.SystemLibrary.get_command_line():
    # Load the map's two updated layers without the rest of Import.py.
    for source,name in (('Workshop','BenchDetail'),('Kit','Access')):
        dest='/Game/Room'
        info=fetch(dest+'/'+name).get_editor_property('asset_import_data')
        props(info,import_uniform_scale=36.)
        props(opts.get_editor_property('static_mesh_import_data'),build_nanite=True)
        task=props(u.AssetImportTask(),filename=str(root/source/(name+'.fbx')),destination_path=dest,
                   options=opts,factory=u.FbxFactory(),automated=True,save=False,replace_existing=True,
                   replace_existing_settings=True)
        tools.import_asset_tasks([task])
        assert task.imported_object_paths,name
        mesh=fetch(dest+'/'+name)
        slots=list(mesh.get_editor_property('static_materials'))
        for i,slot in enumerate(slots):
            label=str(slot.get_editor_property('material_slot_name')).split('.')[0]
            slots[i]=props(slot.copy(),material_interface=fetch('/Game/Surfaces/M_'+label))
        props(mesh,static_materials=slots)
        props(mesh.get_editor_property('body_setup'),collision_trace_flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        assert lib.save_loaded_asset(mesh,False)
        print('TD_POP_REFRESHED',name,mesh.get_bounds())
print('TD_POP_IMPORTED')
