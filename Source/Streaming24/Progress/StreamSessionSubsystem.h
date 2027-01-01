// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "StreamSessionSubsystem.generated.h"

class FViewport;
class UStreamUITheme;

//레벨을 다시 열어도 유지되는 상태. 타이틀은 게임 레벨 위에 겹치는 화면이라, 타이틀로 돌아갈 때 레벨을 다시 열어 새 게임 상태로 만듦
UCLASS()
class STREAMING24_API UStreamSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	//레벨이 시작될 때 타이틀을 열지 여부. 에디터 플레이는 바로 게임으로 시작 (콘솔 변수 Stream.ShowTitleInEditor)
	bool ShouldShowTitle() const;

	//타이틀 없이 시작하는 에디터 플레이가 튜토리얼부터 할지 여부 (콘솔 변수 Stream.StartWithTutorial)
	bool ShouldStartWithTutorial() const;

	void MarkTitleClosed() { bShowTitle = false; }

	//저장하지 않은 진행을 버리고 타이틀로 이동
	void ReturnToTitle();
#pragma endregion

private:
#pragma region "Private Variables"
	//게임이 도는 동안 테마가 메모리에서 내려가지 않게 잡아 둠. 설정에는 소프트 참조만 있음
	UPROPERTY(Transient)
	TObjectPtr<const UStreamUITheme> Theme;

	//정해지기 전에는 비어 있음
	TOptional<bool> bShowTitle;
#pragma endregion

#pragma region "Private Functions"
	void HandleViewportResized(FViewport* Viewport, uint32 Unused);

	void HandleActivationChanged(bool bActive);
#pragma endregion
};
