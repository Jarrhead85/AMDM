using UnrealBuildTool;
using System.IO;

public class AMDM : ModuleRules
{
    public AMDM(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput"
        });
        PublicIncludePaths.Add(ModuleDirectory);
        PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "../../lab/include")));
    }
}
