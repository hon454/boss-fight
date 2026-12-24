// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class BossFightEditorTarget : TargetRules
{
	public BossFightEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("BossFight");
		ExtraModuleNames.Add("BossFightEditor");
		ExtraModuleNames.Add("BossFightUncookedOnly");
	}
}
