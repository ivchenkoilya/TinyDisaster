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
# Faces of the small repair kit point toward the entrance. BenchDetail is
# rotated +90 degrees on import, so Blender X points forward and Y runs right.
def peg(x,depth,z):
    return (-(4850+depth)/3600,(-2690+x)/3600,z/3600)
box('Walnut',peg(222,1023,278),(.0032,.081,.062),.0008)
box('Oak',peg(222,1016,278),(.00095,.077,.058),.0003)
for i in range(15):
    for j in range(11):
        x=96+i*18
        z=188+j*18
        rod('Ink',[peg(x,1014,z),peg(x,1013,z)],.00071,10)
for x,stem,length,angle in [(123,'pliers',.043,-1.47),(198,'screwdriver',.042,-1.575),
                              (235,'screwdriver',.035,-1.575),(302,'wrench',.050,-1.62)]:
    tool(stem,peg(x,1007,278),length,angle,True)
    half=19 if stem=='screwdriver' else 24
    for side in (-1,1):
        a=x+side*half
        rod('Brass',[peg(a,1014,253),peg(a,977,253),peg(a,976,264)],.00078,10)
    rod('Steel',[peg(x-half,977,254),peg(x+half,977,254)],.0005,9)
# A second pair and a driver sit on the cutting mat, resting on the felt.
tool('pliers',peg(161,869,127),.033,.19)
tool('screwdriver',peg(199,929,127),.038,pi/2-.13)
ob=g.save()
assert ob.data.uv_layers.active and ob.name=='BenchDetail'
if 'blender_mcp' in sys.modules:
    import blender_mcp
    server=blender_mcp.BlenderMCPServer("127.0.0.1")
    result=server.execute_command({"type":"get_object_info","params":{"name":ob.name}})
    print("TD workshop MCP check",result['status'],result['result']['type'],list(ob.dimensions))
    assert result["status"]=="success" and result["result"]["type"]=="MESH" and not server.running
bpy.ops.wm.save_as_mainfile(filepath=str(here/'BenchDetail.blend'),compress=True)
