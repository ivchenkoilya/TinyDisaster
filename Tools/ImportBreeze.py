"""Sheers, opaque cloth and sunset. No changes to the level or to wall collision."""
import unreal as u
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
contact_only=globals().get('contact_only',False)
folder='/Game/Pop' if contact_only else '/Game/House'
def material(name):
    path=folder+'/'+name
    if lib.does_asset_exist(path):
        mat=lib.load_asset(path)
        mel.delete_all_material_expressions(mat)
        return mat
    return u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
def props(obj,**kw):
    for k,v in kw.items():obj.set_editor_property(k,v)
    return obj
def node(kind,x,y,**kw):
    return props(mel.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**kw)
def wire(src,dst,pin,output=''):
    assert mel.connect_material_expressions(src,output,dst,pin),(src,dst,pin)
def out(v,name,output=''):assert mel.connect_material_property(v,output,getattr(u.MaterialProperty,'MP_'+name))
def pair(kind,x,y,a,b):
    n=node(kind,x,y)
    wire(a,n,'A')
    wire(b,n,'B')
    return n
def vec(x,y,*v):return node('Constant3Vector',x,y,constant=u.LinearColor(*v,1))
def param(x,y,name,*v):return node('VectorParameter',x,y,parameter_name=name,default_value=u.LinearColor(*v,1))
def single(kind,x,y,a,**kw):
    o=node(kind,x,y,**kw)
    wire(a,o,'')
    return o
def scale(a,x,y,s):
    o=node('Multiply',x,y,const_b=s)
    wire(a,o,'A')
    return o

for sheer in (True,False):
    m=material(('M_Breeze' if sheer else 'M_Drape')+('Touch' if contact_only else ''))
    if sheer:
        props(m,two_sided=True,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE)
        out(vec(-430,-850,.75,.72,.66),'BASE_COLOR')
        out(param(-430,-680,'Sheen',.40,.41,.43),'EMISSIVE_COLOR')
        out(node('Constant',-300,-480,r=.23),'OPACITY')
    else:
        uv=node('TextureCoordinate',-1460,-710,u_tiling=4.,v_tiling=4.)
        for suffix,y,sampler,channel,pin in [('BaseColor',-1130,'COLOR','BASE_COLOR','RGB'),
                ('NormalDX',-820,'NORMAL','NORMAL','RGB'),('Roughness',-510,'MASKS','ROUGHNESS','R')]:
            sample=node('TextureSample',-940,y,texture=lib.load_asset('/Game/Textures/Curtain_'+suffix),
                sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+sampler))
            wire(uv,sample,'UVs')
            out(sample,channel,pin)
        mel.set_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE)

    # Both layers share the same phase, contact centres and fixed header. The
    # headings of the two windows differ by 90 degrees, hence the diagonal draft.
    pos=node('WorldPosition',-3600,250)
    angle=pair('DotProduct',-3000,-115,pos,vec(-3410,-160,.00042,.00066,.00029))
    t=scale(node('Time',-3370,-440),-3000,-361,.46)
    wave=single('Sine',-2380,-280,pair('Add',-2660,-270,t,angle))
    h=pair('DotProduct',-1760,441,pos,vec(-2090,527,0,0,1/8760))
    free=single('Saturate',-1200,440,single('OneMinus',-1460,440,h))
    wind=node('ScalarParameter',-2280,-49,parameter_name='Breeze',default_value=0.)
    draft=pair('Multiply',-1730,-192,pair('Multiply',-2010,-187,wave,wind),vec(-2030,22,-98,62,0))
    # C++ enables a contact point only while touching a fold. Affect a
    # handspan around that contact, with a small vertical component.
    pulses=[]
    for i in range(4):
        y=885+444*i
        centre=param(-3590,y,'Contact%d'%i,0,0,-40000)
        delta=pair('Subtract',-3210,y,pos,centre)
        d2=pair('DotProduct',-2920,y,delta,delta)
        fall=single('Saturate',-2230,y,single('OneMinus',-2450,y,scale(d2,-2690,y,1/(252*252))))
        envelope=pair('Multiply',-2030,y,fall,fall)
        planar=pair('Multiply',-2760,y+190,delta,vec(-3100,y+178,1.045,1.045,0.))
        bias=pair('Add',-2220,y+200,planar,vec(-2590,y+215,-42,40,21))
        pulses.append(pair('Multiply',-1730,y+78,envelope,bias))
    top=pair('Add',-1380,1110,*pulses[:2])
    bottom=pair('Add',-1380,1810,*pulses[2:])
    total=pair('Add',-1090,1210,top,bottom)
    # Keep a team of four in one fold from launching the hem through
    # the windowsill when several envelopes overlap.
    total=single('Clamp',-973,1309,total,min_default=-315.,max_default=315.)
    movement=pair('Add',-826,215,draft,total)
    out(pair('Multiply',-381,322,movement,free),'WORLD_POSITION_OFFSET')
    assert lib.save_loaded_asset(m,False)

if not contact_only:
    m=material('M_WindowHour')
    props(m,two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    photo=node('TextureSample',-1120,-400,texture=lib.load_asset('/Game/Textures/Courtyard'))
    mul=node('Multiply',-665,-187)
    wire(photo,mul,'A','RGB')
    wire(param(-1080,-33,'SkyTint',2.85,2.85,2.85),mul,'B')
    out(pair('Add',-361,-164,mul,param(-692,115,'Haze',.08,.08,.08)),'EMISSIVE_COLOR')
    mel.set_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE)
    assert lib.save_loaded_asset(m,False)
    m=material('M_SwitchedLamp')
    out(vec(-430,-180,.94,.86,.73),'BASE_COLOR')
    out(param(-415,54,'Glow',22.,14.,7.6),'EMISSIVE_COLOR')
    mel.set_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE)
    assert lib.save_loaded_asset(m,False)

    # LivingShell is the collision shell even when the resident's portal is shown.
    # Resolve section-to-slot mappings explicitly because the first LOD can reorder them.
    shell=lib.load_asset('/Game/Room/LivingShell')
    meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    sections=[]
    for i in range(shell.get_num_sections(0)):
        slot=meshes.get_lod_material_slot(shell,0,i)
        if shell.get_material(slot).get_name()!='M_Curtain':continue
        if meshes.is_section_collision_enabled(shell,0,i):
            meshes.enable_section_collision(shell,False,0,i)
        assert not meshes.is_section_collision_enabled(shell,0,i)
        sections.append(i)
    assert sections, 'No opaque drapery sections found'
    assert lib.save_loaded_asset(shell,False)
    print('TD_BREEZE_OK',sections)
