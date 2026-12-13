// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FallNight : ModuleRules
{
	public FallNight(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Several .cpp files share anonymous-namespace names (Panel, Accent...); unity builds merge them and fail.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[] { "IKRig",
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"HTTP"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI" });

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] {
				"AnimGraph",
				"BlueprintGraph",
				"UnrealEd",
				"AssetTools"
			});
		}

		PublicIncludePaths.AddRange(new string[] {
			"FallNight",
			"FallNight/Playtest",
			"FallNight/Variant_Platforming",
			"FallNight/Variant_Platforming/Animation",
			"FallNight/Variant_Combat",
			"FallNight/Variant_Combat/AI",
			"FallNight/Variant_Combat/Animation",
			"FallNight/Variant_Combat/Gameplay",
			"FallNight/Variant_Combat/Interfaces",
			"FallNight/Variant_Combat/UI",
			"FallNight/Variant_SideScrolling",
			"FallNight/Variant_SideScrolling/AI",
			"FallNight/Variant_SideScrolling/Gameplay",
			"FallNight/Variant_SideScrolling/Interfaces",
			"FallNight/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
