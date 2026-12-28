"""Open room shelters, calibrated analogue faces and UV-safe printed enamel.
Author and export from the project root using Blender 4.0 background mode.
"""
from pathlib import Path
script=Path(__file__).with_name('workshop.py')
exec(compile(script.read_text(encoding='utf-8').split('# A salvaged parcel')[0],str(script),'exec'))

# The control panel and receiving tray share one opaque material, independently
# placed UV islands and physical borders. FBX triangulation never touches type.
m=bpy.data.materials.new('Enamel')
m.use_nodes=True
tex=m.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=bpy.data.images.load(str(here/'Enamel.png'))
m.node_tree.links.new(tex.outputs['Color'],m.node_tree.nodes.get('Principled BSDF').inputs[0])
faces=[];vs=[];uvs=[]
for width,height,z,origin,axis in [(440,262,232,(719,418,232),(0,-1,0)),(215,69,0,(585,660,107),(1,0,0))]:
    first=len(vs)
    for u,v in [(-1,-1),(1,-1),(1,1),(-1,1)]:
        vs.append((Vector(origin)+Vector(axis)*width*u/2+Vector((0,0,height*v/2)))/3600.)
        uvs.append(((224+width*u*.5)/448,(84+z+height*v*.5)/448))
    faces.append([first+i for i in range(4)])
mesh=bpy.data.meshes.new('SM_Signs')
mesh.from_pydata(vs,[],faces)
mesh.materials.append(m)
uv=mesh.uv_layers.new(name='UV0')
for j,st in enumerate(uvs):
    assert all(.002<k<.998 for k in st)
    uv.data[j].uv=st
ob=bpy.data.objects.new('SM_Signs',mesh)
sc.collection.objects.link(ob)
bpy.ops.object.select_all(action='DESELECT')
ob.select_set(True)
bpy.context.view_layer.objects.active=ob
bpy.ops.export_scene.fbx(filepath=str(here/'SM_Signs.fbx'),use_selection=True,object_types={'MESH'},axis_forward='-Y',
                          axis_up='Z',bake_anim=False,mesh_smooth_type='FACE',apply_unit_scale=True,
                          use_triangles=True,add_leaf_bones=False)
# A spun metal dial, sixty indices and individually rigged hands. Blender
# front is -Y, UE +Y. Both hands point at twelve in their exported poses.
disc('Wire',(0,4,0),620,20,rx,96)
disc('Ivory',(0,-7,0),601,6,rx,96)
ring('Honey',(0,-14,0),605,12,rx,96)
ring('Honey',(0,-11,0),378,2,rx,80)
for i in range(60):
    a=i*tau/60
    major=i%5==0
    t=536 if major else 555
    pad('Tape' if i else 'Vermilion',(t*sin(a),-13,t*cos(a)),(18 if major else 8,5,76 if major else 35),1.6,tilt(a),1)
    if major:label(str(i//5 or 12),(435*sin(a),-14,435*cos(a)),81,'Night')
disc('Tape',(0,-47,0),43,15,rx,36)
disc('Honey',(0,-56,0),26,8,rx,36)
g.save('Dial')
for minute in (False,True):
    end=506 if minute else 342
    w=25 if minute else 39
    y=-35 if minute else -23
    pad('Tape',(0,y,(end-63)/2),(w,8,end+63),3)
    pad('Vermilion' if minute else 'Honey',(0,y-5,(end+47)/2),(w*.45,3,end-91),1.3)
    g.save('Minute' if minute else 'Hour')
# Folded corrugated sleeve, a packing label, cotton tape and a rolled lip.
pad('Kraft',(0,0,306),(760,560,36),6)
for side in [-1,1]:
    pad('Kraft',(352*side,0,144),(54,560,288),6)
    pad('Fold',(352*side,0,16),(56,556,29),3)
    for j in [-1,1]:
        for k in [-1,1]:
            pad('Kraft',(352*side+k*23,279*j,145),(7,8,285),1)
        sweep('Kraft',[(352*side+19*cos(i*pi/2),280*j,7+4*i) for i in range(69)],2.7,6)
    for h in [289,323]:pad('Fold',(0,280*side,h),(745,3,4),1)
    sweep('Kraft',[(-372+4*i,280*side,306+14*cos(i*pi/2)) for i in range(187)],2.15,6)
    for y in [-163,154]:
        pad('Honey',(379*side,y,147),(5,47,283),1)
        if side>0:pad('Honey',(0,y,324),(751,47,4),1)
    pad('Ivory',(0,side*208,324.5),(213,103,2),1)
    for j in range(22):pad('Tape',(-86+4*j,side*216,326),(rng.uniform(.8,2.6),44,.9),0)
    for j in range(4):pad('Tape',(59,side*(190+12*j),326),(58+6*(j%2),4,.8),0)
g.save('Parcel')
# A folded sample folio. Cloth hinge, double-sewn edge, linen lining, two
# compressible ribs and reinforced eyelets. Same traverse clearance as Parcel.
pad('Indigo',(0,0,306),(760,560,36),9)
pad('Oat',(0,0,291),(727,541,5),2)
for s in [-1,1]:
    pad('Indigo',(s*352,0,144),(54,560,288),7)
    pad('Hide',(s*352,0,278),(57,559,24),7)
    pad('Hide',(s*352,0,14),(58,558,28),5)
    for j in [-1,1]:
        pad('Hide',(s*352,j*275,140),(56,14,276),5)
        for k in range(19):
            pad('Twine',(s*352,j*282,15+14*k),(4,2,9),.9,n=1)
        for k in [250,38]:
            disc('Honey',(s*352,j*282,k),10,3,rx,16)
            disc('Night',(s*352,j*284,k),6,3,rx,16)
        pad('Honey',(s*354,j*258,322),(53,45,9),3)
        disc('Wire',(s*350,j*255,327),6,3,identity,12)
    for k in range(45):
        pad('Twine',(-329+15*k,s*277,313),(10,6,3),.9,n=1)
    for y in [-199,199]:
        pad('Cloth',(s*379,y,144),(3,35,264),1)
        if s==1:pad('Cloth',(0,y,324),(751,35,5),1)
pad('Hide',(0,0,324),(218,120,6),3)
pad('Honey',(0,0,328),(198,101,4),1)
pad('Ivory',(0,0,330),(183,89,4),1)
label('А  12',(0,0,334),55,'Night',identity)
g.save('Folio')
for key in ['Dial','Hour','Minute']:objects[key].location=Vector((-1740,200,0))/3600.
objects['Parcel'].location=Vector((0,-420,0))/3600.
objects['Folio'].location=Vector((0,400,0))/3600.
for image in bpy.data.images:
    if image.filepath and image.users:image.filepath='//../'+Path(image.filepath).parent.name+'/'+Path(image.filepath).name
bpy.ops.wm.save_as_mainfile(filepath=str(here/'Fittings.blend'),compress=True)
print('TD_FITTINGS_OK')
