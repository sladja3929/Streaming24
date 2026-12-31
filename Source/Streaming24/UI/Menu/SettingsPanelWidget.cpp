// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/SettingsPanelWidget.h"
#include "Components/WidgetSwitcher.h"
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

namespace
{
	//전체 품질 선택지에서 "사용자 지정"의 자리. 단계 셋 바로 뒤
	constexpr int32 CustomQualityIndex = UStreamGameUserSettings::QualityLevelCount;

	TArray<FText> MakeFrameLimitLabels(const TArray<int32>& Limits)
	{
		TArray<FText> Labels;

		for (const int32 Limit : Limits)
		{
			Labels.Add(Limit > 0 ? FText::AsNumber(Limit) : LOCTEXT("NoLimit", "제한 없음"));
		}

		return Labels;
	}
}

void USettingsPanelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	const TArray<FText> LevelLabels = { LOCTEXT("QualityLow", "낮음"), LOCTEXT("QualityMedium", "중간"), LOCTEXT("QualityHigh", "높음") };
	const TArray<FText> OnOffLabels = { LOCTEXT("On", "켜기"), LOCTEXT("Off", "끄기") };
	TArray<FText> QualityLabels = LevelLabels;
	QualityLabels.Add(LOCTEXT("QualityCustom", "사용자 지정"));

	WindowModeOption->SetOptions({ LOCTEXT("Fullscreen", "전체 화면"), LOCTEXT("Windowed", "창 모드") });
	FrameLimitOption->SetOptions(MakeFrameLimitLabels(FrameLimits));
	//EStreamResolutionScale과 같은 순서
	ResolutionScaleOption->SetOptions({ LOCTEXT("ScaleAuto", "자동"), LOCTEXT("ScalePerformance", "성능"), LOCTEXT("ScaleBalanced", "균형"), LOCTEXT("ScaleQuality", "품질"), LOCTEXT("ScaleNative", "원본") });
	VSyncOption->SetOptions(OnOffLabels);
	FieldOfViewSlider->SetRange(UStreamGameUserSettings::MinFieldOfView, UStreamGameUserSettings::MaxFieldOfView);
	FieldOfViewSlider->SetDisplay(LOCTEXT("Degrees", "{0}°"), 1.f);
	QualityOption->SetOptions(QualityLabels);
	VolumeSlider->SetRange(0.f, 1.f);
	BackgroundSoundOption->SetOptions(OnOffLabels);
	SensitivitySlider->SetRange(UStreamGameUserSettings::MinMouseSensitivity, UStreamGameUserSettings::MaxMouseSensitivity);
	MissionOption->SetOptions(OnOffLabels);
	BackgroundFrameLimitOption->SetOptions(MakeFrameLimitLabels(BackgroundFrameLimits));

	//에디터 플레이에서는 에디터가 창과 다른 창을 쓸 때의 동작을 정함
	WindowModeOption->SetIsEnabled(!GIsEditor);
	VSyncOption->SetIsEnabled(!GIsEditor);
	BackgroundSoundOption->SetIsEnabled(!GIsEditor);
	BackgroundFrameLimitOption->SetIsEnabled(!GIsEditor);

	const auto InitGroup = [this, &LevelLabels](USettingOptionWidget& Option, EStreamQualityGroup Group)
	{
		Option.SetOptions(LevelLabels);
		Option.OnPicked.BindUObject(this, &USettingsPanelWidget::HandleGroupPicked, Group);
	};

	InitGroup(*ShadowOption, EStreamQualityGroup::Shadow);
	InitGroup(*FoliageOption, EStreamQualityGroup::Foliage);
	InitGroup(*EffectsOption, EStreamQualityGroup::Effects);
	InitGroup(*TextureOption, EStreamQualityGroup::Texture);

	BackButton->OnClicked.AddUObject(this, &USettingsPanelWidget::HandleBack);
	WindowModeOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleWindowModePicked);
	FrameLimitOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleFrameLimitPicked);
	ResolutionScaleOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleResolutionScalePicked);
	VSyncOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleVSyncPicked);
	FieldOfViewSlider->OnValueChanged.BindUObject(this, &USettingsPanelWidget::HandleFieldOfViewChanged);
	QualityOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleQualityPicked);
	VolumeSlider->OnValueChanged.BindUObject(this, &USettingsPanelWidget::HandleVolumeChanged);
	BackgroundSoundOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleBackgroundSoundPicked);
	SensitivitySlider->OnValueChanged.BindUObject(this, &USettingsPanelWidget::HandleSensitivityChanged);
	MissionOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleMissionPicked);
	BackgroundFrameLimitOption->OnPicked.BindUObject(this, &USettingsPanelWidget::HandleBackgroundFrameLimitPicked);

	TabButtons = { DisplayTab, GraphicsTab, SoundTab, GameTab };

	for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
	{
		TabButtons[Index]->OnClicked.AddUObject(this, &USettingsPanelWidget::SetTab, Index);
	}

	SetTab(0);
}

void USettingsPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	//창 모드를 바꾸면 화면 크기가 나중에 정해지므로 자동 배율이 바뀔 때 다시 표시
	UStreamGameUserSettings::Get()->OnResolutionScaleChanged.AddUObject(this, &USettingsPanelWidget::RefreshGraphics);
}

void USettingsPanelWidget::SetTab(int32 Index)
{
	TabPages->SetActiveWidgetIndex(Index);

	for (int32 TabIndex = 0; TabIndex < TabButtons.Num(); ++TabIndex)
	{
		TabButtons[TabIndex]->SetButtonStyle(TabIndex == Index ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	}
}

void USettingsPanelWidget::Refresh()
{
	const UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
	WindowModeOption->SetSelected(Settings->IsFullscreenEnabled() ? 0 : 1);
	FrameLimitOption->SetSelected(FrameLimits.Find(FMath::RoundToInt32(Settings->GetFrameLimit())));
	ResolutionScaleOption->SetSelected(static_cast<int32>(Settings->GetResolutionScaleMode()));
	VSyncOption->SetSelected(Settings->IsVSyncEnabled() ? 0 : 1);
	FieldOfViewSlider->SetValue(Settings->GetFieldOfView());
	VolumeSlider->SetValue(Settings->GetMasterVolume());
	BackgroundSoundOption->SetSelected(Settings->IsBackgroundSoundEnabled() ? 0 : 1);
	SensitivitySlider->SetValue(Settings->GetMouseSensitivity());
	MissionOption->SetSelected(Settings->AreMissionsShown() ? 0 : 1);
	BackgroundFrameLimitOption->SetSelected(BackgroundFrameLimits.Find(Settings->GetBackgroundFrameLimit()));
	RefreshGraphics();
}

void USettingsPanelWidget::RefreshGraphics()
{
	const UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
	const int32 Level = Settings->GetQualityLevel();
	const bool bCustom = Level < 0 || Level >= CustomQualityIndex;
	QualityOption->SetSelected(bCustom ? CustomQualityIndex : Level);
	//직접 고르는 값이 아니라 항목들이 서로 다르다는 표시
	QualityOption->SetOptionEnabled(CustomQualityIndex, bCustom);
	ShadowOption->SetSelected(Settings->GetGroupLevel(EStreamQualityGroup::Shadow));
	FoliageOption->SetSelected(Settings->GetGroupLevel(EStreamQualityGroup::Foliage));
	EffectsOption->SetSelected(Settings->GetGroupLevel(EStreamQualityGroup::Effects));
	TextureOption->SetSelected(Settings->GetGroupLevel(EStreamQualityGroup::Texture));

	const float AutoScale = Settings->GetResolutionScale(EStreamResolutionScale::Auto, Settings->GetBaseLevel());
	ResolutionScaleOption->SetOptionLabel(static_cast<int32>(EStreamResolutionScale::Auto), FText::Format(LOCTEXT("ScaleAutoValue", "자동 ({0}%)"), FMath::RoundToInt32(AutoScale)));
}

void USettingsPanelWidget::Save() const
{
	UStreamGameUserSettings::Get()->SaveSettings();
}

void USettingsPanelWidget::HandleBack()
{
	OnBack.ExecuteIfBound();
}

void USettingsPanelWidget::HandleWindowModePicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetFullscreenEnabled(Index == 0);
}

void USettingsPanelWidget::HandleFrameLimitPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetFrameLimit(FrameLimits[Index]);
}

void USettingsPanelWidget::HandleResolutionScalePicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetResolutionScaleMode(static_cast<EStreamResolutionScale>(Index));
}

void USettingsPanelWidget::HandleVSyncPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetVerticalSyncEnabled(Index == 0);
}

void USettingsPanelWidget::HandleFieldOfViewChanged(float Value)
{
	//표시하는 정수와 같은 값을 적용
	UStreamGameUserSettings::Get()->SetFieldOfView(FMath::RoundToFloat(Value));
}

void USettingsPanelWidget::HandleQualityPicked(int32 Index)
{
	if (Index != CustomQualityIndex)
	{
		UStreamGameUserSettings::Get()->SetQualityLevel(Index);
	}
}

void USettingsPanelWidget::HandleGroupPicked(int32 Index, EStreamQualityGroup Group)
{
	UStreamGameUserSettings::Get()->SetGroupLevel(Group, Index);
}

void USettingsPanelWidget::HandleVolumeChanged(float Value)
{
	UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
	Settings->SetMasterVolume(Value);
	Settings->ApplyMasterVolume(*GetWorld());
}

void USettingsPanelWidget::HandleBackgroundSoundPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetBackgroundSoundEnabled(Index == 0);
}

void USettingsPanelWidget::HandleSensitivityChanged(float Value)
{
	UStreamGameUserSettings::Get()->SetMouseSensitivity(Value);
}

void USettingsPanelWidget::HandleMissionPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetMissionsShown(Index == 0);
}

void USettingsPanelWidget::HandleBackgroundFrameLimitPicked(int32 Index)
{
	UStreamGameUserSettings::Get()->SetBackgroundFrameLimit(BackgroundFrameLimits[Index]);
}

void USettingsPanelWidget::NativeDestruct()
{
	UStreamGameUserSettings::Get()->OnResolutionScaleChanged.RemoveAll(this);
	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
