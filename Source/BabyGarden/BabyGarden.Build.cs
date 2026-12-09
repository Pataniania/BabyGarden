// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class BabyGarden : ModuleRules
{
	public BabyGarden(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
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
			"GameplayTags",
			"DeveloperSettings",
			"Json",
			"JsonUtilities"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
		PublicIncludePaths.AddRange(new string[] {
			"BabyGarden",
			"BabyGarden/Nursery",
			"BabyGarden/Variant_Horror",
			"BabyGarden/Variant_Horror/UI",
			"BabyGarden/Variant_Shooter",
			"BabyGarden/Variant_Shooter/AI",
			"BabyGarden/Variant_Shooter/UI",
			"BabyGarden/Variant_Shooter/Weapons"
		});
	}
}