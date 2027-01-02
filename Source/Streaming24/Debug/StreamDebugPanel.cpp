//Fill out your copyright notice in the Description page of Project Settings.

#include "Debug/StreamDebugPanel.h"

#if !UE_BUILD_SHIPPING
#include "Algo/Sort.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/Campfire/CampfireStation.h"
#include "Channel/ChannelStation.h"
#include "Channel/Record/RecordStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Data/FirewoodBlockDefinition.h"
#include "Data/StreamTuningData.h"
#include "Debug/ChannelPropPreview.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Mission/MissionSubsystem.h"
#include "Player/StreamPlayerController.h"
#include "Progress/ChannelTrend.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Scalability.h"
#include "Settings/StreamGameUserSettings.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"
#include "Sleep/SleepSubsystem.h"
#include "Styling/CoreStyle.h"
#include "UI/MissionKey.h"
#include "UI/MissionListWidget.h"
#include "UI/MoneyFormat.h"
#include "UI/StreamInteractionHUD.h"
#include "Weather/WeatherSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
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

	//RecordStation.cpp의 강제 값
	const TCHAR* const RecordGaugeOverrideName = TEXT("Stream.Record.GaugeOverride");
	const TCHAR* const RecordGenreOverrideName = TEXT("Stream.Record.GenreOverride");
	const TCHAR* const RecordMachineOverrideName = TEXT("Stream.Record.MachineOverride");

	//방송 화면을 휴대 화면에 나눠 보여 주는 수
	const TCHAR* const HandheldViewsName = TEXT("Stream.BroadcastView.HandheldViews");

	//LiveChatSubsystem.cpp의 강제 값
	const TCHAR* const ChatViewersOverrideName = TEXT("Stream.Chat.ViewersOverride");

	//SleepSubsystem.cpp의 상한 수면 여부
	const TCHAR* const ForcedSleepName = TEXT("Stream.ForcedSleep");

	//채널 탭은 ChannelId를 키로 사용
	const FName GeneralTab(TEXT("Debug_General"));
	const FName PropPreviewTab(TEXT("Debug_PropPreview"));
	const FName GraphicsTab(TEXT("Debug_Graphics"));

	//패널을 닫았다 열어도 보던 탭 유지
	FName SelectedTab = GeneralTab;

	//재료 버튼을 한 번 눌렀을 때 늘어나는 재고
	constexpr int32 DebugStockAmount = 3;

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

		//탭 버튼과 내용의 순서
		TArray<FName> TabKeys;
#pragma endregion

#pragma region "Private Functions"
		TSharedRef<SWidget> MakeGeneralTab() const;
		TSharedRef<SWidget> MakeMissionButtons() const;
		TSharedRef<SWidget> MakeChannelTab(const AChannelStation& Station) const;

		//임시: 레벨에 AChannelPropPreview가 없으면 nullptr
		TSharedPtr<SWidget> MakePropPreviewTab() const;
		TSharedRef<SWidget> MakeGraphicsTab() const;
		void AddTab(const TSharedRef<SWrapBox>& Bar, const TSharedRef<SWidgetSwitcher>& Pages, FName Key, const FText& Label, const TSharedRef<SWidget>& Page);

		//현재 레벨에 없는 채널의 탭을 보고 있었으면 첫 탭
		int32 GetTabIndex() const { return FMath::Max(TabKeys.IndexOfByKey(SelectedTab), 0); }

		void AddRow(const TSharedRef<SVerticalBox>& Rows, const FText& Label, const TSharedRef<SWidget>& Content) const;
		TSharedRef<SWidget> MakeRow(const FText& Label, const TSharedRef<SWidget>& Content) const;
		TSharedRef<SWrapBox> MakeButtonBox() const;
		void AddButton(const TSharedRef<SWrapBox>& Box, const TAttribute<FText>& Label, TFunction<void()> Action) const;

		//누르면 콘솔 변수를 Value로 지정
		void AddConsoleButton(const TSharedRef<SWrapBox>& Box, const FText& Label, const TCHAR* VariableName, int32 Value) const;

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

		//다른 탭에 켜 둔 강제 값의 이름. 없으면 빈 문자열
		FString GetForcedText() const;
		FText GetQualityText() const;
		FText GetFrameLimitText() const;

		void AddMoney(int32 Amount) const;
		void SkipToHour(int32 Hour) const;
		void AdvanceMinutes(int32 Minutes) const;
		void SetTimeScale(float Scale) const;

		//깨어 있는 시간 상한까지 남은 시간을 지정
		void SetHoursUntilSleep(float Hours) const;
		void ForceWeather(TOptional<EStreamWeather> Weather) const;
		void ForceSeason(TOptional<EStreamSeason> Season) const;
		bool IsChannelOpened(FName ChannelId) const;

		bool IsChannelClosed(FName ChannelId) const;

		//돈을 쓰지 않고 시작 장비까지 산 것으로 기록하며 개설. 폐쇄된 채널이면 다시 엶
		void OpenChannel(FName ChannelId) const;
		void AddStock(FName ChannelId) const;

		//지난 Days일(오늘 포함) 동안 하루에 DailyChange명씩 바뀐 것처럼 자정 기록을 다시 만듦
		void MakeSubscriberTrend(FName ChannelId, int32 Days, double DailyChange) const;
		int32 GetChopCount(FName ChannelId) const;
		void SetChopCount(FName ChannelId, int32 Count) const;
		FText GetBroadcastText(FName ChannelId) const;
		void ToggleBroadcasting(FName ChannelId) const;
		void SetAllBroadcasting(bool bOn) const;
		void ForceClipEvent(FName ChannelId, FName EventId) const;

		//없으면 nullptr
		ARecordStation* FindRecordStation(FName ChannelId) const;
		ACampfireStation* FindCampfireStation(FName ChannelId) const;
		FText GetDecorText(TWeakObjectPtr<const UDecorShopItem> Decor) const;
		void ToggleDecor(const UDecorShopItem* Decor) const;
		void StartNewGame(bool bTutorial) const;
		void ExecuteCommand(const TCHAR* Command) const;

		//개설 전이면 nullptr
		FChannelState* FindChannelState(FName ChannelId) const;

		//임무 목록의 모습만 확인. 실제 임무는 가려질 뿐 바뀌지 않고, 지우면 다시 보임
		void ShowMissionSample(int32 LineCount) const;
		void AdvanceMissionSample() const;
		void ClearMissionSample() const;
		void ToggleMissionKeySample() const;
		AStreamInteractionHUD* FindHUD() const { return Owner.IsValid() ? Owner->GetHUD<AStreamInteractionHUD>() : nullptr; }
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

		const TSharedRef<SWrapBox> TabBar = MakeButtonBox();
		const TSharedRef<SWidgetSwitcher> Pages = SNew(SWidgetSwitcher).WidgetIndex(this, &SStreamDebugPanel::GetTabIndex);
		AddTab(TabBar, Pages, GeneralTab, INVTEXT("일반"), MakeGeneralTab());

		//채널 탭 목록은 패널을 열 때 만듦
		if (const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>())
		{
			TArray<const AChannelStation*> Stations;

			for (const AChannelStation* Station : Simulation->GetStations())
			{
				Stations.Add(Station);
			}

			//등록 순서는 실행마다 다를 수 있어 이름순으로 고정
			Algo::Sort(Stations, [](const AChannelStation* A, const AChannelStation* B) { return A->GetDefinition()->ChannelId.LexicalLess(B->GetDefinition()->ChannelId); });

			for (const AChannelStation* Station : Stations)
			{
				const UChannelDefinition& Definition = *Station->GetDefinition();
				AddTab(TabBar, Pages, Definition.ChannelId, Definition.DisplayName, MakeChannelTab(*Station));
			}
		}

		if (const TSharedPtr<SWidget> PropPreviewPage = MakePropPreviewTab())
		{
			AddTab(TabBar, Pages, PropPreviewTab, INVTEXT("소품(임시)"), PropPreviewPage.ToSharedRef());
		}

		AddTab(TabBar, Pages, GraphicsTab, INVTEXT("그래픽"), MakeGraphicsTab());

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
						.Text(INVTEXT("디버그 패널 (F2)   게임 화면을 누르면 닫힘"))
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

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.f, 0.f, 0.f, 8.f)
					[
						TabBar
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						Pages
					]
				]
			]
		];
	}

	void SStreamDebugPanel::AddTab(const TSharedRef<SWrapBox>& Bar, const TSharedRef<SWidgetSwitcher>& Pages, FName Key, const FText& Label, const TSharedRef<SWidget>& Page)
	{
		const int32 Index = TabKeys.Add(Key);
		Pages->AddSlot()[Page];

		Bar->AddSlot()
		.Padding(2.f)
		[
			SNew(SButton)
			.IsFocusable(false)
			.Text(Label)
			.ButtonColorAndOpacity_Lambda([this, Index]() { return GetTabIndex() == Index ? FLinearColor(1.f, 0.6f, 0.1f) : FLinearColor::White; })
			.OnClicked_Lambda([Key]()
			{
				SelectedTab = Key;
				return FReply::Handled();
			})
		];
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeGeneralTab() const
	{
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

		const TSharedRef<SWrapBox> BroadcastButtons = MakeButtonBox();
		AddButton(BroadcastButtons, INVTEXT("모두 켜기"), [this]() { SetAllBroadcasting(true); });
		AddButton(BroadcastButtons, INVTEXT("모두 끄기"), [this]() { SetAllBroadcasting(false); });

		const TSharedRef<SWrapBox> HandheldButtons = MakeButtonBox();
		int32 HandheldViews = 0;

		for (const TCHAR* HandheldName : { TEXT("기본"), TEXT("1개"), TEXT("2개") })
		{
			AddConsoleButton(HandheldButtons, FText::FromString(HandheldName), HandheldViewsName, HandheldViews);
			++HandheldViews;
		}

		const TSharedRef<SWrapBox> MoneyButtons = MakeButtonBox();

		for (const int32 Amount : { 10, 100, 1000, -100, -1000 })
		{
			AddButton(MoneyButtons, MoneyFormat::Text(Amount, true), [this, Amount]() { AddMoney(Amount); });
		}

		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		AddButton(MoneyButtons, INVTEXT("지금 정산"), [this]()
		{
			const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>();
			UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();

			if (Clock && Progress)
			{
				Progress->Settle(Clock->GetTotalMinutes());
			}
		});

		const TSharedRef<SWrapBox> MissionButtons = MakeButtonBox();
		AddButton(MissionButtons, INVTEXT("튜토리얼부터 새로 시작"), [this]() { StartNewGame(true); });
		AddButton(MissionButtons, INVTEXT("건너뛰고 새로 시작"), [this]() { StartNewGame(false); });
		AddButton(MissionButtons, INVTEXT("지금 묶음 넘기기"), [this]()
		{
			if (UMissionSubsystem* Missions = FindSubsystem<UMissionSubsystem>())
			{
				Missions->CompleteActiveGroup();
			}
		});

		const TSharedRef<SWrapBox> LoanButtons = MakeButtonBox();
		AddButton(LoanButtons, INVTEXT("다음 0시에 상환"), [this]() { ExecuteCommand(TEXT("Stream.Loan Due")); });
		AddButton(LoanButtons, INVTEXT("연체한 채 다음 0시에 상환"), [this]() { ExecuteCommand(TEXT("Stream.Loan Overdue")); });
		AddButton(LoanButtons, INVTEXT("다음 0시에 마지막 상환"), [this]() { ExecuteCommand(TEXT("Stream.Loan Last")); });

		AddRow(Rows, INVTEXT("돈"), MoneyButtons);
		AddRow(Rows, INVTEXT("대출"), LoanButtons);
		AddRow(Rows, INVTEXT("임무"), MissionButtons);
		AddRow(Rows, INVTEXT("시각"), TimeButtons);
		AddRow(Rows, INVTEXT("배속"), ScaleButtons);
		AddRow(Rows, INVTEXT("수면"), SleepButtons);
		AddRow(Rows, INVTEXT("기후"), WeatherButtons);
		AddRow(Rows, INVTEXT("계절"), SeasonButtons);
		AddRow(Rows, INVTEXT("구름량"), MakeConsoleSlider(CloudOverrideName));
		AddRow(Rows, INVTEXT("비·눈"), MakeConsoleSlider(PrecipitationOverrideName));
		AddRow(Rows, INVTEXT("젖음"), MakeConsoleSlider(WetnessOverrideName));
		AddRow(Rows, INVTEXT("눈 덮임"), MakeConsoleSlider(SnowCoverOverrideName));
		AddRow(Rows, INVTEXT("방송"), BroadcastButtons);
		AddRow(Rows, INVTEXT("휴대 화면"), HandheldButtons);
		AddRow(Rows, INVTEXT("임무 예시"), MakeMissionButtons());
		return Rows;
	}

	void SStreamDebugPanel::StartNewGame(bool bTutorial) const
	{
		if (UMissionSubsystem* Missions = FindSubsystem<UMissionSubsystem>())
		{
			Missions->StartNewGame(bTutorial);
		}
	}

	void SStreamDebugPanel::ExecuteCommand(const TCHAR* Command) const
	{
		if (Owner.IsValid())
		{
			GEngine->Exec(Owner->GetWorld(), Command);
		}
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeMissionButtons() const
	{
		const TSharedRef<SWrapBox> Buttons = MakeButtonBox();
		AddButton(Buttons, INVTEXT("2줄"), [this]() { ShowMissionSample(2); });
		AddButton(Buttons, INVTEXT("4줄"), [this]() { ShowMissionSample(4); });
		AddButton(Buttons, INVTEXT("한 칸 진행"), [this]() { AdvanceMissionSample(); });
		AddButton(Buttons, INVTEXT("지우기"), [this]() { ClearMissionSample(); });
		AddButton(Buttons, TAttribute<FText>::CreateLambda([this]() { return FindHUD() && FindHUD()->HasMissionKeysOverride() ? INVTEXT("조작 강조: 켜짐") : INVTEXT("조작 강조: 꺼짐"); }), [this]() { ToggleMissionKeySample(); });
		return Buttons;
	}

	void SStreamDebugPanel::ShowMissionSample(int32 LineCount) const
	{
		AStreamInteractionHUD* HUD = FindHUD();

		if (!HUD)
		{
			return;
		}

		static const FMissionLine SampleLines[] =
		{
			{ INVTEXT("장작 넣기"), 0, 2 },
			{ INVTEXT("불 붙이기") },
			{ INVTEXT("모닥불 방송 켜기") },
			{ INVTEXT("시청자 10명 모으기"), 0, 10 }
		};

		FMissionGroup Sample;
		Sample.Id = FName(TEXT("DebugSample"), LineCount);
		Sample.Title = INVTEXT("첫 방송 켜기");
		Sample.Lines.Append(SampleLines, FMath::Min(LineCount, static_cast<int32>(UE_ARRAY_COUNT(SampleLines))));
		HUD->SetMissionOverride(Sample);
	}

	void SStreamDebugPanel::AdvanceMissionSample() const
	{
		AStreamInteractionHUD* HUD = FindHUD();

		if (!HUD || !HUD->GetMissionOverride())
		{
			return;
		}

		FMissionGroup Sample = HUD->GetMissionOverride().GetValue();
		FMissionLine* Line = Sample.Lines.FindByPredicate([](const FMissionLine& Item) { return !Item.IsDone(); });

		if (Line)
		{
			++Line->Count;
			HUD->SetMissionOverride(Sample);
		}
	}

	void SStreamDebugPanel::ClearMissionSample() const
	{
		if (AStreamInteractionHUD* HUD = FindHUD())
		{
			HUD->SetMissionOverride({});
		}
	}

	void SStreamDebugPanel::ToggleMissionKeySample() const
	{
		if (AStreamInteractionHUD* HUD = FindHUD())
		{
			HUD->SetMissionKeysOverride(HUD->HasMissionKeysOverride() ? TOptional<TArray<FName>>() : TArray<FName>{ MissionKey::Interact, MissionKey::Clip, MissionKey::Handheld });
		}
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeChannelTab(const AChannelStation& Station) const
	{
		const UChannelDefinition& Definition = *Station.GetDefinition();
		const FName ChannelId = Definition.ChannelId;

		//개설해야 쓸 수 있는 줄. 개설 전에는 누를 수 없음
		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox).IsEnabled_Lambda([this, ChannelId]() { return IsChannelOpened(ChannelId); });

		//장비의 상태를 바꾸는 줄. 채널을 열지 않아도 장비가 있으면 누를 수 있음
		const TSharedRef<SVerticalBox> Equipment = SNew(SVerticalBox).IsEnabled_Lambda([this, ChannelId]() { return IsChannelOpened(ChannelId) || IsChannelClosed(ChannelId); });

		const TSharedRef<SWrapBox> OpenButtons = MakeButtonBox();
		AddButton(OpenButtons, TAttribute<FText>::CreateLambda([this, ChannelId]()
		{
			if (IsChannelOpened(ChannelId))
			{
				return INVTEXT("개설됨");
			}

			return IsChannelClosed(ChannelId) ? INVTEXT("개설 (장비 있음)") : INVTEXT("개설 (세트가 없으면 가진 것으로 함)");
		}), [this, ChannelId]() { OpenChannel(ChannelId); });

		const TSharedRef<SWrapBox> BroadcastButtons = MakeButtonBox();
		AddButton(BroadcastButtons, TAttribute<FText>::CreateLambda([this, ChannelId]() { return GetBroadcastText(ChannelId); }), [this, ChannelId]() { ToggleBroadcasting(ChannelId); });
		AddRow(Rows, INVTEXT("방송"), BroadcastButtons);

		const TSharedRef<SWrapBox> GrowthButtons = MakeButtonBox();

		for (const int32 Amount : { 100, 500 })
		{
			AddButton(GrowthButtons, FText::Format(INVTEXT("구독자 +{0}"), Amount), [this, ChannelId, Amount]()
			{
				if (FChannelState* State = FindChannelState(ChannelId))
				{
					State->Subscribers += Amount;
				}
			});
		}

		AddButton(GrowthButtons, INVTEXT("초반 유입 끝내기"), [this, ChannelId]()
		{
			if (FChannelState* State = FindChannelState(ChannelId))
			{
				State->LaunchEndMinutes = 0;
			}
		});

		AddRow(Rows, INVTEXT("성장"), GrowthButtons);

		const TSharedRef<SWrapBox> FreshnessButtons = MakeButtonBox();

		for (const int32 Percent : { 0, 50, 100 })
		{
			AddButton(FreshnessButtons, FText::Format(INVTEXT("{0}%"), Percent), [this, ChannelId, Percent]()
			{
				if (FChannelState* State = FindChannelState(ChannelId))
				{
					State->Freshness = Percent / 100.0;
				}
			});
		}

		AddRow(Rows, INVTEXT("신선도"), FreshnessButtons);

		//채널 분석의 안내와 그래프를 확인하기 위한 추이. 지금 구독자 수에 맞춰 지난 날들의 기록을 다시 만듦
		const TSharedRef<SWrapBox> TrendButtons = MakeButtonBox();
		AddButton(TrendButtons, INVTEXT("오늘 줄어듦"), [this, ChannelId]() { MakeSubscriberTrend(ChannelId, 1, -5.0); });
		AddButton(TrendButtons, INVTEXT("나흘째 줄어듦"), [this, ChannelId]() { MakeSubscriberTrend(ChannelId, 4, -5.0); });
		AddButton(TrendButtons, INVTEXT("늘어남"), [this, ChannelId]() { MakeSubscriberTrend(ChannelId, 4, 5.0); });
		AddButton(TrendButtons, INVTEXT("열흘 넘게 늘어남"), [this, ChannelId]() { MakeSubscriberTrend(ChannelId, ChannelTrend::HistoryDays, 5.0); });
		AddButton(TrendButtons, INVTEXT("제자리"), [this, ChannelId]() { MakeSubscriberTrend(ChannelId, 4, 0.0); });
		AddRow(Rows, INVTEXT("구독자 추이"), TrendButtons);

		//모든 채널에 함께 적용
		const TSharedRef<SWrapBox> ChatButtons = MakeButtonBox();

		for (const int32 Viewers : { 1, 10, 100, 1000 })
		{
			AddConsoleButton(ChatButtons, FText::Format(INVTEXT("시청자 {0}명"), Viewers), ChatViewersOverrideName, Viewers);
		}

		AddConsoleButton(ChatButtons, INVTEXT("실제 시청자"), ChatViewersOverrideName, -1);
		AddRow(Rows, INVTEXT("채팅 속도"), ChatButtons);

		const TSharedRef<SWrapBox> ClosureButtons = MakeButtonBox();
		AddButton(ClosureButtons, INVTEXT("지금 폐쇄"), [this, ChannelId]()
		{
			if (UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>())
			{
				Progress->CloseChannel(ChannelId);
			}
		});
		AddRow(Rows, INVTEXT("폐쇄"), ClosureButtons);

		if (!Definition.Materials.IsEmpty())
		{
			const TSharedRef<SWrapBox> StockButtons = MakeButtonBox();
			AddButton(StockButtons, FText::Format(INVTEXT("모든 종류 +{0} (레코드는 모두 갖기)"), DebugStockAmount), [this, ChannelId]() { AddStock(ChannelId); });
			AddRow(Equipment, INVTEXT("재고"), StockButtons);
		}

		if (!Definition.ClipEvents.IsEmpty())
		{
			const TSharedRef<SWrapBox> ClipButtons = MakeButtonBox();

			for (const FClipEventDefinition& Event : Definition.ClipEvents)
			{
				AddButton(ClipButtons, FText::FromName(Event.EventId), [this, ChannelId, EventId = Event.EventId]() { ForceClipEvent(ChannelId, EventId); });
			}

			AddRow(Rows, INVTEXT("클립"), ClipButtons);
		}

		//누르면 사지 않은 꾸미기는 돈 없이 받고, 가진 꾸미기는 놓거나 치움. 구매 기록과 시청자 보정도 바뀜
		const TSharedRef<SWrapBox> DecorButtons = MakeButtonBox();
		const UShopSubsystem* Shop = Station.GetWorld()->GetSubsystem<UShopSubsystem>();

		for (const UShopItemDefinition* Item : Shop ? Shop->GetItems() : TConstArrayView<TObjectPtr<UShopItemDefinition>>())
		{
			const UDecorShopItem* Decor = Cast<UDecorShopItem>(Item);

			if (Decor && Decor->Channel == &Definition)
			{
				AddButton(DecorButtons, TAttribute<FText>::CreateSP(this, &SStreamDebugPanel::GetDecorText, TWeakObjectPtr<const UDecorShopItem>(Decor)),
					[this, WeakDecor = TWeakObjectPtr<const UDecorShopItem>(Decor)]() { ToggleDecor(WeakDecor.Get()); });
			}
		}

		if (DecorButtons->GetChildren()->Num() > 0)
		{
			AddRow(Equipment, INVTEXT("꾸미기"), DecorButtons);
		}

		if (Station.IsA<ACampfireStation>())
		{
			//저장되는 불 상태를 바꿈. 비 세기는 일반 탭의 비·눈으로 강제
			const TSharedRef<SWrapBox> FireButtons = MakeButtonBox();
			AddButton(FireButtons, INVTEXT("붙이기·끄기 (비 무시)"), [this, ChannelId]()
			{
				if (ACampfireStation* Campfire = FindCampfireStation(ChannelId))
				{
					Campfire->DebugToggleFire();
				}
			});

			const TSharedRef<SWrapBox> DampButtons = MakeButtonBox();

			for (const int32 Percent : { 0, 50, 95 })
			{
				AddButton(DampButtons, FText::FromString(FString::Printf(TEXT("%d%%"), Percent)), [this, ChannelId, Percent]()
				{
					if (ACampfireStation* Campfire = FindCampfireStation(ChannelId))
					{
						Campfire->DebugSetDampness(Percent / 100.f);
					}
				});
			}

			AddRow(Equipment, INVTEXT("불"), FireButtons);
			AddRow(Equipment, INVTEXT("비에 젖음"), DampButtons);

			//아래 두 줄은 화면만 바꿈. 게이지, 구매 기록, 시청자 배율은 그대로
			const TSharedRef<SWrapBox> PitButtons = MakeButtonBox();
			int32 PitStage = 0;

			for (const TCHAR* PitName : { TEXT("자동"), TEXT("1단계"), TEXT("2단계"), TEXT("3단계") })
			{
				AddConsoleButton(PitButtons, FText::FromString(PitName), CampfireStageOverrideName, PitStage);
				++PitStage;
			}

			AddRow(Equipment, INVTEXT("연료 모습"), MakeConsoleSlider(CampfireFuelOverrideName));
			AddRow(Equipment, INVTEXT("화로 모습"), PitButtons);

			//쪼갬목 구매가 풀리는 조건. 누르면 저장되는 횟수가 바뀜
			const TSharedRef<SWrapBox> ChopButtons = MakeButtonBox();
			AddButton(ChopButtons, TAttribute<FText>::CreateLambda([this, ChannelId]() { return FText::Format(INVTEXT("팬 절단목 {0}개 (+1)"), GetChopCount(ChannelId)); }),
				[this, ChannelId]() { SetChopCount(ChannelId, GetChopCount(ChannelId) + 1); });
			AddButton(ChopButtons, INVTEXT("0개로"), [this, ChannelId]() { SetChopCount(ChannelId, 0); });
			AddRow(Equipment, INVTEXT("장작 패기"), ChopButtons);
		}
		else if (Station.IsA<ARecordStation>())
		{
			//강제 값은 채널 정의의 Materials 순서대로 1부터
			const TSharedRef<SWrapBox> GenreButtons = MakeButtonBox();
			AddConsoleButton(GenreButtons, INVTEXT("자동"), RecordGenreOverrideName, 0);

			for (int32 Index = 0; Index < Definition.Materials.Num(); ++Index)
			{
				if (const UChannelMaterialDefinition* Material = Definition.Materials[Index])
				{
					AddConsoleButton(GenreButtons, Material->DisplayName, RecordGenreOverrideName, Index + 1);
				}
			}

			//기계·재생·판 모습은 화면만 바꿈
			const TSharedRef<SWrapBox> MachineButtons = MakeButtonBox();
			int32 MachineStage = 0;

			for (const TCHAR* MachineName : { TEXT("자동"), TEXT("1단계"), TEXT("2단계"), TEXT("3단계") })
			{
				AddConsoleButton(MachineButtons, FText::FromString(MachineName), RecordMachineOverrideName, MachineStage);
				++MachineStage;
			}

			const auto AddRecordButton = [this, ChannelId = Definition.ChannelId](const TSharedRef<SWrapBox>& Buttons, const FText& Label, TFunction<void(ARecordStation&)> Action)
			{
				AddButton(Buttons, Label, [this, ChannelId, Action]()
				{
					if (ARecordStation* Record = FindRecordStation(ChannelId))
					{
						Action(*Record);
					}
				});
			};

			const TSharedRef<SWrapBox> DeckButtons = MakeButtonBox();
			AddRecordButton(DeckButtons, INVTEXT("튐 시작·멈춤"), [](ARecordStation& Record) { Record.DebugToggleSkip(); });
			AddRecordButton(DeckButtons, INVTEXT("면 뒤집기"), [](ARecordStation& Record) { Record.DebugTurnOver(); });
			AddRecordButton(DeckButtons, INVTEXT("면 끝내기"), [](ARecordStation& Record) { Record.DebugEndSide(); });

			const TSharedRef<SWrapBox> DustButtons = MakeButtonBox();

			for (const int32 Percent : { 0, 50, 100 })
			{
				AddRecordButton(DustButtons, FText::FromString(FString::Printf(TEXT("%d%%"), Percent)), [Percent](ARecordStation& Record) { Record.DebugSetDust(Percent / 100.f); });
			}

			AddRow(Equipment, INVTEXT("재생 상태"), DeckButtons);
			AddRow(Equipment, INVTEXT("판 먼지"), DustButtons);
			AddRow(Equipment, INVTEXT("기계 모습"), MachineButtons);
			AddRow(Equipment, INVTEXT("재생 모습"), MakeConsoleSlider(RecordGaugeOverrideName));
			AddRow(Equipment, INVTEXT("판 모습"), GenreButtons);
		}

		const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
		AddRow(Page, INVTEXT("채널"), OpenButtons);
		Page->AddSlot().AutoHeight()[Rows];
		Page->AddSlot().AutoHeight()[Equipment];
		return Page;
	}

	TSharedPtr<SWidget> SStreamDebugPanel::MakePropPreviewTab() const
	{
		TArray<AChannelPropPreview*> Previews;

		for (AChannelPropPreview* Preview : TActorRange<AChannelPropPreview>(Owner->GetWorld()))
		{
			Previews.Add(Preview);
		}

		if (Previews.IsEmpty())
		{
			return nullptr;
		}

		//찾는 순서는 실행마다 다를 수 있어 이름순으로 고정
		Algo::Sort(Previews, [](const AChannelPropPreview* A, const AChannelPropPreview* B) { return A->GetDisplayName().CompareTo(B->GetDisplayName()) < 0; });

		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);

		for (AChannelPropPreview* Preview : Previews)
		{
			const TSharedRef<SWrapBox> StageButtons = MakeButtonBox();

			for (int32 Stage = 0; Stage <= Preview->GetStageCount(); ++Stage)
			{
				const TWeakObjectPtr<AChannelPropPreview> WeakPreview = Preview;

				//지금 단계는 앞에 점 표시
				AddButton(StageButtons, TAttribute<FText>::CreateLambda([WeakPreview, Stage]()
				{
					const FText Name = Stage > 0 ? FText::Format(INVTEXT("{0}단계"), Stage) : INVTEXT("숨김");
					return WeakPreview.IsValid() && WeakPreview->GetStage() == Stage ? FText::Format(INVTEXT("● {0}"), Name) : Name;
				}), [WeakPreview, Stage]()
				{
					if (AChannelPropPreview* Target = WeakPreview.Get())
					{
						Target->SetStage(Stage);
					}
				});
			}

			if (Preview->HasOnAirSign())
			{
				const TWeakObjectPtr<AChannelPropPreview> WeakPreview = Preview;

				AddButton(StageButtons, TAttribute<FText>::CreateLambda([WeakPreview]()
				{
					return WeakPreview.IsValid() && WeakPreview->IsOnAir() ? INVTEXT("● 방송 중 표시") : INVTEXT("방송 중 표시");
				}), [WeakPreview]()
				{
					if (AChannelPropPreview* Target = WeakPreview.Get())
					{
						Target->SetOnAir(!Target->IsOnAir());
					}
				});
			}

			AddRow(Rows, Preview->GetDisplayName(), StageButtons);
		}

		return Rows;
	}

	TSharedRef<SWidget> SStreamDebugPanel::MakeGraphicsTab() const
	{
		const TSharedRef<SWrapBox> QualityButtons = MakeButtonBox();
		int32 QualityLevel = 0;

		for (const TCHAR* QualityName : { TEXT("낮음"), TEXT("중간"), TEXT("높음") })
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

		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		AddRow(Rows, INVTEXT("그래픽"), QualityButtons);
		AddRow(Rows, INVTEXT("FPS 제한"), FrameLimitButtons);
		AddRow(Rows, INVTEXT("표시"), ViewButtons);
		return Rows;
	}

	void SStreamDebugPanel::AddRow(const TSharedRef<SVerticalBox>& Rows, const FText& Label, const TSharedRef<SWidget>& Content) const
	{
		Rows->AddSlot().AutoHeight()[MakeRow(Label, Content)];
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

	void SStreamDebugPanel::AddConsoleButton(const TSharedRef<SWrapBox>& Box, const FText& Label, const TCHAR* VariableName, int32 Value) const
	{
		AddButton(Box, Label, [VariableName, Value]()
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(VariableName))
			{
				Variable->Set(Value, ECVF_SetByConsole);
			}
		});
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
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();

		if (!Clock || !Weather || !Progress)
		{
			return INVTEXT("플레이 중에만 사용할 수 있음");
		}

		return FText::FromString(FString::Printf(TEXT("%d일차 %02d:%02d %s | %s | 배속 x%g%s | 계절 %s (%s) | 기후 %s (%s) | 그래픽 %s | FPS 제한 %s%s"),
			Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), *EnumText(Clock->GetPhase()),

			//패널이 HUD의 소유금액을 가림
			*MoneyFormat::Text(Progress->GetMoney()).ToString(),
			Clock->GetTimeScale(), Clock->IsClockPaused() ? TEXT(" 정지") : TEXT(""),
			*EnumText(Weather->GetSeason()), Weather->IsSeasonForced() ? TEXT("강제") : TEXT("자동"),
			*EnumText(Weather->GetWeather()), Weather->IsWeatherForced() ? TEXT("강제") : TEXT("자동"),
			*GetQualityText().ToString(), *GetFrameLimitText().ToString(), *GetForcedText()));
	}

	FString SStreamDebugPanel::GetForcedText() const
	{
		struct FForcedValue
		{
			const TCHAR* VariableName;
			const TCHAR* Label;

			//이 값 이상이면 강제 중
			float Threshold;
		};

		static const FForcedValue ForcedValues[] =
		{
			{ CloudOverrideName, TEXT("구름량"), 0.f },
			{ PrecipitationOverrideName, TEXT("비·눈"), 0.f },
			{ WetnessOverrideName, TEXT("젖음"), 0.f },
			{ SnowCoverOverrideName, TEXT("눈 덮임"), 0.f },
			{ CampfireFuelOverrideName, TEXT("연료 모습"), 0.f },
			{ CampfireStageOverrideName, TEXT("화로 모습"), 1.f },
			{ RecordGaugeOverrideName, TEXT("재생 모습"), 0.f },
			{ RecordGenreOverrideName, TEXT("판 모습"), 1.f },
			{ RecordMachineOverrideName, TEXT("기계 모습"), 1.f },
			{ ChatViewersOverrideName, TEXT("채팅 시청자 수"), 0.f },
		};

		TArray<FString> Labels;

		for (const FForcedValue& Forced : ForcedValues)
		{
			const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Forced.VariableName);

			if (Variable && Variable->GetFloat() >= Forced.Threshold)
			{
				Labels.Add(Forced.Label);
			}
		}

		const AStreamInteractionHUD* HUD = FindHUD();

		if (HUD && HUD->GetMissionOverride())
		{
			Labels.Add(TEXT("임무 예시"));
		}

		if (HUD && HUD->HasMissionKeysOverride())
		{
			Labels.Add(TEXT("조작 강조"));
		}

		return Labels.IsEmpty() ? FString() : FString::Printf(TEXT(" | 강제 중: %s"), *FString::Join(Labels, TEXT(", ")));
	}

	FText SStreamDebugPanel::GetFrameLimitText() const
	{
		const float MaxFps = GEngine ? GEngine->GetMaxFPS() : 0.f;
		return MaxFps > 0.f ? FText::AsNumber(FMath::RoundToInt32(MaxFps)) : INVTEXT("무제한");
	}

	FText SStreamDebugPanel::GetQualityText() const
	{
		//실제 적용 중인 단계 기준. 그룹마다 단계가 다르면 -1
		switch (UStreamGameUserSettings::Get()->GetQualityLevel())
		{
		case 0:
			return INVTEXT("낮음");
		case 1:
			return INVTEXT("중간");
		case 2:
			return INVTEXT("높음");
		case 3:
			return INVTEXT("시네마틱");
		default:
			return INVTEXT("사용자 지정");
		}
	}

	void SStreamDebugPanel::AddMoney(int32 Amount) const
	{
		if (UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>())
		{
			Progress->AddMoney(Amount);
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

	bool SStreamDebugPanel::IsChannelClosed(FName ChannelId) const
	{
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();
		return Progress && Progress->IsChannelClosed(ChannelId);
	}

	bool SStreamDebugPanel::IsChannelOpened(FName ChannelId) const
	{
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();
		return Progress && Progress->FindChannel(ChannelId);
	}

	FChannelState* SStreamDebugPanel::FindChannelState(FName ChannelId) const
	{
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();
		return Progress ? Progress->FindChannel(ChannelId) : nullptr;
	}

	void SStreamDebugPanel::OpenChannel(FName ChannelId) const
	{
		ExecuteCommand(*FString::Printf(TEXT("Stream.Channel %s Open"), *ChannelId.ToString()));
	}

	int32 SStreamDebugPanel::GetChopCount(FName ChannelId) const
	{
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();
		const FChannelState* State = Progress ? Progress->FindOpenOrClosedChannel(ChannelId) : nullptr;
		return State ? State->ActionCounts.FindRef(UFirewoodBlockDefinition::ChopActionName) : 0;
	}

	void SStreamDebugPanel::SetChopCount(FName ChannelId, int32 Count) const
	{
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();

		if (FChannelState* State = Progress ? Progress->FindOpenOrClosedChannel(ChannelId) : nullptr)
		{
			State->ActionCounts.Add(UFirewoodBlockDefinition::ChopActionName, Count);
			Progress->AddMoney(0.0);
		}
	}

	void SStreamDebugPanel::MakeSubscriberTrend(FName ChannelId, int32 Days, double DailyChange) const
	{
		if (FChannelState* State = FindChannelState(ChannelId))
		{
			const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>();
			const int32 ClockDay = Clock ? static_cast<int32>(Clock->GetTotalMinutes() / GameTime::MinutesPerDay) + 1 : 1;
			State->PastDays.Reset();

			//아직 지나지 않은 날 수라도 그래프의 날짜가 겹치지 않게 1일차부터 셈
			const int32 Today = FMath::Max(ClockDay, Days + 1);

			//수익과 시청자는 분석 화면을 보기 위한 값으로, 구독자 수에 비례하게만 채움
			for (int32 Day = Days; Day > 0; --Day)
			{
				const double Subscribers = FMath::Max(State->Subscribers - DailyChange * Day, 0.0);
				const double Viewers = Subscribers * 0.05;
				State->PastDays.Add({ Today - Day, Subscribers, Viewers * 0.5, Viewers * GameTime::MinutesPerDay, GameTime::MinutesPerDay });
			}
		}
	}

	void SStreamDebugPanel::AddStock(FName ChannelId) const
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>();
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();
		const AChannelStation* Station = Simulation ? Simulation->FindStation(ChannelId) : nullptr;
		FChannelState* State = Progress ? Progress->FindOpenOrClosedChannel(ChannelId) : nullptr;

		if (!Station || !State)
		{
			return;
		}

		for (const UChannelMaterialDefinition* Material : Station->GetDefinition()->Materials)
		{
			if (Material)
			{
				int32& Stock = State->MaterialStock.FindOrAdd(Material->MaterialId);
				const int32 Limit = Material->MaxStock > 0 ? FMath::Max(Material->MaxStock, Stock) : MAX_int32;
				Stock = Material->bReusable ? 1 : FMath::Min(Stock + DebugStockAmount, Limit);
			}
		}

		Progress->AddMoney(0.0);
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

	ARecordStation* SStreamDebugPanel::FindRecordStation(FName ChannelId) const
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>();
		return Simulation ? Cast<ARecordStation>(Simulation->FindStation(ChannelId)) : nullptr;
	}

	ACampfireStation* SStreamDebugPanel::FindCampfireStation(FName ChannelId) const
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>();
		return Simulation ? Cast<ACampfireStation>(Simulation->FindStation(ChannelId)) : nullptr;
	}

	void SStreamDebugPanel::ForceClipEvent(FName ChannelId, FName EventId) const
	{
		if (UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>())
		{
			Simulation->ForceClipEvent(ChannelId, EventId);
		}
	}

	FText SStreamDebugPanel::GetDecorText(TWeakObjectPtr<const UDecorShopItem> Decor) const
	{
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();

		if (!Progress || !Decor.IsValid())
		{
			return FText::GetEmpty();
		}

		const FText State = !Decor->IsOwned(*Progress) ? INVTEXT("없음") : Decor->IsPlaced(*Progress) ? INVTEXT("놓임") : INVTEXT("치움");
		return FText::Format(INVTEXT("{0}: {1}"), Decor->DisplayName, State);
	}

	void SStreamDebugPanel::ToggleDecor(const UDecorShopItem* Decor) const
	{
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>();

		if (!Progress || !Decor || !Decor->IsUsable(*Progress))
		{
			return;
		}

		if (Decor->IsOwned(*Progress))
		{
			Decor->SetPlaced(*Progress, !Decor->IsPlaced(*Progress));
		}
		else
		{
			Progress->AddPurchase(Decor->ItemId);
		}
	}

	void SStreamDebugPanel::SetQuality(int32 Level) const
	{
		//스케일 그룹만 적용하고, 해상도 배율은 설정 메뉴에서 고른 방식을 유지. 저장된 사용자 설정(창 해상도·수직 동기화·프레임 제한)은 그대로. 에디터에서는 에디터 뷰포트 품질도 함께 바뀜
		Scalability::FQualityLevels Levels;
		Levels.SetFromSingleQualityLevel(Level);
		const UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
		Levels.ResolutionQuality = Settings->GetResolutionScale(Settings->GetResolutionScaleMode(), Level);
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

	//포커스가 게임·화면·패널 어디에 있어도 F2를 받도록 Slate 입력 앞단에서 처리
	class FStreamDebugPanelInput : public IInputProcessor
	{
	public:
#pragma region "Public Functions"
		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
		virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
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

	//패널을 누를 수 있도록 커서 표시
	void ShowCursor(APlayerController& Owner)
	{
		//패널 위에서 뗀 키는 게임에 전달되지 않으므로 누르던 키를 먼저 뗌
		Owner.FlushPressedKeys();

		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Owner.SetInputMode(InputMode);
		Owner.SetShowMouseCursor(true);
	}

	void HideCursor(APlayerController& Owner)
	{
		Owner.SetInputMode(FInputModeGameOnly());
		Owner.SetShowMouseCursor(false);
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
			HideCursor(*Owner);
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

		//PC 같은 화면을 닫으면 컨트롤러가 커서를 숨기므로 다시 표시
		if (!Owner->ShouldShowMouseCursor())
		{
			ShowCursor(*Owner);
		}
	}

	bool FStreamDebugPanelInput::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
	{
		if (InKeyEvent.GetKey() != EKeys::F2 || InKeyEvent.IsRepeat() || !PanelOwner.IsValid())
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

	bool FStreamDebugPanelInput::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
	{
		if (!PanelWidget.IsValid() || !PanelOwner.IsValid() || IsScreenOpen())
		{
			return false;
		}

		const TSharedPtr<SViewport> GameViewport = SlateApp.GetGameViewport();
		const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(MouseEvent.GetScreenSpacePosition(), SlateApp.GetInteractiveTopLevelWindows());

		//패널은 빈 곳을 통과시키므로 경로에 있으면 패널 안의 단추를 누른 것
		if (!GameViewport.IsValid() || !Path.IsValid() || !Path.ContainsWidget(GameViewport.Get()) || Path.ContainsWidget(PanelWidget.Get()))
		{
			return false;
		}

		//게임 화면을 누르면 패널을 닫고 시점 조작으로 돌아감. 이 누름은 게임에 전달하지 않음
		ClosePanel(true);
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
