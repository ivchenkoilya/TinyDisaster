"""Generated artwork in the room frames. Legacy mesh imports remain in ImportPop."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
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

# Generated artwork has its own UVs and is lit by the game world.

for index in range(4 if '-TDUpdate' in u.SystemLibrary.get_command_line() else 1,6):
    key='Print'+str(index)
    task=props(u.AssetImportTask(),filename=str(root/'Pop'/(key+'.png')),destination_path=folder,
               automated=True,save=True,replace_existing=True)
    tools.import_asset_tasks([task])
    tex=fetch(folder+'/'+key)
    props(tex,power_of_two_mode=u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO,srgb=True,never_stream=False)
    assert lib.save_loaded_asset(tex,False)
    m=material('M_'+key)
    image=node('TextureSample',-650,-340,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    out(image,'BASE_COLOR','RGB')
    out(node('Constant',-340,65,r=.88),'ROUGHNESS')
    out(node('Constant',-340,184,r=.16),'SPECULAR')
    props(m,two_sided=True)
    assert lib.save_loaded_asset(m,False)
    u.log("TD_POP_PRINT "+key)
