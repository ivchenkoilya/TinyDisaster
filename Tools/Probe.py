import unreal as u, json, pathlib
print('TD API',[(key,hasattr(u,key)) for key in ('FbxImportUI','FbxFactory','EditorLevelLibrary','StaticMeshEditorSubsystem','LevelEditorSubsystem','MaterialEditingLibrary','MaterialExpressionConstant','MaterialExpressionTextureCoordinate','StaticMeshActor','EditorActorSubsystem')])
a=u.get_editor_subsystem(u.EditorActorSubsystem)
obj=a.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,0))
obj.set_actor_label("TD_Probe")
obj.set_actor_location(u.Vector(33,55,77),False,True)
assert obj.get_actor_location().z == 77
a.destroy_actor(obj)
print('TD UE Python create/edit/delete OK')
print('TD FBX', [n for n in dir(u.FbxStaticMeshImportData()) if not n.startswith('_')])
print('TD Collision', [n for n in dir(u.StaticMeshEditorSubsystem) if 'collision' in n])
print('TD Material', [n for n in dir(u.MaterialEditingLibrary) if 'connect' in n])
