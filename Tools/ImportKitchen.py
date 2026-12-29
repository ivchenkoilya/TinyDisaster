"""Kitchen Chaos · 5.9 legacy FBX, no changes to the persistent level."""
from pathlib import Path
import unreal as u
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Kitchen'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
folder='/Game/Kitchen'
lib.make_directory(folder)
def props(o,**args):
    for k,v in args.items():o.set_editor_property(k,v)
    return o
def node(kind,x,y,**kw):return props(mel.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**kw)
def value(f,y):return node('Constant',-360,y,r=f)
def col(c,y):return node('Constant3Vector',-670,y,constant=u.LinearColor(*c,1.))
def wire(src,dst,pin,out=''):assert mel.connect_material_expressions(src,out,dst,pin)
def send(src,pin,out=''):assert mel.connect_material_property(src,out,getattr(u.MaterialProperty,'MP_'+pin))
def material(name):
    p=folder+'/M_'+name
    if lib.does_asset_exist(p):
        obj=lib.load_asset(p)
        mel.delete_all_material_expressions(obj)
        return obj
    return tools.create_asset('M_'+name,folder,u.Material,u.MaterialFactoryNew())
def sample(name,y,kind='COLOR',coord=None):
    tex=lib.load_asset('/Game/Textures/'+name)
    assert tex,name
    n=node('TextureSample',-1240,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
    if coord:wire(coord,n,'UVs')
    return n
def mul(a,b,y,p=''):
    v=node('Multiply',-390,y)
    wire(a,v,'A',p)
    wire(b,v,'B')
    return v
usage_only='-TDUsageOnly' in u.SystemLibrary.get_command_line()
custom={}
for label,tint,roughness,source in [
 ('Stone',(.58,.64,.62),.43,'Plaster'),('Quartz',(.95,.91,.82),.27,'Plaster'),
 ('Sage',(.16,.337,.29),.36,'Wood'),('Olive',(.27,.309,.062),.38,'Plaster'),
 ('Red',(.73,.048,.017),.26,'Plaster'),('Glassware',(.29,.58,.62),.115,None),
 ('Pool',(.039,.269,.351),.126,None),('Burner',(.21,.045,.018),.26,None),
 ('Fog',(.81,.87,.92),.7,None),('View',(.95,.87,.82),.48,None)]:
    if usage_only:continue
    if '-TDWaterOnly' in u.SystemLibrary.get_command_line() and label!='Pool':
        custom[label]=lib.load_asset(folder+'/M_'+label)
        continue
    m=material(label)
    custom[label]=m
    if source:
        send(mul(sample(source+'_BaseColor',-640),col(tint,-350),-495,'RGB'),'BASE_COLOR')
        send(sample(source+'_NormalDX',-102,'NORMAL'),'NORMAL','RGB')
        send(mul(sample(source+'_Roughness',280,'MASKS'),value(roughness*1.56,565),364,'R'),'ROUGHNESS')
    elif label=='View':
        props(m,two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
        light=node('ScalarParameter',-736,40,parameter_name='Sun',default_value=2.)
        send(mul(sample('Courtyard',-310),light,-170,'RGB'),'EMISSIVE_COLOR')
    else:
        send(col(tint,-740),'BASE_COLOR')
        send(value(roughness,-340),'ROUGHNESS')
        if label=='Burner':
            gain=node('ScalarParameter',-762,40,parameter_name='Heat',default_value=0.)
            send(mul(col((1,.072,.009),-193),gain,-70),'EMISSIVE_COLOR')
        else:
            props(m,two_sided=True,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
            if label=='Pool':
                props(m,screen_space_reflections=True)
                # Opposing wave trains on the same UVs. No per-frame render targets.
                pos=node('WorldPosition',-2540,1370)
                tex=u.load_object(None,'/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n.water_n')
                assert tex
                print('TD_WATER_NORMAL',tex.get_editor_property('compression_settings'))
                def ripple(tile,x,y,row):
                    coord=node('TextureCoordinate',-2420,row,u_tiling=tile,v_tiling=tile)
                    pan=node('Panner',-2050,row,speed_x=x,speed_y=y)
                    wire(coord,pan,'Coordinate')
                    n=node('TextureSample',-1610,row,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                    wire(pan,n,'UVs')
                    return n
                a=ripple(.72,.041,-.112,2120)
                b=ripple(1.37,-.09,.062,2630)
                combined=node('Add',-1140,2260)
                wire(a,combined,'A','RGB')
                wire(b,combined,'B','RGB')
                n=mul(combined,col((.43,.43,1.),2670),2330)
                unit=node('Normalize',-201,2170)
                wire(n,unit,'')
                send(unit,'NORMAL')
                f=node('Fresnel',-890,-195,exponent=2.3,base_reflect_fraction=.48)
                send(f,'OPACITY')
                dot=node('DotProduct',-1530,1350)
                wire(pos,dot,'A')
                wire(col((.0021,.0011,.0003),1690),dot,'B')
                add=node('Add',-1090,1120)
                wire(dot,add,'A')
                wire(node('Time',-1520,1050),add,'B')
                wave=node('Sine',-788,1200,period=1.55)
                wire(add,wave,'')
                send(mul(wave,col((0.,0.,6.),1390),1190),'WORLD_POSITION_OFFSET')
            else:send(value(.15 if label=='Fog' else .32,196),'OPACITY')
            if label=='Fog':send(col((.3,.37,.38),540),'EMISSIVE_COLOR')

    assert lib.save_loaded_asset(m,False)
    print('TD_KITCHEN_MATERIAL',label)
if not usage_only and '-TDMaterialsOnly' not in u.SystemLibrary.get_command_line():
    for path in sorted(base.glob('SM_*.fbx')):
        name=path.stem[3:]
        if '-TDWaterOnly' in u.SystemLibrary.get_command_line() and name!='Puddle':continue
        if '-TDFittingsOnly' in u.SystemLibrary.get_command_line() and name not in ('Casework','Galley'):continue
        if '-TDPortalsOnly' in u.SystemLibrary.get_command_line() and name not in ('Contact','OpenPlan'):continue
        if '-TDGeometryOnly' in u.SystemLibrary.get_command_line() and name in ('Contact','OpenPlan'):continue
        if '-TDCaseworkOnly' in u.SystemLibrary.get_command_line() and name!='Casework':continue
        if lib.does_asset_exist(folder+'/'+path.stem):
            info=lib.load_asset(folder+'/'+path.stem).get_editor_property('asset_import_data')
            if isinstance(info,u.FbxStaticMeshImportData):props(info,import_uniform_scale=36.)
        opt=props(u.FbxImportUI(),automated_import_should_detect_type=False,
                  mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,
                  import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
        props(opt.get_editor_property('static_mesh_import_data'),combine_meshes=True,auto_generate_collision=False,
              generate_lightmap_u_vs=False,build_nanite=(name=='OpenPlan'),remove_degenerates=True,import_uniform_scale=36.,
              convert_scene=True,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        task=props(u.AssetImportTask(),filename=str(path),destination_path=folder,automated=True,options=opt,
                   factory=u.FbxFactory(),save=False,replace_existing=True,replace_existing_settings=True)
        tools.import_asset_tasks([task])
        assert task.imported_object_paths,path
        obj=lib.load_asset(folder+'/'+path.stem)
        slots=list(obj.get_editor_property('static_materials'))
        for i,slot in enumerate(slots):
            key=str(slot.get_editor_property('material_slot_name')).split('.')[0]
            if key=='Structure':key='Ink'
            if name=='Galley' and key=='Glass':key='View'
            if name=='OpenPlan' and key=='Leaf_001':key='Leaf'
            mat=custom.get(key)
            if not mat:
                gear=key in ('Tape','Wire','Cloth','Oat','Honey','Gold')
                mat=lib.load_asset(('/Game/Gear/M_Gear_' if gear else '/Game/Surfaces/M_')+key)
            assert mat,(name,key)
            slots[i]=props(slot.copy(),material_interface=mat)
        props(obj,static_materials=slots)
        if name in ('Berry','Wafer','Lid','Roll'):
            meshes.remove_collisions(obj)
            meshes.add_simple_collisions(obj,u.ScriptCollisionShapeType.SPHERE if name=='Berry' else u.ScriptCollisionShapeType.BOX)
            assert meshes.get_simple_collision_count(obj)==1
        else:
            props(obj.get_editor_property('body_setup'),collision_trace_flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE,
                  double_sided_geometry=True)
        print('TD_KITCHEN_MESH',name,obj.get_bounds().origin,obj.get_bounds().box_extent)
        exp={'Puddle':1000,'Casework':6975,'Galley':8925,'OpenPlan':8712,'Contact':8712,'Dining':3567,'Pantry':8062,'Appliances':7925}
        if name in exp:assert abs(obj.get_bounds().box_extent.x/exp[name]-1.)<.015,(name,'unexpected scale')
        assert lib.save_loaded_asset(obj,False)
# Explicit flags are required in cooked builds, which cannot compile new permutations.
for path in [folder+'/M_'+key for key in ('Stone','View','Sage','Olive','Red')]+['/Game/Gear/M_Gear_Cloth','/Game/Gear/M_Gear_Gold']:
    surface=lib.load_asset(path)
    assert surface,path
    mel.set_material_usage(surface,u.MaterialUsage.MATUSAGE_NANITE)
    assert lib.save_loaded_asset(surface,False)
    print('TD_KITCHEN_USAGE',path)
# Whole-room sections are costly in the non-Nanite virtual shadow marking pass.
# Keep exact fallback triangles for capsule sweeps and individual grout seams.
for name in ('Galley','Dining'):
    sm=lib.load_asset(folder+'/SM_'+name)
    opts=sm.get_editor_property('nanite_settings')
    if not opts.get_editor_property('enabled'):
        props(opts,enabled=True,fallback_target=u.NaniteFallbackTarget.PERCENT_TRIANGLES,
              fallback_percent_triangles=1.,fallback_relative_error=0.)
        props(sm,nanite_settings=opts)
        assert lib.save_loaded_asset(sm,False)
        print('TD_KITCHEN_NANITE',name)
print('TD_KITCHEN_IMPORT_OK')
