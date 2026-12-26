using UnrealBuildTool;
public class Dobroi : ModuleRules
{
    public Dobroi(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ImageCore", "AudioMixer" });
    }
}
