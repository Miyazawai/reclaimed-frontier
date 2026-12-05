using UnrealBuildTool;

public class ReclaimedFrontierCore : ModuleRules
{
    public ReclaimedFrontierCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bEnableExceptions = false;
        IWYUSupport = IWYUSupport.None;
        bUseUnity = false;

        PublicDependencyModuleNames.AddRange(new string[] {
            "Core"
        });
    }
}
