// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/MissionListWidget.h"
#include "UI/StreamHudWidget.h"
#include "StreamInteractionHUD.generated.h"

struct FDailySettlement;

//HUD 위젯(UStreamHudWidget)을 띄우고 알림과 임무를 전달. 화면에 직접 그리는 것은 개발용 디버그 글뿐임
UCLASS()
class STREAMING24_API AStreamInteractionHUD : public AHUD
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void DrawHUD() override;

	//콘솔 ShowHUD로 HUD 위젯도 함께 끄고 켬 (화면 캡처용)
	virtual void ShowHUD() override;

	//화면 위쪽에 잠깐 알림 표시. 먼저 있던 알림은 바꿈
	void ShowMessage(const FText& Text);

	//먼저 있던 알림이 끝난 뒤 표시. 한꺼번에 일어날 수 있고 놓치면 안 되는 알림용
	void QueueMessage(const FText& Text);

	//왼쪽 위 임무 목록 표시. 진행이 바뀔 때마다 묶음 전체를 다시 넘기고, 줄이 없는 묶음이면 지움
	//BeginPlay 전에 넘겨도 보관했다가 표시. HUD는 레벨을 열 때마다 새로 생기므로 그때 다시 넘겨야 함
	void SetMissions(const FMissionGroup& Group);

	//지금 임무에 필요한 조작을 알려 줄 함수 지정. 한 곳만 지정할 수 있고 새로 지정하면 바뀜
	void SetMissionKeysProvider(FGetMissionKeys Provider);

#if !UE_BUILD_SHIPPING
	//디버그 패널의 예시. 값이 있는 동안 실제 임무 대신 보이고, 비우면 실제 임무로 돌아감
	void SetMissionOverride(const TOptional<FMissionGroup>& Group);

	const TOptional<FMissionGroup>& GetMissionOverride() const { return MissionOverride; }

	//값이 있는 동안 실제 임무의 키 대신 이 키들을 강조
	void SetMissionKeysOverride(const TOptional<TArray<FName>>& Keys);

	bool HasMissionKeysOverride() const { return MissionKeysOverride.IsSet(); }
#endif
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Message", meta = (Units = "s"))
	float MessageDuration = 8.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UStreamHudWidget> HudWidget;

	//마지막으로 넘겨받은 실제 임무
	FMissionGroup Missions;

	FGetMissionKeys MissionKeysProvider;

#if !UE_BUILD_SHIPPING
	TOptional<FMissionGroup> MissionOverride;

	TOptional<TArray<FName>> MissionKeysOverride;
#endif
#pragma endregion

#pragma region "Private Functions"
	//자는 동안의 정산은 수면 리포트가 알림
	void HandleSettled(const FDailySettlement& Settlement);
	void ClearMessages();

	bool IsAsleep() const;

	//보관한 임무와 강조할 키를 위젯에 전달
	void ApplyMissions();

	void ApplyMissionKeys();
#pragma endregion
};
