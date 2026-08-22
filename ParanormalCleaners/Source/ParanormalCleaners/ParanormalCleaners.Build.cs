// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class ParanormalCleaners : ModuleRules
{
	public ParanormalCleaners(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Niagara", "AIModule", "NavigationSystem", "GameplayTasks" });

		// Kafa parçalarının klasörden otomatik bulunması (bkz. UHeadAnimationComponent::AttachFolderParts)
		PrivateDependencyModuleNames.Add("AssetRegistry");

		// UMG can barı (PlayerHealthBarWidget): UMG widget sınıfları + koddan stil
		// kurulumu (FSlateRoundedBoxBrush/FProgressBarStyle) için Slate/SlateCore
		PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
