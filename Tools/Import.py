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
    task=setp(u.AssetImportTask(),filename=str(path),destination_path=folder,automated=True,save=options is None,replace_existing=True)
    if options:
        setp(task,options=options,factory=u.FbxFactory(),replace_existing_settings=True)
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
    for path in sorted(p for d in [root/'Surfaces',root/'PropMaps',root/'Room'/'CC0',root/'Wide'/'CC0'] for p in d.glob('*.jpg')):
        key=path.stem
        exists=lib.does_asset_exist('/Game/Textures/'+key)
        if stage in ['polish','finish','domestic'] and exists:
            tex=load('/Game/Textures',key)
        else:tex=ingest(path,'/Game/Textures')
        if key.endswith(('NormalDX','_N')):
            setp(tex,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP,srgb=False)
        elif key.endswith(('Roughness','_R','_Alpha')):
            setp(tex,compression_settings=u.TextureCompressionSettings.TC_MASKS,srgb=False)
        else:setp(tex,compression_settings=u.TextureCompressionSettings.TC_DEFAULT,srgb=True)
        lib.save_loaded_asset(tex,True)
        maps[key]=tex
    if stage=='maps':return
    colors=json.loads((root/'Room'/'palette.json').read_text())
    spec={
        'Floor':('Floor',.88,(.83,.81,.87)), 'Oak':('Wood',.37,(2.98,2.58,2.14)),
        'Walnut':('Wood',.52,(.55,.46,.35)), 'Rug':('Pile',.18,(.31,.36,.45)),
        'Sofa':('Sofa',.15,(.145,.14,.155)), 'Linen':('Knit',.23,(4.6,4.7,5.15)),
        'Cardboard':('Cardboard',.34,(.81,.73,.80)), 'Plaster':('Plaster',1,(2,2.15,2.4)),
        'Curtain':('Curtain',.25,(1,1,1)), 'Canvas':('Curtain',.19,(.87,.8,.66)),
        'Steel':('Metal',.18,(2.8,2.7,2.4)), 'Velvet':('Weave',.44,(.84,.82,.82)),
        'PileShadow':('Pile',.05,(.16,.18,.26)), 'PileMid':('Pile',.05,(.35,.39,.49)),
        'PileLight':('Pile',.05,(.53,.61,.77))}
    added=['Notebook','AngleLamp','Parcel','Lounge','Binder','Seat','Spectacles','Library','DisplayShelf','Office','Pendant','Stationery','Pachira','Framed','SideTable','WallClock']
    imported=['BookPrint','Pages','Foliage','Succulent','Clock','ClayPot']+added
    spec['Obsidian']=('Cap',.145,(.035,.033,.032))
    for name in imported:spec[name]=(name,1,(1,1,1))
    loose=json.loads((root/'PropMaps'/'slots.json').read_text())
    for name,entry in loose.items():spec[name]=(entry['maps'],1,tuple(entry['tint']))
    for name in list(spec)+['Courtyard','Sheer']:
        colors.setdefault(name,dict(linear=[1,.96,.89],roughness=.72))
    lib.make_directory('/Game/Surfaces')
    for name,pal in colors.items():
        if stage=='domestic' and name not in added+['Obsidian']:continue
        if stage=='finish' and name not in ('Plaster','Rug','Oak','Sofa','Floor','Glass','Curtain','Linen','Sheer','Courtyard','PileMid','PileShadow','PileLight'):continue
        mat=newmat('M_'+name)
        setp(mat,two_sided=name in ['Sheer','Courtyard','Foliage','Leaf','Moss','Canvas','Plaster','Linen','Rug'] or name.startswith('Pile'))
        def node(*args,**kw):return matnode(mat,*args,**kw)
        if name=='Courtyard':
            setp(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT)
            tex=node('TextureSample',-800,-180,texture=maps[name])
            m=node('Multiply',-510,-180,const_b=2.85)
            wire(tex,m,'A','RGB')
            lift=node('Add',-200,-180,const_b=.08)
            wire(m,lift,'A')
            send(lift,'EMISSIVE_COLOR')
        elif name=='Sheer':
            setp(mat,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE)
            send(node('Constant3Vector',-410,-180,constant=u.LinearColor(.75,.72,.66,1)),'BASE_COLOR')
            send(node('Constant3Vector',-410,70,constant=u.LinearColor(.44,.46,.48,1)),'EMISSIVE_COLOR')
            send(node('Constant',-220,220,r=.23),'OPACITY')
        elif name in spec:
            fam,size,tint=spec[name]
            uv=node('TextureCoordinate',-1200,0,u_tiling=1/size,v_tiling=1/size)
            def smp(key,y,typ):
                if fam in imported:key={'BaseColor':'Diff','NormalDX':'N','Roughness':'R'}.get(key,key)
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
            adj=node('Multiply',-310,95,const_b=loose.get(name,{}).get('roughness',{'Floor':.87,'Obsidian':.77}.get(name,.96)))
            wire(rough,adj,'A','R')
            send(adj,'ROUGHNESS')
            if name in ('Foliage','Pachira'):
                setp(mat,blend_mode=u.BlendMode.BLEND_MASKED,two_sided=True)
                send(smp('Alpha',730,'MASKS'),'OPACITY_MASK','R')
            if name in loose:send(node('Constant',-300,-60,r=loose[name]['metallic']),'METALLIC')
        else:
            send(node('Constant3Vector',-390,-300,constant=u.LinearColor(*pal['linear'],1)),'BASE_COLOR')
            send(node('Constant',-300,50,r=pal['roughness']),'ROUGHNESS')
        if name in ['Brass','Steel','Screen']:
            send(node('Constant',-300,-60,r=.88 if name!='Screen' else .32),'METALLIC')
        if name in ('Floor','Screen'):
            send(node('Constant',-245,260,r=.26 if name=='Floor' else .14),'SPECULAR')
        if name in ['Bulb','Blueglass','Sky','Facade','Curtain']:
            scale={'Bulb':22,'Sky':8,'Curtain':.39,'Facade':1.75,'Blueglass':2.6}[name]
            send(node('Constant3Vector',-410,230,constant=u.LinearColor(*[c*scale for c in pal['linear']],1)),'EMISSIVE_COLOR')
        if name!='Sheer':mel.set_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE)
        if name.startswith('Pile'):mel.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        if '-nullrhi' not in cmd.lower():mel.recompile_material(mat)
        lib.save_loaded_asset(mat,False)
        print('TD material',name)
def mesh(path,room):
    folder='/Game/'+('Room' if room else 'Props')
    if room and path.stem in ('PaperTrail','ReadingTable'):folder+='/Set'
    if lib.does_asset_exist(folder+'/'+path.stem):
        # The legacy importer prefers a mesh's saved settings on reimport.
        info=load(folder,path.stem).get_editor_property('asset_import_data')
        if isinstance(info,u.FbxStaticMeshImportData):setp(info,import_uniform_scale=36.)
    opt=setp(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
             import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    data=opt.get_editor_property('static_mesh_import_data')
    setp(data,combine_meshes=True,auto_generate_collision=not room,generate_lightmap_u_vs=False,
         build_nanite=room and path.stem not in ['Apartment','ApartmentWide','Voile','Park','Brush','Robot','Dock'],remove_degenerates=True,import_uniform_scale=36.0,convert_scene=True,
         normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    obj=ingest(path,folder,opt)
    # UE can use the previous importer's scale during the first atomic
    # reimport after a change of FBX backend. Check the result before save.
    minimum=50 if room else 12
    def extent(sm):
        v=sm.get_bounds().box_extent
        return max(v.x,v.y,v.z)
    assert extent(obj)>=minimum,(path.stem,extent(obj))
    print('TD bounds',obj.get_bounds().origin,obj.get_bounds().box_extent)
    if path.stem=='LivingShell':
        b=obj.get_bounds().box_extent
        assert abs(b.x/8712-1)<.04 and abs(b.y/20952-1)<.04,'Unexpected shell scale'
    if path.stem=='Apartment':assert abs(obj.get_bounds().box_extent.x-8712)<1,'Unexpected apartment scale'
    if path.stem=='ReadingTable':assert abs(obj.get_bounds().box_extent.y-2016)<2,'Unexpected table scale'
    slots=list(obj.get_editor_property('static_materials'))
    for i,orig in enumerate(slots):
        slot=orig.copy()
        name=str(slot.get_editor_property('material_slot_name')).split('.')[0]
        if path.stem=='Marble' and name=='Blueglass':name='Glass'
        print('TD slot',i,name)
        if lib.does_asset_exist('/Game/Surfaces/M_'+name):
            slots[i]=setp(slot,material_interface=load('/Game/Surfaces','M_'+name))
        else:
            print('TD unmatched',name)
    setp(obj,static_materials=slots)
    if room:
        setp(obj.get_editor_property('body_setup'),collision_trace_flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    else:
        if path.stem=='Marble':
            meshes.remove_collisions(obj)
            meshes.add_simple_collisions(obj,u.ScriptCollisionShapeType.SPHERE)
        print('TD collisions',path.stem,meshes.get_simple_collision_count(obj))
    lib.save_loaded_asset(obj,False)
if stage in ['all','surfaces','room','polish','finish','maps','domestic']:surfaces()
if stage in ('all','release'):
    for diffuse in sorted((root/'Workshop').glob('Tool_*_D.jpg')):
        name=diffuse.stem[:-2]
        mat=newmat('M_'+name)
        for k,y,kind,compression in [('D',-400,'COLOR','DEFAULT'),('MR',0,'MASKS','MASKS'),('N',400,'NORMAL','NORMALMAP')]:
            path=diffuse.parent/(name+'_'+k+'.jpg')
            tex=ingest(path,'/Game/Textures')
            setp(tex,srgb=k=='D',compression_settings=getattr(u.TextureCompressionSettings,'TC_'+compression))
            if k=='N':setp(tex,flip_green_channel=True)
            lib.save_loaded_asset(tex,False)
            t=matnode(mat,'TextureSample',-600,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
            if k=='MR':
                send(t,'ROUGHNESS','G')
                send(t,'METALLIC','B')
            else:send(t,'NORMAL' if k=='N' else 'BASE_COLOR','RGB')
        mel.set_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE)
        lib.save_loaded_asset(mat,False)
    mesh(root/'Workshop'/'BenchDetail.fbx',True)
    mesh(root/'Decor'/'LivedIn.fbx',True)
if stage in ['all','wide','domestic','windows']:
    for f in sorted((root/'Wide'/'Parts').glob('*.fbx')):
        if f.stem=='ApartmentWide' or (stage=='windows' and f.stem not in ('Voile','LivingShell')):continue
        mesh(f,True)
if stage in ['all','windows','domestic','wide','rug']:
    for name in ('LivingShell','AreaRug'):
        sm=load('/Game/Room',name)
        if not sm:continue
        nanite=sm.get_editor_property('nanite_settings')
        # Nanite's automatic fallback decimates the room-sized mesh far
        # enough to put players through the floor at miniature scale.
        setp(nanite,enabled=True,fallback_target=u.NaniteFallbackTarget.PERCENT_TRIANGLES,
             fallback_percent_triangles=1.,fallback_relative_error=0.)
        setp(sm,nanite_settings=nanite)
        lib.save_loaded_asset(sm,False)
if stage in ['all','kit']:
    for f in sorted((root/'Kit').glob('*.fbx')):mesh(f,f.stem not in ('Gear','Chip'))
    for f in sorted((root/'Vacuum').glob('*.fbx')):mesh(f,True)
if stage=='shell':mesh(root/'Room'/'Parts'/'Apartment.fbx',True)
if stage=='objects':
    mesh(root/'Room'/'Parts'/'ReadingTable.fbx',True)
    mesh(root/'Room'/'Paper'/'PaperTrail.fbx',True)
if stage=='table':
    for n in ('Apartment','ReadingTable'):mesh(root/'Room'/'Parts'/(n+'.fbx'),True)
    mesh(root/'Room'/'Paper'/'PaperTrail.fbx',True)
if stage in ['all','detail']:
    for path in [root/'Outside'/'Park.fbx',root/'Pile'/'Loops.fbx',root/'Room'/'Paper'/'PaperTrail.fbx']:
        mesh(path,True)
if stage=='exterior':
    for name in ['Apartment','Neighbourhood']:mesh(root/'Room'/'Parts'/(name+'.fbx'),True)
    sm=load('/Game/Props','Marble')
    sm.set_material(0,load('/Game/Surfaces','M_Glass'))
    lib.save_loaded_asset(sm,False)
if stage in ['all','mesh','room','models']:
    for f in sorted((root/'Room'/'Parts').glob('*.fbx')):
        if f.stem!='Neighbourhood':mesh(f,True)
if stage in ['all','props','models']:
    for f in sorted((root/'Props').glob('*.fbx')):mesh(f,False)
if stage in ['all','audio','models','domestic','foley','houseaudio','popaudio','title']:
    for f in sorted((root/'Audio').glob('*.wav')):
        if stage=='title' and f.stem!='Afterglow':continue
        if stage=='popaudio' and not f.stem.startswith('Pop'):continue
        if stage=='houseaudio' and f.stem not in ['HouseStep1','HouseStep2','DoorOpen','HouseCloth','SeatCreak','CatCall','CatPurr','FanLoop','HouseFall','HouseRumble']:continue
        if stage=='foley' and f.stem not in ['Grapnel','Tension','Canopy','SwitchOn','Satchel','Bandage','Coil','Tumble']:continue
        if stage=='domestic' and f.stem not in ['Vacuum','VacuumAlert','VacuumCatch','Climb','Confirm']:continue
        snd=ingest(f,'/Game/Audio')
        if f.stem in ['Room','Vacuum','CatPurr','FanLoop','Afterglow','PopMenu','PopWander','PopPulse']:
            setp(snd,looping=True)
            lib.save_loaded_asset(snd,False)
if stage in ['all','explorer']:
    filename=str(root/'Explorer'/'import_explorer.py')
    exec(compile(open(filename,'rb').read(),filename,'exec'),{'__file__':filename})
print('TD DONE',stage)
