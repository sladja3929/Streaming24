// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "StreamGameUserSettings.generated.h"

//출력 해상도에 대해 실제로 그리는 해상도의 비율
UENUM()
enum class EStreamResolutionScale : uint8
{
	//그래픽 단계와 출력 해상도에 맞춰 게임이 정함
	Auto,
	Performance,
	Balanced,
	Quality,
	Native
};

//메뉴에서 따로 고를 수 있는 그래픽 항목. 나머지 엔진 그룹은 전체 품질을 따라감
enum class EStreamQualityGroup : uint8
{
	Shadow,
	Foliage,
	Effects,
	Texture
};

//엔진이 저장하는 그래픽 설정에 화면·소리·조작 설정을 더함. DefaultEngine.ini의 GameUserSettingsClassName으로 지정
UCLASS()
class STREAMING24_API UStreamGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//그래픽 단계 수 (낮음, 중간, 높음)
	static constexpr int32 QualityLevelCount = 3;

	static constexpr float MinMouseSensitivity = 0.2f;

	static constexpr float MaxMouseSensitivity = 2.f;

	//가로 시야각(도)
	static constexpr float MinFieldOfView = 70.f;

	static constexpr float MaxFieldOfView = 110.f;

	FSimpleMulticastDelegate OnFieldOfViewChanged;

	FSimpleMulticastDelegate OnResolutionScaleChanged;
#pragma endregion

#pragma region "Public Functions"
	//다른 설정 클래스가 지정되어 있으면 클래스 기본값
	static UStreamGameUserSettings* Get();

	virtual void SetToDefaults() override;

	//파일을 직접 고쳐 범위를 벗어난 값도 여기서 바로잡음
	virtual void LoadSettings(bool bForceReload = false) override;

	//저장된 단계가 없는 첫 실행이면 기본 그래픽 단계를 적용하고 저장. 콘솔 변수를 바꾸므로 엔진이 설정을 다 읽은 뒤에 호출
	void InitializeQuality();

	//지금 적용 중인 단계. 그룹마다 다르면 -1. 해상도 배율은 따로 고르는 값이라 비교하지 않음
	int32 GetQualityLevel() const;

	//모든 그룹을 같은 단계로 맞춤. 플레이어가 고른 해상도 배율은 유지
	void SetQualityLevel(int32 Level);

	int32 GetGroupLevel(EStreamQualityGroup Group) const;

	//네 항목이 모두 같아지면 메뉴에 없는 그룹까지 전체 품질로 맞춤
	void SetGroupLevel(EStreamQualityGroup Group, int32 Level);

	EStreamResolutionScale GetResolutionScaleMode() const { return ResolutionScaleMode; }

	void SetResolutionScaleMode(EStreamResolutionScale Mode);

	//모드가 뜻하는 배율(%). 자동은 단계와 출력 해상도로 계산
	float GetResolutionScale(EStreamResolutionScale Mode, int32 Level) const;

	//전체 품질을 따라가는 그룹들의 단계. 자동 배율의 기준
	int32 GetBaseLevel() const;

	//게임 화면의 크기가 정해지거나 바뀔 때 호출. 자동 배율을 다시 맞춤
	void SetOutputResolution(const FIntPoint& Resolution);

	void SetVerticalSyncEnabled(bool bEnabled);

	float GetFieldOfView() const { return FieldOfView; }

	void SetFieldOfView(float Degrees);

	//창이 활성일 때의 제한. 0은 제한 없음
	float GetFrameLimit() const;

	void SetFrameLimit(float MaxFps);

	bool IsFullscreenEnabled() const { return GetFullscreenMode() != EWindowMode::Windowed; }

	void SetFullscreenEnabled(bool bEnabled);

	//다른 창을 쓰는 동안의 제한. 0은 제한 없음
	int32 GetBackgroundFrameLimit() const { return BackgroundFrameLimit; }

	void SetBackgroundFrameLimit(int32 MaxFps) { BackgroundFrameLimit = FMath::Max(MaxFps, 0); }

	//창의 활성 상태가 바뀔 때 호출. 저장된 프레임 제한은 건드리지 않음
	void SetInBackground(bool bNewInBackground);

	bool IsBackgroundSoundEnabled() const { return bBackgroundSound; }

	void SetBackgroundSoundEnabled(bool bEnabled);

	//다른 창을 쓰는 동안 엔진이 소리를 끌지 여부를 저장된 값으로 맞춤
	void ApplyBackgroundSound() const;

	float GetMasterVolume() const { return MasterVolume; }

	void SetMasterVolume(float Volume);

	//저장된 음량을 월드의 소리 장치에 적용
	void ApplyMasterVolume(const UWorld& World) const;

	float GetMouseSensitivity() const { return MouseSensitivity; }

	void SetMouseSensitivity(float Sensitivity);

	bool AreMissionsShown() const { return bShowMissions; }

	void SetMissionsShown(bool bShown) { bShowMissions = bShown; }
#pragma endregion

private:
#pragma region "Private Variables"
	//전체 음량 (0~1)
	UPROPERTY(Config)
	float MasterVolume = 1.f;

	//시점 회전 속도에 곱하는 배율
	UPROPERTY(Config)
	float MouseSensitivity = 1.f;

	//왼쪽 위 임무 목록과 조작 강조. 꺼도 임무 진행은 멈추지 않음
	UPROPERTY(Config)
	bool bShowMissions = true;

	UPROPERTY(Config)
	EStreamResolutionScale ResolutionScaleMode = EStreamResolutionScale::Auto;

	UPROPERTY(Config)
	float FieldOfView = 90.f;

	UPROPERTY(Config)
	int32 BackgroundFrameLimit = 30;

	UPROPERTY(Config)
	bool bBackgroundSound = true;

	//처음 실행할 때만 기본 그래픽 단계를 적용하기 위한 기록
	UPROPERTY(Config)
	bool bQualityInitialized = false;

	//알기 전에는 0
	FIntPoint OutputResolution = FIntPoint::ZeroValue;

	bool bInBackground = false;

	//다른 창을 쓰기 직전의 제한
	float ForegroundFrameLimit = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void ApplyQualityLevels(const Scalability::FQualityLevels& Levels);

	void ApplyResolutionScale();
#pragma endregion
};
