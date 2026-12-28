"""UE 5.9 PythonScript. Run after ImportPop with legacy FBX, no map writes."""
from pathlib import Path
import unreal as u
home=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
root=home/'Art'/'Pop'
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder='/Game/Pop'

def props(o,**args):
    for k,v in args.items():o.set_editor_property(k,v)
    return o
def ingest(source,where=folder):
    task=props(u.AssetImportTask(),filename=str(source),destination_path=where,automated=True,save=True,replace_existing=True)
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,source
    obj=lib.load_asset(where+'/'+source.stem)
    assert obj,source
    return obj
def material(name):
    if lib.does_asset_exist(folder+'/'+name):
        mat=lib.load_asset(folder+'/'+name)
        mel.delete_all_material_expressions(mat)
        return mat
    return tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
def node(kind,x,y,**propset):
    return props(mel.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**propset)
def wire(a,b,pin,out=''):
    assert mel.connect_material_expressions(a,out,b,pin),(a,b,pin,out)
def send(a,pin,out=''):
    assert mel.connect_material_property(a,out,getattr(u.MaterialProperty,'MP_'+pin)),(a,pin)
def invoke(filename,**scope):
    path=home/'Tools'/filename
    scope['__file__']=str(path)
    exec(compile(path.read_text(encoding='utf-8-sig'),str(path),'exec'),scope)

m=material('M_Enamel')
props(m,two_sided=True)
paper=ingest(root/'Enamel.png')
image=node('TextureSample',-790,-210,texture=paper,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
send(image,'BASE_COLOR','RGB')
send(node('Constant',-300,15,r=.91),'ROUGHNESS')
send(node('Constant',-300,109,r=.06),'SPECULAR')
glow=node('Multiply',-320,-327,const_b=.21)
wire(image,glow,'A','RGB')
send(glow,'EMISSIVE_COLOR')
assert lib.save_loaded_asset(m,False)
u.log('TD_ENAMEL imported')

# FBX materials are shared with the established prop and set palettes.
invoke('ImportStudio.py',interior=True)
invoke('ImportBreeze.py',contact_only=True)

m=material('M_Alpine')
props(m,two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
uv=node('TextureCoordinate',-1700,-239,u_tiling=510/4096,v_tiling=-286/4096)
corner=node('VectorParameter',-1700,44,parameter_name='FrameUV',default_value=u.LinearColor(1/4096,287/4096,0,1))
rg=node('ComponentMask',-1330,58,r=True,g=True,b=False,a=False)
wire(corner,rg,'')
sample=node('Add',-1015,-123)
wire(uv,sample,'A')
wire(rg,sample,'B')
mix=node('LinearInterpolate',-209,-130)
for i in range(2):
    tex=ingest(root/('Alpine%d.png'%i))
    # Both 4096 reels fit in 16 MiB of BC1. A mip chain would bleed
    # adjacent shots into a distant TV, including at shot boundaries.
    props(tex,mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
          compression_settings=u.TextureCompressionSettings.TC_DEFAULT,
          compression_no_alpha=True,srgb=True,never_stream=True)
    assert lib.save_loaded_asset(tex,False)
    src=node('TextureSample',-676,-427+398*i,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wire(sample,src,'UVs')
    wire(src,mix,'AB'[i],'RGB')
wire(node('ScalarParameter',-555,326,parameter_name='SecondReel',default_value=0.),mix,'Alpha')
send(mix,'EMISSIVE_COLOR')
assert lib.save_loaded_asset(m,False)
u.log('TD_ALPINE imported')

snd=ingest(home/'Art'/'Audio'/'Transfer.wav','/Game/Audio')
props(snd,looping=False)
assert lib.save_loaded_asset(snd,False)
u.log('TD_INTERIOR imported, Transfer looping=False')
