"""Little Survivors · isolated Unreal Editor 5.9 PythonScript commandlet."""
import json
from pathlib import Path
import unreal as u

base = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Gear'
folder = '/Game/Gear'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
pal = json.loads((base/'palette.json').read_text())
lib.make_directory(folder)

def attrs(o, **kw):
    for k, v in kw.items():
        o.set_editor_property(k,v)
    return o

def ingest(path, opt=None):
    task = attrs(u.AssetImportTask(),filename=str(path),destination_path=folder,
                 automated=True,save=False,replace_existing=True,replace_existing_settings=True)
    if opt:
        attrs(task,options=opt,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, path
    out = lib.load_asset(folder+'/'+path.stem)
    assert out, path
    return out

def material(name):
    key = 'M_Gear_'+name
    root = folder+'/'+key
    if lib.does_asset_exist(root):
        mat = lib.load_asset(root)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(key,folder,u.Material,u.MaterialFactoryNew())
    attrs(mat,two_sided=name in ('Leaf','Fold','Reed'))
    source,tint,rough,metallic,tile = pal[name]
    def node(kind,x,y,**kw):
        return attrs(mel.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**kw)
    def tex(suffix,y,kind):
        asset = lib.load_asset('/Game/Textures/'+source+'_'+suffix)
        assert asset, (source,suffix)
        return node('TextureSample',-890,y,texture=asset,
                    sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
    def output(expr,channel,pin=''):
        assert mel.connect_material_property(expr,pin,getattr(u.MaterialProperty,'MP_'+channel))
    mix = node('Multiply',-260,-370)
    tint_node = node('Constant3Vector',-530,-205,constant=u.LinearColor(*tint,1))
    assert mel.connect_material_expressions(tex('BaseColor',-455,'COLOR'),'RGB',mix,'A')
    assert mel.connect_material_expressions(tint_node,'',mix,'B')
    output(mix,'BASE_COLOR')
    output(node('Constant',-210,-100,r=metallic),'METALLIC')
    gloss = node('Multiply',-235,55,const_b=rough)
    assert mel.connect_material_expressions(tex('Roughness',-10,'MASKS'),'R',gloss,'A')
    output(gloss,'ROUGHNESS')
    output(tex('NormalDX',390,'NORMAL'),'NORMAL','RGB')
    if name=='Lens':
        output(node('Constant3Vector',-420,270,constant=u.LinearColor(2.5,2.05,1.53,1)),'EMISSIVE_COLOR')
    if '-nullrhi' not in u.SystemLibrary.get_command_line().lower():
        mel.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False), key
    return mat

materials = {k:material(k) for k in pal}
# Verify axis order and absolute extents to catch FBX conversion changes.
sizes = dict(Hook=(27.21,25.38,45.84), Rope=(29,33.56,32.21), Line=(2.39,2.33,100),
             Lamp=(35.69,13.68,13.68), Kit=(13.98,41.75,31.64), Pack=(37.43,47.35,58.84),
             Chute=(298,298,231.92), Folded=(12.54,39.48,25.66))
for name,expected in sizes.items():
    opt = attrs(u.FbxImportUI(),automated_import_should_detect_type=False,
                mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,
                import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    attrs(opt.get_editor_property('static_mesh_import_data'),combine_meshes=True,
          auto_generate_collision=name not in ('Chute','Line'),generate_lightmap_u_vs=False,
          build_nanite=False,remove_degenerates=True,import_uniform_scale=36.,convert_scene=True,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh = ingest(base/('SM_'+name+'.fbx'),opt)
    slots = list(mesh.get_editor_property('static_materials'))
    assert slots,name
    for i,slot in enumerate(slots):
        label = str(slot.get_editor_property('material_slot_name')).split('.')[0]
        slots[i] = attrs(slot.copy(),material_interface=materials[label])
    attrs(mesh,static_materials=slots)
    extent,origin = mesh.get_bounds().box_extent,mesh.get_bounds().origin
    dims = (extent.x*2,extent.y*2,extent.z*2)
    print('TD_GEAR',name,dims,origin,len(slots))
    assert max(abs(a-b) for a,b in zip(dims,expected))<.65,(name,dims,expected)
    if name=='Lamp': assert origin.x>0,origin
    if name=='Chute': assert abs(origin.z-115)<2,origin
    assert lib.save_loaded_asset(mesh,False),name

for name in ['Hook','Rope','Chute','Lamp','Pack','Kit','Nut']:
    icon = ingest(base/('T_'+name+'.png'))
    attrs(icon,compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
          lod_group=u.TextureGroup.TEXTUREGROUP_UI,srgb=True,never_stream=True,
          mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    assert lib.save_loaded_asset(icon,False),name
    print('TD_GEAR icon',name)
print('TD_GEAR_OK',len(sizes),'meshes',len(materials),'materials, 7 icons')
