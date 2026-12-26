using UnrealBuildTool;
public class TinyDisasterTarget : TargetRules
{
    public TinyDisasterTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TinyDisaster");
    }
}
