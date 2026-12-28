"""Run from Blender 4.0 on a clean background process. Lengths in metres."""
from pathlib import Path
here=Path(__file__).resolve().parent
kit=here.parent/'Kit'/'kit.py'
exec(compile(kit.read_text(encoding='utf-8-sig').split('# Authored volumes')[0],str(kit),'exec'))
import struct
g=Batch('BenchDetail')
frame=Matrix.Rotation(pi/2,3,'Z')@Matrix.Rotation(pi/2,3,'X')
# Retain the original GLB image bytes and UV islands, including the two
# channels in the combined metal/roughness map. Import green as DirectX.
def tool(stem,centre,width,angle,wall=False):
    fn=here/(stem+'.glb')
    data=fn.read_bytes()
    size=struct.unpack_from('<I',data,12)[0]
    doc=json.loads(data[20:20+size])
    for image in doc['images']:
        view=doc['bufferViews'][image['bufferView']]
        start=28+size+view.get('byteOffset',0)
        name=image['name'].split('_metallic')[0]+'_MR' if '_metallic' in image['name'] else image['name'].replace('_normal','_N').replace('_basecolor','_D')
        assert image['mimeType']=='image/jpeg'
        (here/('Tool_'+name+'.jpg')).write_bytes(data[start:start+view['byteLength']])
    items=[]
    for name,verts,mesh in part(fn):
        faces=[tuple(f.vertices) for f in mesh.polygons]
        uv=[[tuple(mesh.uv_layers.active.data[i].uv) for i in f.loop_indices] for f in mesh.polygons]
        key='Tool_'+name
        if key not in mats:mats[key]=bpy.data.materials.new(key)
        items.append((key,verts,faces,uv))
    mn=Vector([min(v[i] for _,vs,_,_ in items for v in vs) for i in range(3)])
    mx=Vector([max(v[i] for _,vs,_,_ in items for v in vs) for i in range(3)])
    scale=width/(mx.x-mn.x)
    origin=(mx+mn)*.5
    origin.z=mn.z
    r=(frame if wall else Matrix.Identity(3))@Matrix.Rotation(angle,3,'Z')
    for key,vs,fs,uv in items:
        start=len(g.faces)
        g.append([Vector(centre)+r@((v-origin)*scale) for v in vs],fs,key,True)
        for i,island in enumerate(uv):g.uv[start+i]=island
    print('Tool',stem,width,'height',(mx.z-mn.z)*scale)
tool('screwdriver',(-1.580,-.742,.0353),.039,pi/2+.08)
tool('pliers',(-1.616,-.744,.0353),.041,pi/2-.12)
# Hang the adjustable wrench on a perforated oak board, clear of the shelf below.
box('Oak',(-1.632,-.643,.082),(.0023,.072,.040),.00051)
for i in range(12):
    for j in range(6):
        y=-.676+i*.006
        z=.066+j*.006
        rod('Walnut',[(-1.63088,y,z),(-1.63061,y,z)],.00079,8)
tool('wrench',(-1.6304,-.643,.081),.058,.21,True)
for y in (-.662,-.623):
    z=.074+.21*(y+.643)
    rod('Brass',[(-1.631,y,z),(-1.626,y,z),(-1.625,y,z+.003)],.00056)
# Hand-wound copper coil with staggered end pins and four slotted screws.
x,y=-1.599,-.822
for i in range(14):
    ring('P_Alloy',(x,y,.058+i*.00152),.01376,.00062,n=64)
for i in range(8):
    a=tau*i/8
    rod('P_Nickel',[(x+.013*cos(a),y+.013*sin(a),.082),(x+.013*cos(a),y+.013*sin(a),.084)],.00073,7)
for j in [-1,1]:
    for k in [-1,1]:
        a=-.822+j*.018
        b=.043+k*.006
        rod('P_Nickel',[(-1.5804,a,b),(-1.5793,a,b)],.00118,12)
        box('Ink',(-1.57929,a,b),(.00015,.00174,.00029),.00006,(j*.48,0,0))
# Cotton tape winding and red/blue leads along the bench edge.
for i in range(10):
    ring('Canvas',(-1.579,-.86,.0347+.00055*i),.0072,.00043)
    ring('Cardboard',(-1.579,-.86,.0347+.00055*i),.0057,.00043)
for i in range(3): ring('Ivory',(-1.579,-.86,.0397),.00584+i*.0006,.00037)
for i,c in enumerate(['Midnight','Rust']):
    rod(c,[(-1.581,-.84,.039),(-1.57,-.843-i*.003,.035),
           (-1.564,-.843-i*.003,.032),(-1.562,-.826,.024-i*.002),(-1.562,-.8,.023-i*.002),
           (-1.563,-.79,.03),(-1.57,-.79,.035),(-1.606,-.793+i*.003,.035)],.00058,10)
# Reinforce the battered metal corners and latch on the storage bin.
for i in range(4):
    yy=-.611+i*.018
    box('Steel',(-1.533,yy,.02),(.0014,.004,.028),.00036)
    for z in [.009,.029]:rod('P_Nickel',[(-1.533,yy,z),(-1.531,yy,z)],.00069,8)
for i in range(3):
    yy=-.601+i*.017
    box('Walnut',(-1.531,yy,.027),(.0012,.011,.007),.00043)
    box('Bulb',(-1.53035,yy,.027),(.00048,.004,.0019),.00023)
# The floor mat binds under the workbench and ends in a knotted edge.
for i in range(108):
    y=-.86+i*.00226
    rod('Linen',[(-1.3704,y,.00424),(-1.369,y,.00389),(-1.367,y+.00045,.00298),(-1.364+rng.uniform(-.001,.001),y+rng.uniform(-.0008,.0008),.00288)],.0003,5)
ob=g.save()
assert ob.data.uv_layers.active and ob.name=='BenchDetail'
if 'blender_mcp' in sys.modules:
    import blender_mcp
    server=blender_mcp.BlenderMCPServer("127.0.0.1")
    result=server.execute_command({"type":"get_object_info","params":{"name":ob.name}})
    print("TD workshop MCP check",result['status'],result['result']['type'],list(ob.dimensions))
    assert result["status"]=="success" and result["result"]["type"]=="MESH" and not server.running
bpy.ops.wm.save_as_mainfile(filepath=str(here/'BenchDetail.blend'),compress=True)
