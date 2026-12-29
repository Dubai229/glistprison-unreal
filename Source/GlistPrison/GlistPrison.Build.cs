using UnrealBuildTool;
public class GlistPrison : ModuleRules
{
    public GlistPrison(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AnimGraphRuntime", "AnimationCore", "NetCore", "Voxel", "AIModule" });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "CoreOnline", "Niagara", "GeometryCollectionEngine", "NavigationSystem" });
    }
}
