using UnrealBuildTool;
public class TinyDisaster : ModuleRules
{
    public TinyDisaster(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
        PrivateDependencyModuleNames.Add("MoviePlayer");
        PrivateDependencyModuleNames.AddRange(new[] { "Niagara", "Voice", "SignalProcessing", "Sockets", "ApplicationCore" });
        PublicDependencyModuleNames.AddRange(new[] { "AIModule", "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Slate", "SlateCore", "PhysicsCore" });
    }
}
