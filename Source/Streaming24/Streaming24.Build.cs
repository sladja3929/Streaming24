// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class Streaming24 : ModuleRules
{
	public Streaming24(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		//cpp마다 정의하는 DEBUG_LOG 매크로가 합쳐진 파일에서 충돌하지 않도록 유니티 빌드 해제
		bUseUnity = false;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "DeveloperSettings", "UMG" });

		//Player/, Interaction/ 하위 폴더 헤더를 모듈 기준 경로로 포함
		PublicIncludePaths.Add(ModuleDirectory);

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "Niagara" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
