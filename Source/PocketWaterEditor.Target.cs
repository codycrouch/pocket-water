using UnrealBuildTool;
using System.Collections.Generic;

public class PocketWaterEditorTarget : TargetRules
{
    public PocketWaterEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("PocketWater");
    }
}
