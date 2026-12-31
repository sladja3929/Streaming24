// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "StreamGameUserSettings.generated.h"

//엔진이 저장하는 그래픽 설정에 음량, 마우스 감도, 임무 표시 여부를 더함. DefaultEngine.ini의 GameUserSettingsClassName으로 지정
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
#pragma endregion

#pragma region "Public Functions"
	//다른 설정 클래스가 지정되어 있으면 클래스 기본값
	static UStreamGameUserSettings* Get();

	virtual void SetToDefaults() override;

	//저장된 단계가 없는 첫 실행이면 기본 그래픽 단계를 적용하고 저장. 콘솔 변수를 바꾸므로 엔진이 설정을 다 읽은 뒤에 호출
	void InitializeQuality();

	//지금 적용 중인 단계. 그룹마다 다르면 -1
	int32 GetQualityLevel() const;

	void SetQualityLevel(int32 Level);

	//지금 적용 중인 제한. 0은 제한 없음
	float GetFrameLimit() const;

	void SetFrameLimit(float MaxFps);

	bool IsFullscreenEnabled() const { return GetFullscreenMode() != EWindowMode::Windowed; }

	void SetFullscreenEnabled(bool bEnabled);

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

	//처음 실행할 때만 기본 그래픽 단계를 적용하기 위한 기록
	UPROPERTY(Config)
	bool bQualityInitialized = false;
#pragma endregion
};
