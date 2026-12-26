"""Blender --background --factory-startup --addons blender_mcp --python-exit-code 1 --python check_mcp.py
Exercise the installed add-on handler in process without opening a socket or saving user settings.
"""
import bpy
import blender_mcp

if not bpy.app.background:
    raise RuntimeError("Use a fresh background Blender process")

for name in ("_addon_update_check_on_startup", "_blendermcp_ensure_server_running"):
    timer = getattr(blender_mcp, name, None)
    if timer and bpy.app.timers.is_registered(timer):
        bpy.app.timers.unregister(timer)
server = blender_mcp.BlenderMCPServer("127.0.0.1")

def request(cmd, **params):
    reply = server.execute_command({"type": cmd, "params": params})
    if reply["status"] != "success":
        raise RuntimeError(reply)
    return reply["result"]

assert not server.running
assert request("ping")["pong"]
info = request("get_addon_info")
print("Blender MCP", info["addon_version"], "protocol", info["protocol_version"])
request("execute_code", code="bpy.ops.mesh.primitive_torus_add(); bpy.context.object.name='TD_MCP_Test'")
assert request("get_object_info", name="TD_MCP_Test")["type"] == "MESH"
request("execute_code", code="o=bpy.data.objects['TD_MCP_Test']; o.location.z=.05; o.name='TD_MCP_Edited'; bpy.context.view_layer.update()")
result = request("get_object_info", name="TD_MCP_Edited")
assert abs(result["location"][2] - .05) < 1e-6
assert not server.running
print("TD_MCP_OK create, inspect, edit, inspect", result["location"])
