//Fill out your copyright notice in the Description page of Project Settings.

#include "Debug/StreamDebugPanel.h"

#if !UE_BUILD_SHIPPING
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Player/StreamPlayerController.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Scalability.h"
#include "Sleep/SleepSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Weather/WeatherSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamDebugPanel, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamDebugPanel, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//StreamSkyDome.cpp의 강제 값
	const TCHAR* const CloudOverrideName = TEXT("Stream.CloudOverride");

	//WeatherVisuals.cpp의 강제 값
	const TCHAR* const PrecipitationOverrideName = TEXT("Stream.PrecipitationOverride");
	const TCHAR* const WetnessOverrideName = TEXT("Stream.WetnessOverride");
	const TCHAR* const SnowCoverOverrideName = TEXT("Stream.SnowCoverOverride");

	//CampfireStation.cpp의 강제 값
	const TCHAR* const CampfireFuelOverrideName = TEXT("Stream.Campfire.FuelOverride");
	const TCHAR* const CampfireStageOverrideName = TEXT("Stream.Campfire.StageOverride");

	//SleepSubsystem.cpp의 상한 수면 여부
	const TCHAR* const ForcedSleepName = TEXT("Stream.ForcedSleep");

	//게임 화면 위젯보다 앞
	constexpr int32 PanelZOrder = 1000;

	template <typename EnumType>
	FString EnumText(EnumType Value)
	{
		return StaticEnum<EnumType>()->GetDisplayNameTextByValue(static_cast<int64>(Value)).ToString();
	}

	//키보드 포커스를 가져가지 않아 열린 채로도 이동·화면 조작이 그대로 동작
	class SStreamDebugPanel : public SCompoundWidget
	{
	public:
#pragma region "Public Functions"
		SLATE_BEGIN_ARGS(SStreamDebugPanel) {}
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, APlayerController* InOwner);
#pragma endregion

	private:
#pragma region "Private Variables"
		TWeakObjectPtr<APlayerController> Owner;
#pragma endregion

#pragma region "Private Functions"
		TSharedRef<SWidget> MakeRow(const FText& Label, const TSharedRef<SWidget>& Content) const;
		TSharedRef<SWrapBox> MakeButtonBox() const;
		void AddButton(const TSharedRef<SWrapBox>& Box, const TAttribute<FText>& Label, TFunction<void()> Action) const;

		//0 미만 값은 "자동"으로 표시
		TSharedRef<SWidget> MakeOverrideSlider(TFunction<float()> GetValue, TFunction<void(float)> SetValue) const;
		TSharedRef<SWidget> MakeConsoleSlider(const TCHAR* VariableName) const;

		template <typename SubsystemType>
		SubsystemType* FindSubsystem() const
		{
			const UWorld* World = Owner.IsValid() ? Owner->GetWorld() : nullptr;
			return World ? World->GetSubsystem<SubsystemType>() : nullptr;
		}

		FText GetStatusText() const;
		FText GetQualityText() const;
		FText GetFrameLimitText() const;

		void SkipToHour(int32 Hour) const;
		void AdvanceMinutes(int32 Minutes) const;
		void SetTimeScale(float Scale) const;

		//깨어 있는 시간 상한까지 남은 시간을 지정
		void SetHoursUntilSleep(float Hours) const;
		void ForceWeather(TOptional<EStreamWeather> Weather) const;
		void ForceSeason(TOptional<EStreamSeason> Season) const;
		FText GetBroadcastText(FName ChannelId) const;
		void ToggleBroadcasting(FName ChannelId) const;
		void SetAllBroadcasting(bool bOn) const;
		void ForceClipEvent(FName ChannelId, FName EventId) const;
		void SetQuality(int32 Level) const;

		//0은 무제한
		void SetFrameLimit(int32 MaxFps) const;
#pragma endregion
	};

	void SStreamDebugPanel::Construct(const FArguments& InArgs, APlayerController* InOwner)
	{
		Owner = InOwner;

		//패널 밖을 누른 입력은 게임으로 전달
		SetVisibility(EVisibility::SelfHitTestInvisible);

		const TSharedRef<SWrapBox> TimeButtons = MakeButtonBox();

		for (const int32 Hour : { 5, 8, 13, 18, 22, 0 })
		{
			AddButton(TimeButtons, FText::FromString(FString::Printf(TEXT("%02d:00"), Hour)), [this, Hour]() { SkipToHour(Hour); });
		}

		AddButton(TimeButtons, INVTEXT("+10분"), [this]() { AdvanceMinutes(10); });
		AddButton(TimeButtons, INVTEXT("+1시간"), [this]() { AdvanceMinutes(GameTime::MinutesPerHour); });
		AddButton(TimeButtons, INVTEXT("+1일"), [this]() { AdvanceMinutes(GameTime::MinutesPerDay); });

		const TSharedRef<SWrapBox> ScaleButtons = MakeButtonBox();

		AddButton(ScaleButtons, TAttribute<FText>::CreateLambda([this]()
		{
			const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>();
			return Clock && Clock->IsClockPaused() ? INVTEXT("재개") : INVTEXT("정지");
		}), [this]()
		{
			if (UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>())
			{
				Clock->SetClockPaused(!Clock->IsClockPaused());
			}
		});

		for (const float Scale : { 1.f, 2.f, 5.f, 10.f, 30.f, 60.f, 120.f })
		{
			AddButton(ScaleButtons, FText::FromString(FString::Printf(TEXT("x%g"), Scale)), [this, Scale]() { SetTimeScale(Scale); });
		}

		const TSharedRef<SWrapBox> SleepButtons = MakeButtonBox();

		AddButton(SleepButtons, INVTEXT("바로 잠들기"), [this]()
		{
			if (USleepSubsystem* Sleep = FindSubsystem<USleepSubsystem>())
			{
				Sleep->StartSleep();
			}
		});

		AddButton(SleepButtons, INVTEXT("상한 1시간 전"), [this]() { SetHoursUntilSleep(1.f); });
		AddButton(SleepButtons, INVTEXT("상한 5분 전"), [this]() { SetHoursUntilSleep(5.f / GameTime::MinutesPerHour); });

		AddButton(SleepButtons, INVTEXT("방금 깬 상태"), [this]()
		{
			if (USleepSubsystem* Sleep = FindSubsystem<USleepSubsystem>())
			{
				Sleep->SetAwakeHours(0.f);
			}
		});

		AddButton(SleepButtons, TAttribute<FText>::CreateLambda([]()
		{
			const IConsoleVariable* ForcedSleep = IConsoleManager::Get().FindConsoleVariable(ForcedSleepName);
			return ForcedSleep && ForcedSleep->GetBool() ? INVTEXT("상한 수면: 켜짐") : INVTEXT("상한 수면: 꺼짐");
		}), []()
		{
			if (IConsoleVariable* ForcedSleep = IConsoleManager::Get().FindConsoleVariable(ForcedSleepName))
			{
				ForcedSleep->Set(!ForcedSleep->GetBool(), ECVF_SetByConsole);
			}
		});

		const TSharedRef<SWrapBox> WeatherButtons = MakeButtonBox();
		AddButton(WeatherButtons, INVTEXT("자동"), [this]() { ForceWeather({}); });
		const UEnum* WeatherEnum = StaticEnum<EStreamWeather>();

		//마지막 항목은 자동 생성되는 _MAX
		for (int32 Index = 0; Index < WeatherEnum->NumEnums() - 1; ++Index)
		{
			const EStreamWeather Weather = static_cast<EStreamWeather>(WeatherEnum->GetValueByIndex(Index));
			AddButton(WeatherButtons, WeatherEnum->GetDisplayNameTextByIndex(Index), [this, Weather]() { ForceWeather(Weather); });
		}

		const TSharedRef<SWrapBox> SeasonButtons = MakeButtonBox();
		AddButton(SeasonButtons, INVTEXT("자동"), [this]() { ForceSeason({}); });
		const UEnum* SeasonEnum = StaticEnum<EStreamSeason>();

		//마지막 항목은 자동 생성되는 _MAX
		for (int32 Index = 0; Index < SeasonEnum->NumEnums() - 1; ++Index)
		{
			const EStreamSeason Season = static_cast<EStreamSeason>(SeasonEnum->GetValueByIndex(Index));
			AddButton(SeasonButtons, SeasonEnum->GetDisplayNameTextByIndex(Index), [this, Season]() { ForceSeason(Season); });
		}

		//채널 버튼과 클립 버튼 목록은 패널을 열 때 만듦
		const TSharedRef<SWrapBox> BroadcastButtons = MakeButtonBox();
		AddButton(BroadcastButtons, INVTEXT("모두 켜기"), [this]() { SetAllBroadcasting(true); });
		AddButton(BroadcastButtons, INVTEXT("모두 끄기"), [this]() { SetAllBroadcasting(false); });

		//채널에 정의된 클립 이벤트마다 강제 발생 버튼 하나
		const TSharedRef<SWrapBox> ClipButtons = MakeButtonBox();
		bool bHasClipEvent = false;

		if (const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>())
		{
			for (const AChannelStation* Station : Simulation->GetStations())
			{
				const UChannelDefinition& Definition = *Station->GetDefinition();

				AddButton(BroadcastButtons, TAttribute<FText>::CreateLambda([this, ChannelId = Definition.ChannelId, Name = Definition.DisplayName]()
				{
					return FText::Format(INVTEXT("{0}: {1}"), Name, GetBroadcastText(ChannelId));
				}), [this, ChannelId = Definition.ChannelId]() { ToggleBroadcasting(ChannelId); });

				for (const FClipEventDefinition& Event : Definition.ClipEvents)
				{
					const FText Label = FText::FromString(FString::Printf(TEXT("%s: %s"), *Definition.DisplayName.ToString(), *Event.EventId.ToString()));
					AddButton(ClipButtons, Label, [this, ChannelId = Definition.ChannelId, EventId = Event.EventId]() { ForceClipEvent(ChannelId, EventId); });
					bHasClipEvent = true;
				}
			}
		}

		const TSharedRef<SWidget> ClipContent = bHasClipEvent ? TSharedRef<SWidget>(ClipButtons) : SNew(STextBlock).Text(INVTEXT("정의된 이벤트 없음")).ColorAndOpacity(FLinearColor::White);
		const TSharedRef<SWrapBox> HandheldButtons = MakeButtonBox();
		int32 HandheldViews = 0;

		for (const TCHAR* HandheldName : { TEXT("기본"), TEXT("1개"), TEXT("2개") })
		{
			AddButton(HandheldButtons, FText::FromString(HandheldName), [HandheldViews]()
			{
				if (IConsoleVariable* Views = IConsoleManager::Get().FindConsoleVariable(TEXT("Stream.BroadcastView.HandheldViews")))
				{
					Views->Set(HandheldViews, ECVF_SetByConsole);
				}
			});
			++HandheldViews;
		}

		//화로 단계는 구매 기록과 관계없이 화면만 바꿈
		const TSharedRef<SWrapBox> PitButtons = MakeButtonBox();
		int32 PitStage = 0;

		for (const TCHAR* PitName : { TEXT("자동"), TEXT("1단계"), TEXT("2단계"), TEXT("3단계") })
		{
			AddButton(PitButtons, FText::FromString(PitName), [PitStage]()
			{
				if (IConsoleVariable* Stage = IConsoleManager::Get().FindConsoleVariable(CampfireStageOverrideName))
				{
					Stage->Set(PitStage, ECVF_SetByConsole);
				}
			});
			++PitStage;
		}

		const TSharedRef<SWrapBox> QualityButtons = MakeButtonBox();
		int32 QualityLevel = 0;

		for (const TCHAR* QualityName : { TEXT("낮음"), TEXT("중간"), TEXT("높음"), TEXT("에픽") })
		{
			AddButton(QualityButtons, FText::FromString(QualityName), [this, QualityLevel]() { SetQuality(QualityLevel); });
			++QualityLevel;
		}

		const TSharedRef<SWrapBox> FrameLimitButtons = MakeButtonBox();

		for (const int32 MaxFps : { 30, 60, 120, 0 })
		{
			AddButton(FrameLimitButtons, MaxFps > 0 ? FText::AsNumber(MaxFps) : INVTEXT("무제한"), [this, MaxFps]() { SetFrameLimit(MaxFps); });
		}

		const TSharedRef<SWrapBox> ViewButtons = MakeButtonBox();

		AddButton(ViewButtons, INVTEXT("상태 표시"), []()
		{
			if (IConsoleVariable* Overlay = IConsoleManager::Get().FindConsoleVariable(TEXT("Stream.DebugOverlay")))
			{
				Overlay->Set(!Overlay->GetBool(), ECVF_SetByConsole);
			}
		});

		AddButton(ViewButtons, INVTEXT("FPS"), [this]()
		{
			if (Owner.IsValid())
			{
				Owner->ConsoleCommand(TEXT("stat fps"));
			}
		});

		AddButton(ViewButtons, INVTEXT("프레임 시간"), [this]()
		{
			if (Owner.IsValid())
			{
				Owner->ConsoleCommand(TEXT("stat unit"));
			}
		});

		ChildSlot
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(16.f)
		[
			SNew(SBox)
			.WidthOverride(460.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.88f))
				.Padding(12.f)
				//패널 위를 누른 입력이 게임으로 넘어가지 않도록 처리
				.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(INVTEXT("디버그 패널 (F9)"))
						.ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 4.f, 0.f, 8.f)
					[
						SNew(STextBlock)
						.Text(this, &SStreamDebugPanel::GetStatusText)
						.ColorAndOpacity(FLinearColor::White)
						.AutoWrapText(true)
					]

					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("시각"), TimeButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("배속"), ScaleButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("수면"), SleepButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("기후"), WeatherButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("계절"), SeasonButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("구름량"), MakeConsoleSlider(CloudOverrideName))]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("비·눈"), MakeConsoleSlider(PrecipitationOverrideName))]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("젖음"), MakeConsoleSlider(WetnessOverrideName))]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("눈 덮임"), MakeConsoleSlider(SnowCoverOverrideName))]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("방송"), BroadcastButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("클립"), ClipContent)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("모닥불"), MakeConsoleSlider(CampfireFuelOverrideName))]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("화로"), PitButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("휴대 화면"), HandheldButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("그래픽"), QualityButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("FPS 제한"), FrameLimitButtons)]
					+ SVerticalBox::Slot().AutoHeight()[MakeRow(INVTEXT("표시"), ViewButtons)]
				]
			]
		];
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeRow(const FText& Label, const TSharedRef<SWidget>& Content) const
	{
		return SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(64.f)
				[
					SNew(STextBlock)
					.Text(Label)
					.ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
				]
			]

			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.VAlign(VAlign_Center)
			.Padding(0.f, 2.f)
			[
				Content
			];
	}

	TSharedRef<SWrapBox> SStreamDebugPanel::MakeButtonBox() const
	{
		return SNew(SWrapBox).UseAllottedSize(true);
	}

	void SStreamDebugPanel::AddButton(const TSharedRef<SWrapBox>& Box, const TAttribute<FText>& Label, TFunction<void()> Action) const
	{
		Box->AddSlot()
		.Padding(2.f)
		[
			SNew(SButton)
			.IsFocusable(false)
			.Text(Label)
			.OnClicked_Lambda([Action = MoveTemp(Action)]()
			{
				Action();
				return FReply::Handled();
			})
		];
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeConsoleSlider(const TCHAR* VariableName) const
	{
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(VariableName);

		if (!Variable)
		{
			return SNew(STextBlock).Text(INVTEXT("사용할 수 없음"));
		}

		return MakeOverrideSlider([Variable]() { return Variable->GetFloat(); }, [Variable](float Value) { Variable->Set(Value, ECVF_SetByConsole); });
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeOverrideSlider(TFunction<float()> GetValue, TFunction<void(float)> SetValue) const
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);

		Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(2.f, 0.f, 6.f, 0.f)
		[
			SNew(SButton)
			.IsFocusable(false)
			.Text(INVTEXT("자동"))
			.OnClicked_Lambda([SetValue]()
			{
				SetValue(-1.f);
				return FReply::Handled();
			})
		];

		Row->AddSlot()
		.FillWidth(1.f)
		.VAlign(VAlign_Center)
		[
			SNew(SSlider)
			.IsFocusable(false)
			.MinValue(0.f)
			.MaxValue(1.f)
			.Value_Lambda([GetValue]() { return FMath::Max(GetValue(), 0.f); })
			.OnValueChanged_Lambda([SetValue](float Value) { SetValue(Value); })
		];

		Row->AddSlot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(8.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox)
			.WidthOverride(40.f)
			[
				SNew(STextBlock)
				.ColorAndOpacity(FLinearColor::White)
				.Text_Lambda([GetValue]()
				{
					const float Value = GetValue();
					return Value < 0.f ? INVTEXT("자동") : FText::FromString(FString::Printf(TEXT("%.2f"), Value));
				})
			]
		];

		return Row;
	}

	FText SStreamDebugPanel::GetStatusText() const
	{
		const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>();
		const UWeatherSubsystem* Weather = FindSubsystem<UWeatherSubsystem>();

		if (!Clock || !Weather)
		{
			return INVTEXT("플레이 중에만 사용할 수 있음");
		}

		return FText::FromString(FString::Printf(TEXT("%d일차 %02d:%02d %s | 배속 x%g%s | 계절 %s (%s) | 기후 %s (%s) | 그래픽 %s | FPS 제한 %s"),
			Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), *EnumText(Clock->GetPhase()),
			Clock->GetTimeScale(), Clock->IsClockPaused() ? TEXT(" 정지") : TEXT(""),
			*EnumText(Weather->GetSeason()), Weather->IsSeasonForced() ? TEXT("강제") : TEXT("자동"),
			*EnumText(Weather->GetWeather()), Weather->IsWeatherForced() ? TEXT("강제") : TEXT("자동"),
			*GetQualityText().ToString(), *GetFrameLimitText().ToString()));
	}

	FText SStreamDebugPanel::GetFrameLimitText() const
	{
		const float MaxFps = GEngine ? GEngine->GetMaxFPS() : 0.f;
		return MaxFps > 0.f ? FText::AsNumber(FMath::RoundToInt32(MaxFps)) : INVTEXT("무제한");
	}

	FText SStreamDebugPanel::GetQualityText() const
	{
		//실제 적용 중인 단계 기준. 그룹마다 단계가 다르면 -1
		switch (Scalability::GetQualityLevels().GetSingleQualityLevel())
		{
		case 0:
			return INVTEXT("낮음");
		case 1:
			return INVTEXT("중간");
		case 2:
			return INVTEXT("높음");
		case 3:
			return INVTEXT("에픽");
		case 4:
			return INVTEXT("시네마틱");
		default:
			return INVTEXT("사용자 지정");
		}
	}

	void SStreamDebugPanel::SkipToHour(int32 Hour) const
	{
		if (const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>())
		{
			//지난 시각이면 다음 날로 진행. 수면과 같은 시뮬레이션을 거침
			const int32 Target = Hour * GameTime::MinutesPerHour;
			AdvanceMinutes((Target - Clock->GetMinuteOfDay() + GameTime::MinutesPerDay) % GameTime::MinutesPerDay);
		}
	}

	void SStreamDebugPanel::AdvanceMinutes(int32 Minutes) const
	{
		if (USleepSubsystem* Sleep = FindSubsystem<USleepSubsystem>())
		{
			Sleep->SkipMinutes(Minutes);
		}
	}

	void SStreamDebugPanel::SetHoursUntilSleep(float Hours) const
	{
		const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>();
		USleepSubsystem* Sleep = FindSubsystem<USleepSubsystem>();

		if (Clock && Sleep)
		{
			Sleep->SetAwakeHours(FMath::Max(Clock->GetTuning().MaxAwakeHours - Hours, 0.f));
		}
	}

	void SStreamDebugPanel::SetTimeScale(float Scale) const
	{
		if (UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>())
		{
			Clock->SetTimeScale(Scale);
		}
	}

	void SStreamDebugPanel::ForceWeather(TOptional<EStreamWeather> Weather) const
	{
		if (UWeatherSubsystem* WeatherSubsystem = FindSubsystem<UWeatherSubsystem>())
		{
			WeatherSubsystem->SetForcedWeather(Weather);
		}
	}

	void SStreamDebugPanel::ForceSeason(TOptional<EStreamSeason> Season) const
	{
		if (UWeatherSubsystem* WeatherSubsystem = FindSubsystem<UWeatherSubsystem>())
		{
			WeatherSubsystem->SetForcedSeason(Season);
		}
	}

	FText SStreamDebugPanel::GetBroadcastText(FName ChannelId) const
	{
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();
		const FChannelState* State = Progress ? Progress->FindChannel(ChannelId) : nullptr;

		//개설 전에는 눌러도 켜지지 않음
		return State ? FText::FromString(EnumText(State->BroadcastState)) : INVTEXT("미개설");
	}

	void SStreamDebugPanel::ToggleBroadcasting(FName ChannelId) const
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>();

		if (AChannelStation* Station = Simulation ? Simulation->FindStation(ChannelId) : nullptr)
		{
			Station->SetBroadcasting(!Station->IsBroadcasting());
		}
	}

	void SStreamDebugPanel::SetAllBroadcasting(bool bOn) const
	{
		if (const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>())
		{
			for (AChannelStation* Station : Simulation->GetStations())
			{
				Station->SetBroadcasting(bOn);
			}
		}
	}

	void SStreamDebugPanel::ForceClipEvent(FName ChannelId, FName EventId) const
	{
		if (UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>())
		{
			Simulation->ForceClipEvent(ChannelId, EventId);
		}
	}

	void SStreamDebugPanel::SetQuality(int32 Level) const
	{
		//스케일 그룹(해상도 배율 포함)만 적용. 저장된 사용자 설정(창 해상도·수직 동기화·프레임 제한)은 그대로. 에디터에서는 에디터 뷰포트 품질도 함께 바뀜
		Scalability::FQualityLevels Levels;
		Levels.SetFromSingleQualityLevel(Level);
		Scalability::SetQualityLevels(Levels);
		DEBUG_LOG(TEXT("그래픽 품질 단계 %d 적용"), Level);
	}

	void SStreamDebugPanel::SetFrameLimit(int32 MaxFps) const
	{
		//t.MaxFPS만 바꾸고 저장하지 않음. 에디터에서는 에디터 화면에도 함께 적용
		if (GEngine)
		{
			GEngine->SetMaxFPS(MaxFps);
			DEBUG_LOG(TEXT("프레임 제한 %d 적용 (0은 무제한)"), MaxFps);
		}
	}

	//포커스가 게임·화면·패널 어디에 있어도 F9를 받도록 Slate 입력 앞단에서 처리
	class FStreamDebugPanelInput : public IInputProcessor
	{
	public:
#pragma region "Public Functions"
		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
		virtual const TCHAR* GetDebugName() const override { return TEXT("StreamDebugPanel"); }
#pragma endregion
	};

	TSharedPtr<FStreamDebugPanelInput> InputProcessor;
	TSharedPtr<SWidget> PanelWidget;
	TWeakObjectPtr<APlayerController> PanelOwner;

	bool IsScreenOpen()
	{
		const AStreamPlayerController* Controller = Cast<AStreamPlayerController>(PanelOwner.Get());
		return Controller && Controller->IsScreenOpen();
	}

	//패널을 누를 수 있도록 커서 표시. 마우스 버튼을 누르고 있는 동안에는 시점 조작
	void ShowCursor(APlayerController& Owner)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Owner.SetInputMode(InputMode);
		Owner.SetShowMouseCursor(true);
	}

	void OpenPanel()
	{
		APlayerController* Owner = PanelOwner.Get();
		UGameViewportClient* Viewport = Owner && Owner->GetWorld() ? Owner->GetWorld()->GetGameViewport() : nullptr;

		if (!Viewport || PanelWidget.IsValid())
		{
			return;
		}

		PanelWidget = SNew(SStreamDebugPanel, Owner);
		Viewport->AddViewportWidgetContent(PanelWidget.ToSharedRef(), PanelZOrder);

		//화면이 열려 있으면 이미 커서가 보이므로 입력 모드를 건드리지 않음
		if (!IsScreenOpen())
		{
			ShowCursor(*Owner);
		}
	}

	void ClosePanel(bool bRestoreInput)
	{
		if (!PanelWidget.IsValid())
		{
			return;
		}

		APlayerController* Owner = PanelOwner.Get();

		if (UGameViewportClient* Viewport = Owner && Owner->GetWorld() ? Owner->GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(PanelWidget.ToSharedRef());
		}

		PanelWidget.Reset();

		if (bRestoreInput && Owner && !IsScreenOpen())
		{
			Owner->SetInputMode(FInputModeGameOnly());
			Owner->SetShowMouseCursor(false);
		}
	}

	void FStreamDebugPanelInput::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
	{
		if (!PanelWidget.IsValid())
		{
			return;
		}

		APlayerController* Owner = PanelOwner.Get();

		if (!Owner)
		{
			PanelWidget.Reset();
			return;
		}

		//화면을 닫으면 컨트롤러가 커서를 숨기므로 패널이 열려 있는 동안 다시 표시
		if (!Owner->ShouldShowMouseCursor())
		{
			ShowCursor(*Owner);
		}
	}

	bool FStreamDebugPanelInput::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
	{
		if (InKeyEvent.GetKey() != EKeys::F9 || InKeyEvent.IsRepeat() || !PanelOwner.IsValid())
		{
			return false;
		}

		//에디터의 다른 창에 입력 중일 때는 가로채지 않음
		const TSharedPtr<SViewport> GameViewport = SlateApp.GetGameViewport();

		if (!GameViewport.IsValid() || !GameViewport->HasAnyUserFocusOrFocusedDescendants())
		{
			return false;
		}

		if (PanelWidget.IsValid())
		{
			ClosePanel(true);
		}
		else
		{
			OpenPanel();
		}

		return true;
	}
}

void StreamDebugPanel::Register(APlayerController& Owner)
{
	if (!FSlateApplication::IsInitialized() || !Owner.IsLocalController())
	{
		return;
	}

	//이전 월드의 감시가 남아 있으면 정리
	if (InputProcessor.IsValid())
	{
		ClosePanel(false);
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}

	PanelOwner = &Owner;
	InputProcessor = MakeShared<FStreamDebugPanelInput>();
	FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor);
}

void StreamDebugPanel::Unregister(const APlayerController& Owner)
{
	if (PanelOwner.Get() != &Owner || !InputProcessor.IsValid())
	{
		return;
	}

	//월드가 끝나는 중이므로 입력 모드는 되돌리지 않음
	ClosePanel(false);

	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}

	InputProcessor.Reset();
	PanelOwner.Reset();
}
#endif
