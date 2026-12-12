using UnrealBuildTool;
using System.Collections.Generic;

public class PocketWaterTarget : TargetRules
{
    public PocketWaterTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("PocketWater");
    }
}
