"""Translucent voile. Keep rod fixed and drive only the lower folds during gusts."""
import unreal as u
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
folder='/Game/House'
path=folder+'/M_Breeze'
if lib.does_asset_exist(path):
    m=lib.load_asset(path)
    mel.delete_all_material_expressions(m)
else:
    m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_Breeze',folder,u.Material,u.MaterialFactoryNew())
def props(obj,**kw):
    for k,v in kw.items():obj.set_editor_property(k,v)
    return obj
props(m,two_sided=True,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,translucency_lighting_mode=u.TranslucencyLightingMode.TLM_SURFACE)
def node(kind,x,y,**kw):
    return props(mel.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**kw)
def out(v,name):assert mel.connect_material_property(v,'',getattr(u.MaterialProperty,'MP_'+name))
def pair(kind,x,y,a,b):
    n=node(kind,x,y)
    assert mel.connect_material_expressions(a,'',n,'A')
    assert mel.connect_material_expressions(b,'',n,'B')
    return n
def vec(x,y,*v):return node('Constant3Vector',x,y,constant=u.LinearColor(*v,1))
out(vec(-430,-550,.75,.72,.66),'BASE_COLOR')
out(vec(-430,-390,.44,.46,.48),'EMISSIVE_COLOR')
out(node('Constant',-300,-220,r=.23),'OPACITY')
pos=node('WorldPosition',-2200,120)
angle=pair('DotProduct',-1860,0,pos,vec(-2180,-100,.00042,.00066,.00029))
t=pair('Multiply',-1890,-280,node('Time',-2190,-480),node('Constant',-2190,-330,r=.46))
a=pair('Add',-1540,0,t,angle)
wave=node('Sine',-1300,0)
assert mel.connect_material_expressions(a,'',wave,'')
h=pair('DotProduct',-1830,290,pos,vec(-2120,370,0,0,1/8700))
mask=node('OneMinus',-1440,310)
assert mel.connect_material_expressions(h,'',mask,'')
s=pair('Multiply',-1030,170,wave,mask)
wind=node('ScalarParameter',-1030,415,parameter_name='Breeze',default_value=0.)
s=pair('Multiply',-710,225,s,wind)
out(pair('Multiply',-355,310,s,vec(-680,440,-155,93,18)),'WORLD_POSITION_OFFSET')
assert lib.save_loaded_asset(m,False)
print('TD_BREEZE_OK')
