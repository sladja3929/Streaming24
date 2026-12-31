// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/SettingsPanelWidget.h"
#include "Engine/World.h"
#include "Settings/StreamGameUserSettings.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/Menu/SettingRowWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSettingsPanelWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSettingsPanelWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "SettingsPanel"

void USettingsPanelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	TArray<FText> LimitLabels;

	for (const int32 Limit : FrameLimits)
	{
		LimitLabels.Add(Limit > 0 ? FText::AsNumber(Limit) : LOCTEXT("NoLimit", "제한 없음"));
	}

	QualityOption->SetOptions({ LOCTEXT("QualityLow", "낮음"), LOCTEXT("QualityMedium", "중간"), LOCTEXT("QualityHigh", "높음") });
	FrameLimitOption->SetOptions(LimitLabels);
	WindowModeOption->SetOptions({ LOCTEXT("Fullscreen", "전체 화면"), LOCTEXT("Windowed", "창 모드") });
	MissionOption->SetOptions({ LOCTEXT("MissionOn", "켜기"), LOCTEXT("MissionOff", "끄기") });
	VolumeSlider->SetRange(0.f, 1.f);
	SensitivitySlider->SetRange(UStreamGameUserSettings::MinMouseSensitivity, UStreamGameUserSettings::MaxMouseSensitivity);

	//에디터 플레이 창의 모드는 에디터가 정함
	WindowModeOption->SetIsEnabled(!GIsEditor);

	BackButton->OnClicked.AddUObject(this, &USettingsPanelWidget::HandleBack);
	QualityOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleQualityPicked);
	FrameLimitOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleFrameLimitPicked);
	WindowModeOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleWindowModePicked);
	VolumeSlider->OnValueChanged.BindUObject(this, &USettingsPanelWidget::HandleVolumeChanged);
	SensitivitySlider->OnValueChanged.BindUObject(this, &USettingsPanelWidget::HandleSensitivityChanged);
	MissionOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleMissionPicked);
}

void USettingsPanelWidget::Refresh()
{
	const UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
	QualityOption->SetSelected(Settings->GetQualityLevel());
	FrameLimitOption->SetSelected(FrameLimits.Find(FMath::RoundToInt32(Settings->GetFrameLimit())));
	WindowModeOption->SetSelected(Settings->IsFullscreenEnabled() ? 0 : 1);
	VolumeSlider->SetValue(Settings->GetMasterVolume());
	SensitivitySlider->SetValue(Settings->GetMouseSensitivity());
	MissionOption->SetSelected(Settings->AreMissionsShown() ? 0 : 1);
}

void USettingsPanelWidget::Save() const
{
	UStreamGameUserSettings::Get()->SaveSettings();
}

void USettingsPanelWidget::HandleBack()
{
	OnBack.ExecuteIfBound();
}

void USettingsPanelWidget::HandleQualityPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetQualityLevel(Index);
}

void USettingsPanelWidget::HandleFrameLimitPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetFrameLimit(FrameLimits[Index]);
}

void USettingsPanelWidget::HandleWindowModePicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetFullscreenEnabled(Index == 0);
}

void USettingsPanelWidget::HandleVolumeChanged(float Value)
{
	UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
	Settings->SetMasterVolume(Value);
	Settings->ApplyMasterVolume(*GetWorld());
}

void USettingsPanelWidget::HandleSensitivityChanged(float Value)
{
	UStreamGameUserSettings::Get()->SetMouseSensitivity(Value);
}

void USettingsPanelWidget::HandleMissionPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetMissionsShown(Index == 0);
}

#undef LOCTEXT_NAMESPACE
