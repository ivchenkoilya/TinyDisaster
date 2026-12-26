"""Unreal Editor Python commandlet. -TDStage=room|props|explorer|audio|all"""
from pathlib import Path
import unreal as u, json, re
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'
cmd=u.SystemLibrary.get_command_line()
m=re.search(r'-TDStage=(\w+)',cmd)
stage=m[1] if m else 'all'
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
def setp(obj,**keys):
    for k,v in keys.items():
        obj.set_editor_property(k,v)
    return obj
def load(folder,name):
    return lib.load_asset(folder+'/'+name)
def ingest(path,folder,options=None):
    lib.make_directory(folder)
    task=setp(u.AssetImportTask(),filename=str(path),destination_path=folder,automated=True,save=True,replace_existing=True)
    if options:
        setp(task,options=options,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    print('TD imported',path.stem,task.imported_object_paths)
    o=load(folder,path.stem)
    assert o, path
    return o
def newmat(name):
    folder='/Game/Surfaces'
    if lib.does_asset_exist(folder+'/'+name):
        mat=load(folder,name)
        mel.delete_all_material_expressions(mat)
        return mat
    return tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
def matnode(mat,kind,x,y,**kw):
    return setp(mel.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**kw)
def wire(a,b,pin,out=''):
    assert mel.connect_material_expressions(a,out,b,pin),(a,b,pin)
def send(a,pin,out=''):
    assert mel.connect_material_property(a,out,getattr(u.MaterialProperty,'MP_'+pin)),(a,pin)
def surfaces():
    maps={}
    for path in sorted((root/'Surfaces').glob('*.jpg')):
        if stage=='polish':
            maps[path.stem]=load('/Game/Textures',path.stem)
            continue
        tex=ingest(path,'/Game/Textures')
        if path.stem.endswith('NormalDX'):
            setp(tex,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP,srgb=False)
        elif path.stem.endswith('Roughness'):
            setp(tex,compression_settings=u.TextureCompressionSettings.TC_MASKS,srgb=False)
        lib.save_loaded_asset(tex,False)
        maps[path.stem]=tex
    colors=json.loads((root/'Room'/'palette.json').read_text())
    spec={
        'Floor':('Floor',1.2,(1,1,1)), 'Oak':('Wood',.39,(2.5,2.26,2.03)),
        'Walnut':('Wood',.52,(.55,.46,.35)), 'Rug':('Sofa',.17,(.35,.36,.39)),
        'Sofa':('Sofa',.2,(.09,.095,.11)), 'Linen':('Sofa',.175,(1.1,1,.85)),
        'Cardboard':('Cardboard',.34,(.81,.73,.80)), 'Plaster':('Plaster',1,(2,2.15,2.4)),
        'Curtain':('Curtain',.25,(1,1,1)), 'Canvas':('Curtain',.19,(.87,.8,.66)),
        'Steel':('Metal',.18,(2.8,2.7,2.4)), 'Velvet':('Sofa',.14,(.19,.23,.14))}
    lib.make_directory('/Game/Surfaces')
    for name,pal in colors.items():
        if stage=='polish' and name not in ('Plaster','Rug','Oak','Floor','Glass','Curtain','Leaf','Moss'):continue
        mat=newmat('M_'+name)
        setp(mat,two_sided=name in ['Curtain','Leaf','Moss','Paper','Canvas','Plaster','Linen','Rug'])
        def node(*args,**kw):return matnode(mat,*args,**kw)
        if name in spec:
            fam,size,tint=spec[name]
            uv=node('TextureCoordinate',-1200,0,u_tiling=1/size,v_tiling=1/size)
            def smp(key,y,typ):
                t=node('TextureSample',-910,y,texture=maps[fam+'_'+key],sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+typ))
                wire(uv,t,'UVs')
                return t
            col=smp('BaseColor',-380,'COLOR')
            mul=node('Multiply',-300,-310)
            wire(col,mul,'A','RGB')
            wire(node('Constant3Vector',-585,-160,constant=u.LinearColor(*tint,1)),mul,'B')
            if name in ('Oak','Plaster'):
                blend=node('LinearInterpolate',-115,-340,const_alpha=.32 if name=='Oak' else .78)
                wire(mul,blend,'A')
                wire(node('Constant3Vector',-480,-600,constant=u.LinearColor(*pal['linear'],1)),blend,'B')
                send(blend,'BASE_COLOR')
            else:send(mul,'BASE_COLOR')
            send(smp('NormalDX',410,'NORMAL'),'NORMAL','RGB')
            rough=smp('Roughness',10,'MASKS')
            adj=node('Multiply',-310,95,const_b=.77 if name=='Floor' else .91)
            wire(rough,adj,'A','R')
            send(adj,'ROUGHNESS')
        else:
            send(node('Constant3Vector',-390,-300,constant=u.LinearColor(*pal['linear'],1)),'BASE_COLOR')
            send(node('Constant',-300,50,r=pal['roughness']),'ROUGHNESS')
        if name in ['Brass','Steel','Screen']:
            send(node('Constant',-300,-60,r=.88 if name!='Screen' else .32),'METALLIC')
        if name in ['Bulb','Blueglass','Sky','Facade','Curtain','Leaf','Moss']:
            scale={'Bulb':22,'Sky':8,'Curtain':.39,'Facade':1.75,'Blueglass':2.6,'Leaf':.62,'Moss':.48}[name]
            send(node('Constant3Vector',-410,230,constant=u.LinearColor(*[c*scale for c in pal['linear']],1)),'EMISSIVE_COLOR')
        mel.set_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE)
        if '-nullrhi' not in cmd.lower():mel.recompile_material(mat)
        lib.save_loaded_asset(mat,False)
        print('TD material',name)
def mesh(path,room):
    folder='/Game/'+('Room' if room else 'Props')
    opt=setp(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
             import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    data=opt.get_editor_property('static_mesh_import_data')
    setp(data,combine_meshes=True,auto_generate_collision=not room,generate_lightmap_u_vs=False,
         build_nanite=room and path.stem not in ['Apartment','AreaRug'],remove_degenerates=True,import_uniform_scale=36.0,convert_scene=True,
         normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    obj=ingest(path,folder,opt)
    print('TD bounds',obj.get_bounds().origin,obj.get_bounds().box_extent)
    for i,slot in enumerate(obj.get_editor_property('static_materials')):
        name=str(slot.get_editor_property('material_slot_name')).split('.')[0]
        if path.stem=='Marble' and name=='Blueglass':name='Glass'
        print('TD slot',i,name)
        if lib.does_asset_exist('/Game/Surfaces/M_'+name):
            obj.set_material(i,load('/Game/Surfaces','M_'+name))
        else:
            print('TD unmatched',name)
    if room:
        setp(obj.get_editor_property('body_setup'),collision_trace_flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    else:
        if path.stem=='Marble':
            meshes.remove_collisions(obj)
            meshes.add_simple_collisions(obj,u.ScriptCollisionShapeType.SPHERE)
        print('TD collisions',path.stem,meshes.get_simple_collision_count(obj))
    lib.save_loaded_asset(obj,False)
if stage in ['all','surfaces','room','polish']:surfaces()
if stage=='exterior':
    for name in ['Apartment','Neighbourhood']:mesh(root/'Room'/'Parts'/(name+'.fbx'),True)
    sm=load('/Game/Props','Marble')
    sm.set_material(0,load('/Game/Surfaces','M_Glass'))
    lib.save_loaded_asset(sm,False)
if stage in ['all','mesh','room','models']:
    for f in sorted((root/'Room'/'Parts').glob('*.fbx')):mesh(f,True)
if stage in ['all','props','models']:
    for f in sorted((root/'Props').glob('*.fbx')):mesh(f,False)
if stage in ['all','audio','models']:
    for f in sorted((root/'Audio').glob('*.wav')):
        snd=ingest(f,'/Game/Audio')
        if f.stem=='Room':
            setp(snd,looping=True)
            lib.save_loaded_asset(snd,False)
if stage in ['all','explorer']:
    filename=str(root/'Explorer'/'import_explorer.py')
    exec(compile(open(filename,'rb').read(),filename,'exec'),{'__file__':filename})
print('TD DONE',stage)
