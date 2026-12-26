"""Run an isolated UE 5.9 MCP test on Windows. Pass the path to UnrealEditor-Cmd.exe if needed.

No game level is loaded. The probe creates a temporary content-only project, runs
a ticking headless commandlet briefly, then discards its transient test world.
"""
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time


class LocalSession:
    def __init__(self, port):
        self.port = port
        self.headers = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream"}
        self.seq = 0

    def rpc(self, method, params, notify=False):
        self.seq += 1
        msg = {"jsonrpc": "2.0", "method": method, "params": params}
        if not notify:
            msg["id"] = self.seq
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=6)
        try:
            conn.request("POST", "/mcp", json.dumps(msg), self.headers)
            response = conn.getresponse()
            session = response.getheader("Mcp-Session-Id")
            if session:
                self.headers["Mcp-Session-Id"] = session
            if response.status >= 400:
                raise RuntimeError((response.status, response.read().decode()))
            if notify:
                return
            if response.getheader("Content-Type", "").startswith("text/event-stream"):
                body = next(s[5:].strip() for s in response if s.startswith(b"data:"))
            else:
                body = response.read()
            answer = json.loads(body)
            if "error" in answer:
                raise RuntimeError(answer["error"])
            return answer["result"]
        finally:
            conn.close()

    def tool(self, group, tool_name, **args):
        result = self.rpc("tools/call", {
            "name": "call_tool",
            "arguments": {
                "toolset_name": "EditorToolset." + group + "Toolset",
                "tool_name": tool_name,
                "arguments": args
            }
        })
        if result.get("isError"):
            raise RuntimeError(result)
        return (result.get("structuredContent") or json.loads(result["content"][0]["text"]))["returnValue"]

    def test(self):
        server = self.rpc("initialize", {
            "protocolVersion": "2025-06-18", "capabilities": {},
            "clientInfo": {"name": "TinyDisasterCheck", "version": "0.1"}
        })
        if server["serverInfo"]["name"] != "unreal-mcp":
            raise RuntimeError("Not an Unreal MCP server")
        print(server["serverInfo"])
        self.headers["MCP-Protocol-Version"] = server["protocolVersion"]
        self.rpc("notifications/initialized", {}, notify=True)
        tools = self.rpc("tools/list", {})["tools"]
        if not any(t["name"] == "call_tool" for t in tools):
            raise RuntimeError("Expected UE 5.9 tool search mode")
        actor = self.tool("Level", "AddToSceneFromClass",
                          actorType={"refPath": "/Script/Engine.PointLight"}, name="TD_Smoke",
                          xform={"translation": {"x": 0, "y": 0, "z": 0}})
        target = {"x": 3, "y": 4, "z": 5}
        self.tool("Actor", "SetActorTransform", actor=actor, translation=target)
        checked = self.tool("Actor", "GetActorTransform", actor=actor)
        if checked["translation"] != target:
            raise RuntimeError(checked)
        print("TD_UE_MCP_OK", actor, checked)


def run(root, exe):
    (root / "Content").mkdir()
    (root / "Config").mkdir()
    project = root / "Probe.uproject"
    project.write_text(json.dumps({
        "FileVersion": 3, "EngineAssociation": "5.9",
        "Plugins": [{"Name": n, "Enabled": True} for n in ("ModelContextProtocol", "EditorToolset")]
    }), encoding="utf-8")
    (root / "Config" / "DefaultEngine.ini").write_text(
        "[/Script/EngineSettings.GameMapsSettings]\nEditorStartupMap=/Engine/Maps/Entry\n"
        "[HTTPServer.Listeners]\nDefaultBindAddress=127.0.0.1\n", encoding="utf-8")
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
    log = root / "Saved" / "Logs" / "Probe.log"
    cmd = [exe, str(project), "-run=ModelContextProtocolToolHashMapping", "-TickEngineSeconds=20",
           "-ModelContextProtocolStartServer", f"-ModelContextProtocolPort={port}", "-NoTurnkey",
           "-NoLiveCoding", "-NoAnalytics", "-NullRHI", "-nosound", "-unattended", "-NoSplash",
           "-NoP4", "-NoCrashDialog", "-FORCELOGFLUSH"]
    process = subprocess.Popen(cmd, creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        data = ''
        deadline = time.monotonic() + 150
        while process.poll() is None and time.monotonic() < deadline:
            data = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
            if "Ticking the engine for " in data and f"Starting MCP server on port {port} " in data:
                LocalSession(port).test()
                break
            time.sleep(.3)
        else:
            raise RuntimeError("No active commandlet. " + data[-800:])
        if process.wait(timeout=65):
            raise RuntimeError("UE commandlet did not exit cleanly")
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=15)


if __name__ == "__main__":
    default = Path(os.environ["ProgramFiles"]) / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    saved = Path(__file__).resolve().parents[1] / "Saved"
    saved.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=saved, prefix="TD_UE_", ignore_cleanup_errors=True) as tmp:
        run(Path(tmp), sys.argv[1] if len(sys.argv) > 1 else str(default))
