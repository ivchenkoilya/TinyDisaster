"""Import the Blender-rigged Bengal. UE 5.9, FBX legacy importer, game centimetres."""
from pathlib import Path
import unreal as u

src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Cat'
pkg='/Game/Cat'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
lib.make_directory(pkg)

def setp(o,**kw):
    for key,value in kw.items():o.set_editor_property(key,value)
    return o

def load(name,opt=None):
    path=src/name
    task=setp(u.AssetImportTask(),filename=str(path),destination_path=pkg,
              automated=True,save=True,replace_existing=True,replace_existing_settings=True)
    if opt:setp(task,options=opt,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths,path
    asset=lib.load_asset(pkg+'/'+path.stem)
    assert asset,path
    return asset

opt=setp(u.FbxImportUI(),automated_import_should_detect_type=False,
         mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
         import_as_skeletal=True,import_mesh=True,import_materials=False,
         import_textures=False,import_animations=False,create_physics_asset=False)
setp(opt.get_editor_property('skeletal_mesh_import_data'),import_uniform_scale=1.,
     normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
skin=load('SK_Bengal.fbx',opt)
assert isinstance(skin,u.SkeletalMesh),skin
skeleton=skin.get_editor_property('skeleton')
assert skeleton and lib.save_loaded_asset(skeleton,False), 'Missing skeletal asset'
u.log('TD_CAT_SKELETON '+skeleton.get_path_name())
coat=load('T_Bengal_Coat.jpg')
normal=setp(load('T_Bengal_N.jpg'),srgb=False,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP,
            flip_green_channel=True)
mask=setp(load('T_Bengal_Mask.jpg'),srgb=False,compression_settings=u.TextureCompressionSettings.TC_MASKS)
for asset in (normal,mask): assert lib.save_loaded_asset(asset,False)
name='M_Bengal'
if lib.does_asset_exist(pkg+'/'+name):
    mat=lib.load_asset(pkg+'/'+name)
    mel.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset(name,pkg,u.Material,u.MaterialFactoryNew())
setp(mat,two_sided=True)
mel.set_material_usage(mat,u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
def node(kind,x,y,**kw):
    return setp(mel.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**kw)
def tex(asset,y,kind):
    return node('TextureSample',-640,y,texture=asset,
                sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
def out(expr,channel,pin=''):
    assert mel.connect_material_property(expr,pin,getattr(u.MaterialProperty,'MP_'+channel))
out(tex(coat,-335,'COLOR'),'BASE_COLOR','RGB')
out(tex(normal,260,'NORMAL'),'NORMAL','RGB')
soft=node('Multiply',-255,0,const_b=.88)
assert mel.connect_material_expressions(tex(mask,-24,'MASKS'),'G',soft,'A')
out(soft,'ROUGHNESS')
out(node('Constant',-225,90,r=.39),'SPECULAR')
if '-nullrhi' not in u.SystemLibrary.get_command_line().lower():mel.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
slots=list(skin.get_editor_property('materials'))
assert len(slots)==1,slots
slots[0]=setp(slots[0].copy(),material_interface=mat)
setp(skin,materials=slots)
assert lib.save_loaded_asset(skin,False)
u.log('TD_CAT_OK '+skin.get_path_name())
