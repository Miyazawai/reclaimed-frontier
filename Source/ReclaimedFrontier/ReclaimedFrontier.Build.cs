using UnrealBuildTool;

public class ReclaimedFrontier : ModuleRules
{
    public ReclaimedFrontier(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bEnableExceptions = false;

        PublicDependencyModuleNames.AddRange(new string[] {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "Slate",
            "SlateCore",
            "RenderCore",
            "RHI",
            "ProceduralMeshComponent",
            "ReclaimedFrontierCore"
        });
    }
}
