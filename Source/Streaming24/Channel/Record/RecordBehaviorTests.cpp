//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordBehavior.h"
#include "Channel/Record/RecordCleanMask.h"
#include "Clock/DayPhase.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"
#include "Sound/SoundWave.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordBehaviorTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordBehaviorTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	//에셋 수치 조정에 영향받지 않도록 테스트 전용 값 사용
	struct FRecordFixture
	{
		UChannelDefinition* Definition = NewObject<UChannelDefinition>();
		URecordBehavior* Behavior = NewObject<URecordBehavior>();
		URecordDefinition* Ambient = NewObject<URecordDefinition>();
		URecordDefinition* Jazz = NewObject<URecordDefinition>();
		FDayPhaseWeights PhaseWeights;
		EStreamWeather Weather = EStreamWeather::Clear;
		FChannelState State;
		FChannelModifiers Modifiers;
		int32 TotalMinutes = 0;
		int32 Seed = 1234;
		int32 SleepStartMinutes = INDEX_NONE;

		FRecordFixture()
		{
			Ambient->MaterialId = TEXT("Ambient");
			Ambient->RefillAmount = 1.f;
			Ambient->PhaseMultipliers.Morning = 1.5f;
			Jazz->MaterialId = TEXT("Jazz");
			Jazz->RefillAmount = 1.f;
			Jazz->PhaseMultipliers.Night = 1.4f;
			Jazz->WeatherMultipliers.Rain = 1.25f;
			Definition->Gauges.SetNum(1);
			Definition->Behavior = Behavior;
			Definition->Materials = { Ambient, Jazz };
			Definition->PrepareState(State);
		}

		FChannelContext MakeContext() const
		{
			FChannelContext Context{ *Definition, PhaseWeights, Weather };
			Context.Modifiers = Modifiers;
			Context.TotalMinutes = TotalMinutes;
			Context.Seed = Seed;
			Context.SleepStartMinutes = SleepStartMinutes;
			return Context;
		}

		//실제 시계처럼 시각을 먼저 올리고 규칙을 진행
		void Advance(int32 Minutes)
		{
			for (int32 Minute = 0; Minute < Minutes; ++Minute)
			{
				++TotalMinutes;
				Behavior->AdvanceMinute(MakeContext(), State);
			}
		}

		//튀지 않는 판
		void DisableSkip() { Modifiers.SkipChanceMultiplier = 0.f; }

		void AddTrack(URecordDefinition& Record, bool bBackSide, float Seconds) const
		{
			USoundWave* Track = NewObject<USoundWave>();
			Track->Duration = Seconds;
			(bBackSide ? Record.BackTracks : Record.FrontTracks).Add(Track);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordSwapTest, "Streaming24.Record.Swap", TestFlags)

bool FRecordSwapTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	FChannelState& State = Fixture.State;

	TestEqual(TEXT("처음 올려 둔 장르도 기록"), State.LoadedMaterialId, FName(TEXT("Ambient")));

	Fixture.Definition->Materials = { Fixture.Jazz, Fixture.Ambient };
	Fixture.Definition->PrepareState(State);
	TestEqual(TEXT("목록 순서가 바뀌어도 튼 장르 유지"), State.LoadedMaterialId, FName(TEXT("Ambient")));
	Fixture.Definition->Materials = { Fixture.Ambient, Fixture.Jazz };

	TestTrue(TEXT("가득 찬 같은 장르도 다시 올림"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Ambient));
	TestEqual(TEXT("다시 올려도 같은 장르"), State.LoadedMaterialId, FName(TEXT("Ambient")));

	State.Gauges[0] = 0.6f;
	TestFalse(TEXT("재킷을 세우지 않은 판은 올릴 수 없음"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("거절하면 재생 시간도 그대로"), State.Gauges[0], 0.6f);
	State.Record.JacketId = TEXT("Jazz");
	TestTrue(TEXT("남았어도 다른 장르로 교체"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("새 판은 처음부터"), State.Gauges[0], 1.f);
	TestEqual(TEXT("튼 장르 기록"), State.LoadedMaterialId, FName(TEXT("Jazz")));

	State.Gauges[0] = 0.9f;
	TestTrue(TEXT("많이 남은 같은 장르도 다시 올림"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("많이 남았어도 처음부터"), State.Gauges[0], 1.f);

	State.Gauges[0] = 0.f;
	TestTrue(TEXT("다 튼 같은 장르는 다시 올림"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("다시 처음부터"), State.Gauges[0], 1.f);

	TestEqual(TEXT("올려 둔 판은 가진 판"), State.MaterialStock.FindRef(TEXT("Ambient")), 1);
	TestEqual(TEXT("사지 않은 판은 없음"), State.MaterialStock.FindRef(TEXT("Jazz")), 0);

	//소모품이던 때의 저장: 여러 장 남은 판은 1장으로, 처음부터 가진 판은 다 썼어도 다시 가짐
	FChannelState Old = State;
	Fixture.Ambient->InitialStock = 1;
	Old.LoadedMaterialId = TEXT("Jazz");
	Old.MaterialStock.Add(TEXT("Ambient"), 0);
	Old.MaterialStock.Add(TEXT("Jazz"), 5);
	Fixture.Definition->PrepareState(Old);
	TestEqual(TEXT("처음부터 가진 판 복구"), Old.MaterialStock.FindRef(TEXT("Ambient")), 1);
	TestEqual(TEXT("여러 장은 1장으로"), Old.MaterialStock.FindRef(TEXT("Jazz")), 1);

	State.LoadedMaterialId = TEXT("Removed");
	TestTrue(TEXT("없어진 장르는 첫 장르로 봄"), URecordBehavior::FindLoadedRecord(*Fixture.Definition, State) == Fixture.Ambient);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordMultiplierTest, "Streaming24.Record.Multiplier", TestFlags)

bool FRecordMultiplierTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	Fixture.State.LoadedMaterialId = TEXT("Jazz");
	Fixture.PhaseWeights[EDayPhase::Night] = 1.f;
	TestEqual(TEXT("잘 맞는 구간"), Fixture.Behavior->GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), 1.4f, 0.001f);

	Fixture.Weather = EStreamWeather::Rain;
	TestEqual(TEXT("구간과 기후가 모두 맞음"), Fixture.Behavior->GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), 1.75f, 0.001f);

	Fixture.State.LoadedMaterialId = TEXT("Ambient");
	TestEqual(TEXT("맞지 않는 장르"), Fixture.Behavior->GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), 1.f, 0.001f);

	TestTrue(TEXT("트는 중인 장르"), Fixture.Behavior->HasChoice(Fixture.MakeContext(), Fixture.State, TEXT("Ambient")));
	TestFalse(TEXT("틀지 않은 장르"), Fixture.Behavior->HasChoice(Fixture.MakeContext(), Fixture.State, TEXT("Jazz")));

	Fixture.State.Gauges[0] = 0.f;
	TestFalse(TEXT("멈춘 판은 트는 중이 아님"), Fixture.Behavior->HasChoice(Fixture.MakeContext(), Fixture.State, TEXT("Ambient")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordSideTest, "Streaming24.Record.Side", TestFlags)

bool FRecordSideTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	Fixture.DisableSkip();
	Fixture.Behavior->LeadInSeconds = 8.f;
	Fixture.Behavior->TailSeconds = 2.f;
	Fixture.AddTrack(*Fixture.Ambient, false, 50.f);
	Fixture.AddTrack(*Fixture.Ambient, false, 60.f);
	Fixture.AddTrack(*Fixture.Ambient, true, 20.f);
	Fixture.Modifiers.DrainTimeMultiplier = 2.f;

	//게임 1시간이 현실 60초면 현실 1초가 게임 1분
	TestEqual(TEXT("앞면 길이는 곡 길이의 합"), Fixture.Behavior->GetSideMinutes(Fixture.MakeContext(), *Fixture.Ambient, false), 120.f, 0.01f);
	TestEqual(TEXT("뒷면 길이"), Fixture.Behavior->GetSideMinutes(Fixture.MakeContext(), *Fixture.Ambient, true), 30.f, 0.01f);
	TestEqual(TEXT("첫 곡 전에는 음수"), Fixture.Behavior->GetMusicSeconds(*Fixture.Ambient, false, 1.f), -8.f, 0.01f);
	TestEqual(TEXT("면의 끝은 마지막 곡이 끝난 뒤"), Fixture.Behavior->GetMusicSeconds(*Fixture.Ambient, false, 0.f), 112.f, 0.01f);

	Fixture.Advance(119);
	TestTrue(TEXT("끝나기 직전에는 재생 중"), Fixture.State.Gauges[0] > 0.f);
	Fixture.Advance(1);
	TestEqual(TEXT("면이 끝나면 멈춤"), Fixture.State.Gauges[0], 0.f);
	TestTrue(TEXT("멈춘 판은 방송 사고"), Fixture.Behavior->IsMainOff(Fixture.MakeContext(), Fixture.State));
	Fixture.Advance(10);
	TestFalse(TEXT("직접 뒤집어야 함"), Fixture.State.Record.bBackSide);

	//자동 뒤집기는 양면을 한 번씩만 틂
	Fixture.Modifiers.bAutoFlip = true;
	Fixture.Behavior->UseMaterial(Fixture.MakeContext(), Fixture.State, *Fixture.Ambient);
	Fixture.Advance(120);
	TestTrue(TEXT("반대 면을 처음부터 재생"), Fixture.State.Record.bBackSide && Fixture.State.Gauges[0] == 1.f);
	Fixture.Advance(30);
	TestEqual(TEXT("양면이 끝나면 멈춤"), Fixture.State.Gauges[0], 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordTakeOffTest, "Streaming24.Record.TakeOff", TestFlags)

bool FRecordTakeOffTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	Fixture.DisableSkip();
	FChannelState& State = Fixture.State;
	Fixture.Advance(5);
	const float Gauge = State.Gauges[0];

	TestTrue(TEXT("판 집기"), Fixture.Behavior->TakeOffRecord(State));
	TestFalse(TEXT("빈 기계에서는 집을 수 없음"), Fixture.Behavior->TakeOffRecord(State));
	TestNull(TEXT("기계가 빔"), URecordBehavior::FindLoadedRecord(*Fixture.Definition, State));

	Fixture.Definition->PrepareState(State);
	TestTrue(TEXT("불러와도 빈 상태 유지"), State.LoadedMaterialId.IsNone() && State.Record.bEmpty);

	Fixture.Advance(Fixture.Behavior->EmptyGraceMinutes - 1);
	TestFalse(TEXT("유예 시간 동안은 사고가 아님"), Fixture.Behavior->IsMainOff(Fixture.MakeContext(), State));
	TestEqual(TEXT("집은 동안 재생 시간은 그대로"), State.Gauges[0], Gauge);
	Fixture.Advance(1);
	TestTrue(TEXT("유예가 지나면 사고"), Fixture.Behavior->IsMainOff(Fixture.MakeContext(), State));

	TestTrue(TEXT("다시 올리기"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Ambient));
	TestTrue(TEXT("처음부터 재생"), !State.Record.bEmpty && State.Gauges[0] == 1.f && !Fixture.Behavior->IsMainOff(Fixture.MakeContext(), State));

	State.Gauges[0] = 0.f;
	Fixture.Behavior->TakeOffRecord(State);
	TestTrue(TEXT("멈춘 판을 집어도 사고는 그대로"), Fixture.Behavior->IsMainOff(Fixture.MakeContext(), State));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordSkipTest, "Streaming24.Record.Skip", TestFlags)

bool FRecordSkipTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	const URecordBehavior& Behavior = *Fixture.Behavior;
	const float Clean = Behavior.GetSkipChance(Fixture.MakeContext(), 0.f);
	const float Dirty = Behavior.GetSkipChance(Fixture.MakeContext(), 1.f);
	TestEqual(TEXT("깨끗한 면의 확률"), Clean, 1.f / (Behavior.CleanSkipHours * GameTime::MinutesPerHour), 0.00001f);
	TestTrue(TEXT("더러울수록 자주 튐"), Dirty > Clean);

	//면이 끝나지 않게 되돌리며 오래 진행해 실제 빈도 확인
	const auto CountSkips = [&Fixture](float Dust, int32 Minutes)
	{
		int32 Count = 0;

		for (int32 Minute = 0; Minute < Minutes; ++Minute)
		{
			Fixture.State.Gauges[0] = 1.f;
			Fixture.State.Record.Dust.Add(TEXT("Ambient"), { Dust, Dust });
			Fixture.State.Record.NextSkipMinutes = 0;
			Fixture.Advance(1);

			if (Fixture.State.Record.bSkipping)
			{
				++Count;
				Fixture.Behavior->FixSkip(Fixture.MakeContext(), Fixture.State);
			}
		}

		return Count;
	};

	constexpr int32 TestMinutes = 60000;
	const int32 DirtyCount = CountSkips(1.f, TestMinutes);
	TestTrue(TEXT("빈도가 확률과 맞음"), FMath::Abs(DirtyCount - Dirty * TestMinutes) < Dirty * TestMinutes * 0.25f);

	//같은 시드와 시각이면 같은 결과
	Fixture.TotalMinutes = 0;
	TestEqual(TEXT("재현성"), CountSkips(1.f, TestMinutes), DirtyCount);

	//자기 전에 닦은 면은 튀지 않고, 닦지 않은 면은 튐
	const float DustPerHour = 1.f / Behavior.DustHours;
	const auto SleepSkips = [&Fixture, DustPerHour](float HoursSinceClean)
	{
		int32 Count = 0;

		for (int32 Night = 0; Night < 60; ++Night)
		{
			Fixture.SleepStartMinutes = Fixture.TotalMinutes;
			const float Dust = HoursSinceClean * DustPerHour;
			Fixture.State.Record.Dust.Add(TEXT("Ambient"), { Dust, Dust });
			Fixture.State.Record.NextSkipMinutes = 0;

			for (int32 Minute = 0; Minute < 480; ++Minute)
			{
				Fixture.State.Gauges[0] = 1.f;
				Fixture.Advance(1);
			}

			Count += Fixture.State.Record.bSkipping ? 1 : 0;
			Fixture.Behavior->FixSkip(Fixture.MakeContext(), Fixture.State);
		}

		Fixture.SleepStartMinutes = INDEX_NONE;
		return Count;
	};

	TestEqual(TEXT("자기 전에 닦은 면은 튀지 않음"), SleepSkips(Behavior.SleepCleanHours), 0);
	TestTrue(TEXT("닦지 않은 면은 자는 동안에도 튐"), SleepSkips(12.f) > 0);

	//먼지가 다 쌓인 면은 오래 자도 자기 전에 닦은 것으로 보지 않음
	Fixture.SleepStartMinutes = Fixture.TotalMinutes - FMath::RoundToInt32(Behavior.DustHours * GameTime::MinutesPerHour);
	TestFalse(TEXT("다 쌓인 면은 보호하지 않음"), Behavior.IsSafeWhileAsleep(Fixture.MakeContext(), 1.f));
	Fixture.SleepStartMinutes = INDEX_NONE;

	//튀는 판의 손해는 하한까지만
	Fixture.State.Gauges[0] = 1.f;
	Fixture.Behavior->FixSkip(Fixture.MakeContext(), Fixture.State);
	const float Normal = Behavior.GetViewerMultiplier(Fixture.MakeContext(), Fixture.State);
	TestTrue(TEXT("튐 시작"), Behavior.StartSkip(Fixture.MakeContext(), Fixture.State));
	TestFalse(TEXT("이미 튀는 중"), Behavior.StartSkip(Fixture.MakeContext(), Fixture.State));
	Fixture.State.Record.SkipMinutes = Behavior.SkipFallMinutes * 3;
	TestEqual(TEXT("하한"), Behavior.GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), Normal * Behavior.SkipViewerMultiplier, 0.001f);
	TestFalse(TEXT("튀어도 방송 사고는 아님"), Behavior.IsMainOff(Fixture.MakeContext(), Fixture.State));
	const float Gauge = Fixture.State.Gauges[0];
	Fixture.Advance(1);
	TestTrue(TEXT("튀는 동안에도 재생 시간은 줄어듦"), Fixture.State.Gauges[0] < Gauge);
	TestTrue(TEXT("바늘 옮기기"), Behavior.FixSkip(Fixture.MakeContext(), Fixture.State));
	TestEqual(TEXT("바로 다시 튀지 않음"), Fixture.State.Record.NextSkipMinutes, Fixture.TotalMinutes + Behavior.SkipGapMinutes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordDustTest, "Streaming24.Record.Dust", TestFlags)

bool FRecordDustTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	Fixture.DisableSkip();
	Fixture.Advance(FMath::RoundToInt32(Fixture.Behavior->DustHours * GameTime::MinutesPerHour / 2.f));
	const FRecordDust Dust = Fixture.State.Record.Dust.FindRef(TEXT("Ambient"));
	TestEqual(TEXT("앞면 먼지"), Dust.Front, 0.5f, 0.01f);
	TestEqual(TEXT("틀지 않은 뒷면도 쌓임"), Dust.Back, 0.5f, 0.01f);
	TestFalse(TEXT("없는 판은 쌓이지 않음"), Fixture.State.Record.Dust.Contains(TEXT("Jazz")));

	FRecordCleanMask Mask;
	Mask.Reset(15.f, 5.f);
	TestEqual(TEXT("라벨만 문지르면 닦이지 않음"), Mask.Wipe(FVector2D::ZeroVector, FVector2D::ZeroVector, 3.f), 0.f);
	TestTrue(TEXT("홈을 문지르면 닦임"), Mask.Wipe(FVector2D(-10., 0.), FVector2D(-10., 5.), 3.f) > 0.f);
	TestEqual(TEXT("닦은 자리는 다시 세지 않음"), Mask.Wipe(FVector2D(-10., 0.), FVector2D(-10., 5.), 3.f), 0.f);
	TestFalse(TEXT("일부만 닦음"), Mask.IsDone());

	for (double Y = -15.; Y <= 15.; Y += 3.)
	{
		Mask.Wipe(FVector2D(-15., Y), FVector2D(15., Y), 3.f);
	}

	TestTrue(TEXT("모두 닦음"), Mask.IsDone());
	return true;
}

#endif
