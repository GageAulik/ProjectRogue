// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ProjectRogue : ModuleRules
{
	public ProjectRogue(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "UMG", "RHI", "RenderCore", "ApplicationCore", "Json", "HTTP", "ProceduralMeshComponent" });

		// Keep the redistribution notices alongside the shipped executable.
		foreach (string Notice in new[] { "Cinzel-OFL.txt", "CrimsonText-OFL.txt" })
			RuntimeDependencies.Add("$(TargetOutputDir)/Licenses/" + Notice,
				System.IO.Path.Combine(ModuleDirectory, "../../ArtSource/Fonts", Notice), StagedFileType.NonUFS);

		RuntimeDependencies.Add("$(TargetOutputDir)/Licenses/CombatAudio-Credits.txt",
			System.IO.Path.Combine(ModuleDirectory, "../../AudioSource/Combat/CombatAudio-Credits.txt"), StagedFileType.NonUFS);

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
