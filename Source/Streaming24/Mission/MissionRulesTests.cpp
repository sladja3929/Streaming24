// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/ChannelDefinition.h"
#include "Interaction/StreamAction.h"
#include "Misc/AutomationTest.h"
#include "Mission/MissionCatalog.h"
#include "Mission/MissionProgress.h"
#include "Mission/MissionRules.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/MissionListWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMissionRulesTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMissionRulesTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags MissionTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	const FName TestChannelId(TEXT("Test"));

	FMissionCondition MakeCondition(EMissionConditionType Type, FName ChannelId = NAME_None, FName Name = NAME_None, int32 Count = 1, float Value = 0.f)
	{
		return FMissionCondition{ Type, ChannelId, Name, Count, Value };
	}

	FMissionLineDefinition MakeLine(const FMissionCondition& Condition, bool bSinceShown = false)
	{
		FMissionLineDefinition Line;
		Line.Label = FText::FromString(TEXT("줄"));
		Line.Condition = Condition;
		Line.bSinceShown = bSinceShown;
		return Line;
	}

	struct FMissionFixture
	{
		//월드 없이 진행 상태 객체만 사용
		UStreamProgressSubsystem* Progress = NewObject<UStreamProgressSubsystem>();
		UChannelDefinition* Channel = NewObject<UChannelDefinition>();
		UMissionCatalog* Catalog = NewObject<UMissionCatalog>();
		FDayPhaseWeights PhaseWeights;
		EStreamWeather Weather = EStreamWeather::Clear;

		float RainStrength = 0.f;
		int32 TotalMinutes = 0;

		FMissionFixture()
		{
			Channel->ChannelId = TestChannelId;
			Channel->Gauges.SetNum(1);
			Progress->OpenChannel(*Channel);
		}

		FMissionGroupDefinition& AddGroup(TArray<FMissionGroupDefinition>& Groups, FName GroupId, TArray<FMissionLineDefinition> Lines) const
		{
			FMissionGroupDefinition& Group = Groups.AddDefaulted_GetRef();
			Group.GroupId = GroupId;
			Group.Lines = MoveTemp(Lines);
			return Group;
		}

		FChannelState& State() const { return *Progress->FindChannel(TestChannelId); }

		FMissionProgress& Missions() const { return Progress->GetMissions(); }

		//판정 한 번. 화면에 나갈 표시를 반환
		FMissionGroup Advance() const
		{
			const auto Find = [this](FName ChannelId)
			{
				return ChannelId == TestChannelId ? TOptional<FChannelContext>(FChannelContext{ *Channel, PhaseWeights, Weather }) : TOptional<FChannelContext>();
			};

			const FMissionContext Context{ *Progress, TotalMinutes, Weather, Find, RainStrength };
			MissionRules::Advance(*Catalog, Context, Missions());
			return MissionRules::MakeDisplay(*Catalog, Context, Missions());
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionTutorialTest, "Streaming24.Mission.Tutorial", MissionTestFlags)

bool FMissionTutorialTest::RunTest(const FString& Parameters)
{
	FMissionFixture Fixture;
	Fixture.Missions().bTutorial = true;
	Fixture.AddGroup(Fixture.Catalog->TutorialGroups, TEXT("First"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Wood"), 2)), MakeLine(MakeCondition(EMissionConditionType::Broadcasting, TestChannelId)) });
	Fixture.AddGroup(Fixture.Catalog->TutorialGroups, TEXT("Skipped"), { MakeLine(MakeCondition(EMissionConditionType::Action, NAME_None, TEXT("Open"))) });
	Fixture.AddGroup(Fixture.Catalog->TutorialGroups, TEXT("Evening"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Wood")), true) })
		.StartConditions = { MakeCondition(EMissionConditionType::TimeReached, NAME_None, NAME_None, 1, 17.f) };
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Once"), { MakeLine(MakeCondition(EMissionConditionType::ClipSaved, TestChannelId)) })
		.StartConditions = { MakeCondition(EMissionConditionType::ChannelOpened, TestChannelId) };

	FMissionGroup Display = Fixture.Advance();
	TestTrue(TEXT("첫 묶음"), Display.Id == TEXT("First") && Display.Lines.Num() == 2 && Display.Lines[0].Count == 0 && Display.Lines[0].Required == 2);

	Fixture.State().ActionCounts.Add(TEXT("Wood"), 1);
	Fixture.State().BroadcastState = EBroadcastState::Live;
	Display = Fixture.Advance();
	TestTrue(TEXT("순서와 관계없이 체크"), Display.Lines[0].Count == 1 && !Display.Lines[0].IsDone() && Display.Lines[1].IsDone());

	Fixture.State().BroadcastState = EBroadcastState::Offline;
	Display = Fixture.Advance();
	TestTrue(TEXT("끝난 줄은 되돌아가지 않음"), Display.Lines[1].IsDone());

	//다음 묶음의 일을 미리 해 둠
	Fixture.Progress->RecordAction(TEXT("Open"));
	Fixture.State().ActionCounts.Add(TEXT("Wood"), 5);
	Display = Fixture.Advance();
	TestTrue(TEXT("마지막 완료를 한 번 보여 줌"), Display.Id == TEXT("First") && Display.Lines[0].IsDone() && Display.Lines[0].Count == 2);

	Display = Fixture.Advance();
	TestTrue(TEXT("해 둔 묶음은 건너뛰고 시각을 기다림"), Display.Id.IsNone() && Fixture.Missions().CompletedGroups.Contains(TEXT("Skipped")) && Fixture.Missions().bTutorial);

	Fixture.TotalMinutes = 17 * 60;
	Display = Fixture.Advance();
	TestTrue(TEXT("시각이 되면 뜨고 그전에 한 것은 세지 않음"), Display.Id == TEXT("Evening") && Display.Lines[0].Count == 0);

	Fixture.State().ActionCounts.Add(TEXT("Wood"), 6);
	Fixture.Advance();
	Display = Fixture.Advance();
	TestTrue(TEXT("튜토리얼이 끝난 뒤 1회성 묶음"), !Fixture.Missions().bTutorial && Display.Id == TEXT("Once"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionOnceTest, "Streaming24.Mission.Once", MissionTestFlags)

bool FMissionOnceTest::RunTest(const FString& Parameters)
{
	FMissionFixture Fixture;
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Relight"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Wood"), 2), true), MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Ignite")), true) })
		.StartConditions = { MakeCondition(EMissionConditionType::Raining) };

	TestTrue(TEXT("조건 전에는 없음"), Fixture.Advance().Id.IsNone());
	Fixture.Weather = EStreamWeather::Rain;
	TestTrue(TEXT("조건이 맞으면 뜸"), Fixture.Advance().Id == TEXT("Relight"));

	Fixture.Weather = EStreamWeather::Clear;
	TestTrue(TEXT("손대기 전에 까닭이 없어지면 거둠"), Fixture.Advance().Id.IsNone() && !Fixture.Missions().CompletedGroups.Contains(TEXT("Relight")));

	Fixture.Weather = EStreamWeather::Rain;
	Fixture.Advance();
	Fixture.State().ActionCounts.Add(TEXT("Ignite"), 1);
	Fixture.Advance();
	Fixture.Weather = EStreamWeather::Clear;
	TestTrue(TEXT("한 줄이라도 하면 유지"), Fixture.Advance().Id == TEXT("Relight"));

	Fixture.State().ActionCounts.Add(TEXT("Wood"), 2);
	Fixture.Advance();
	Fixture.Weather = EStreamWeather::Rain;
	TestTrue(TEXT("다시 뜨지 않음"), Fixture.Advance().Id.IsNone() && Fixture.Missions().CompletedGroups.Contains(TEXT("Relight")));

	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("AfterRain"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Ignite"), 5)) })
		.StartConditions = { MakeCondition(EMissionConditionType::NotRaining) };
	Fixture.Weather = EStreamWeather::Clear;
	Fixture.RainStrength = 0.4f;
	TestTrue(TEXT("예보가 바뀌어도 비가 잦아드는 동안은 기다림"), Fixture.Advance().Id.IsNone());
	Fixture.RainStrength = 0.f;
	TestTrue(TEXT("비가 다 그치면 뜸"), Fixture.Advance().Id == TEXT("AfterRain"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionClosedChannelTest, "Streaming24.Mission.ClosedChannel", MissionTestFlags)

bool FMissionClosedChannelTest::RunTest(const FString& Parameters)
{
	FMissionFixture Fixture;
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Flip"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Take")), true), MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Place")), true) });
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("NoEquipment"), { MakeLine(MakeCondition(EMissionConditionType::Broadcasting, TEXT("Missing"))) });
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Show"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Clean")), true), MakeLine(MakeCondition(EMissionConditionType::Broadcasting, TestChannelId)) });
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Other"), { MakeLine(MakeCondition(EMissionConditionType::Action, NAME_None, TEXT("Buy"))) });

	Fixture.Advance();
	Fixture.State().ActionCounts.Add(TEXT("Take"), 1);
	TestTrue(TEXT("하던 묶음"), Fixture.Advance().Id == TEXT("Flip"));

	Fixture.Progress->CloseChannel(TestChannelId);
	TestTrue(TEXT("장비로 하는 일은 폐쇄해도 이어짐"), Fixture.Advance().Id == TEXT("Flip"));
	Fixture.Progress->FindOpenOrClosedChannel(TestChannelId)->ActionCounts.Add(TEXT("Place"), 1);
	Fixture.Advance();
	TestTrue(TEXT("방송해야 하는 묶음은 개설하기 전에 띄우지 않음"), Fixture.Advance().Id == TEXT("Other") && Fixture.Missions().CompletedGroups.Contains(TEXT("Flip")));

	TestTrue(TEXT("개설"), Fixture.Progress->OpenChannel(*Fixture.Channel));
	TestTrue(TEXT("개설하면 뜸"), Fixture.Advance().Id == TEXT("Show"));
	Fixture.State().ActionCounts.Add(TEXT("Clean"), 1);
	TestTrue(TEXT("하던 방송 묶음"), Fixture.Advance().Id == TEXT("Show"));

	Fixture.Progress->CloseChannel(TestChannelId);
	TestTrue(TEXT("방송할 채널이 폐쇄되면 하던 중이라도 거두고 다른 묶음을 띄움"), Fixture.Advance().Id == TEXT("Other"));
	TestFalse(TEXT("거둔 묶음은 끝난 것이 아님"), Fixture.Missions().CompletedGroups.Contains(TEXT("Show")));

	TestTrue(TEXT("다시 열기"), Fixture.Progress->OpenChannel(*Fixture.Channel));
	const FMissionGroup Display = Fixture.Advance();
	TestTrue(TEXT("다시 열면 처음부터 다시 뜸"), Display.Id == TEXT("Show") && Display.Lines[0].Count == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionPriorityTest, "Streaming24.Mission.Priority", MissionTestFlags)

bool FMissionPriorityTest::RunTest(const FString& Parameters)
{
	FMissionFixture Fixture;
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Urgent"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Fix")), true) })
		.StartConditions = { MakeCondition(EMissionConditionType::Raining) };
	Fixture.AddGroup(Fixture.Catalog->OnceGroups, TEXT("Waiting"), { MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Wood"))), MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Swap")), true), MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Place")), true) })
		.StartConditions = { MakeCondition(EMissionConditionType::ChannelOpened, TestChannelId) };

	Fixture.State().ActionCounts.Add(TEXT("Wood"), 1);
	FMissionGroup Display = Fixture.Advance();
	TestTrue(TEXT("상태를 보는 줄은 바로 체크"), Display.Id == TEXT("Waiting") && Display.Lines[0].IsDone());

	Fixture.Weather = EStreamWeather::Rain;
	TestTrue(TEXT("손대지 않은 묶음은 앞선 묶음에 비켜 줌"), Fixture.Advance().Id == TEXT("Urgent") && !Fixture.Missions().CompletedGroups.Contains(TEXT("Waiting")));

	Fixture.Weather = EStreamWeather::Clear;
	TestTrue(TEXT("앞선 묶음의 까닭이 없어지면 돌아옴"), Fixture.Advance().Id == TEXT("Waiting"));

	Fixture.State().ActionCounts.Add(TEXT("Swap"), 1);
	Fixture.Advance();
	Fixture.Weather = EStreamWeather::Rain;
	TestTrue(TEXT("하던 묶음은 비켜 주지 않음"), Fixture.Advance().Id == TEXT("Waiting"));

	Fixture.State().ActionCounts.Add(TEXT("Place"), 1);
	TestTrue(TEXT("마지막 완료를 보여 줌"), Fixture.Advance().Id == TEXT("Waiting"));
	TestTrue(TEXT("끝나면 앞선 묶음"), Fixture.Advance().Id == TEXT("Urgent") && Fixture.Missions().CompletedGroups.Contains(TEXT("Waiting")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMissionRainTest, "Streaming24.Mission.Rain", MissionTestFlags)

bool FMissionRainTest::RunTest(const FString& Parameters)
{
	FMissionFixture Fixture;
	Fixture.Missions().bTutorial = true;
	FMissionLineDefinition Ignite = MakeLine(MakeCondition(EMissionConditionType::Action, TestChannelId, TEXT("Ignite")));
	Ignite.bSchedulesRain = true;
	Fixture.AddGroup(Fixture.Catalog->TutorialGroups, TEXT("Relight"), { Ignite, MakeLine(MakeCondition(EMissionConditionType::Action, NAME_None, TEXT("Forecast"))) });
	Fixture.AddGroup(Fixture.Catalog->TutorialGroups, TEXT("Second"), { MakeLine(MakeCondition(EMissionConditionType::ClipSaved, TestChannelId)) })
		.AlternativeStarts = { MakeCondition(EMissionConditionType::ScriptedRainEnded), MakeCondition(EMissionConditionType::ChannelOpened, TEXT("Other")) };

	Fixture.Advance();
	TestFalse(TEXT("불을 붙이기 전"), MissionRules::WantsRain(*Fixture.Catalog, Fixture.Missions()));
	Fixture.State().ActionCounts.Add(TEXT("Ignite"), 1);
	Fixture.Advance();
	TestTrue(TEXT("불을 붙이면 예약"), MissionRules::WantsRain(*Fixture.Catalog, Fixture.Missions()));

	Fixture.Progress->RecordAction(TEXT("Forecast"));
	Fixture.Advance();
	TestTrue(TEXT("다른 조건이 없으면 기다림"), Fixture.Advance().Id.IsNone());
	TestTrue(TEXT("묶음이 끝난 뒤에도 유지"), MissionRules::WantsRain(*Fixture.Catalog, Fixture.Missions()));

	Fixture.Missions().RainEndMinutes = 300;
	Fixture.TotalMinutes = 299;
	TestTrue(TEXT("비가 그치기 전"), Fixture.Advance().Id.IsNone());
	Fixture.TotalMinutes = 300;
	TestTrue(TEXT("비가 그치면 진행"), Fixture.Advance().Id == TEXT("Second"));
	return true;
}

#endif
