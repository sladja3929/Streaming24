// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LampShadowSubsystem.generated.h"

class ULocalLightComponent;

//그래픽 단계(Stream.LampShadows)에 따라 실내등의 그림자를 끄고 켬. 엔진에는 햇빛 그림자를 남긴 채 등 그림자만 끄는 설정이 없음
//대상은 레벨에 놓인 등. 채널 스테이션의 조명은 스테이션이 직접 정하고, 플레이 중에 만드는 등은 만드는 쪽이 정함
UCLASS()
class STREAMING24_API ULampShadowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	//그림자를 꺼 둔 등. 다시 켤 때 원래 그림자가 없던 등과 구분
	TArray<TWeakObjectPtr<ULocalLightComponent>> MutedLamps;

	FDelegateHandle VariableHandle;
	FDelegateHandle LevelAddedHandle;
#pragma endregion

#pragma region "Private Functions"
	void ApplyLampShadows();
	void HandleVariableChanged(IConsoleVariable* Variable);
	void HandleLevelAdded(ULevel* Level, UWorld* World);
#pragma endregion
};
