using UnrealBuildTool;
public class DobroiTarget : TargetRules
{
    public DobroiTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("Dobroi");
    }
}
