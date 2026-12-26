using UnrealBuildTool;
public class TinyDisasterEditorTarget : TargetRules
{
    public TinyDisasterEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TinyDisaster");
    }
}
