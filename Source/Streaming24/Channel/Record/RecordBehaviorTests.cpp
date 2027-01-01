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
	//처음 연 채널의 빈 플래터는 FRecordOpenTest에서 확인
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
			//판을 올려 둔 채로 시작
			State.LoadedMaterialId = Ambient->MaterialId;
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
	Fixture.Behavior->PlaceJacket(State, 0, TEXT("Jazz"));
	TestEqual(TEXT("재킷만 바꾸면 틀던 판은 그대로"), State.LoadedMaterialId, FName(TEXT("Ambient")));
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

	//새로 개설: 목록 앞에 사야 하는 판이 있어도 처음부터 가진 판만 받음
	Fixture.Ambient->InitialStock = 0;
	Fixture.Jazz->InitialStock = 1;
	FChannelState Opened;
	Fixture.Definition->PrepareState(Opened);
	TestTrue(TEXT("처음부터 가진 판은 책장에 있음"), Opened.LoadedMaterialId.IsNone() && Opened.MaterialStock.FindRef(TEXT("Jazz")) == 1);
	TestEqual(TEXT("목록 첫 판을 거저 받지 않음"), Opened.MaterialStock.FindRef(TEXT("Ambient")), 0);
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
	Fixture.Modifiers.SideChangeSeconds = 9.f;
	Fixture.AddTrack(*Fixture.Ambient, false, 50.f);
	Fixture.AddTrack(*Fixture.Ambient, false, 60.f);
	Fixture.AddTrack(*Fixture.Ambient, true, 20.f);
	Fixture.Modifiers.DrainTimeMultiplier = 2.f;

	FRecordDeckState Front;
	FRecordDeckState Back;
	Back.bBackSide = true;
	FRecordDeckState Flipped = Back;
	Flipped.ExtraLeadSeconds = 9.f;

	//게임 1시간이 현실 60초면 현실 1초가 게임 1분
	TestEqual(TEXT("앞면 길이는 곡 길이의 합"), Fixture.Behavior->GetSideMinutes(Fixture.MakeContext(), *Fixture.Ambient, Front), 120.f, 0.01f);
	TestEqual(TEXT("뒷면 길이"), Fixture.Behavior->GetSideMinutes(Fixture.MakeContext(), *Fixture.Ambient, Back), 30.f, 0.01f);
	TestEqual(TEXT("첫 곡 전에는 음수"), Fixture.Behavior->GetMusicSeconds(*Fixture.Ambient, Front, 1.f), -8.f, 0.01f);
	TestEqual(TEXT("면의 끝은 마지막 곡이 끝난 뒤"), Fixture.Behavior->GetMusicSeconds(*Fixture.Ambient, Front, 0.f), 112.f, 0.01f);
	TestEqual(TEXT("기계가 뒤집은 면은 뒤집는 시간만큼 김"), Fixture.Behavior->GetSideMinutes(Fixture.MakeContext(), *Fixture.Ambient, Flipped), 39.f, 0.01f);
	TestEqual(TEXT("첫 곡도 그만큼 늦음"), Fixture.Behavior->GetMusicSeconds(*Fixture.Ambient, Flipped, 1.f), -17.f, 0.01f);
	TestEqual(TEXT("곡이 끝난 뒤의 여유는 같음"), Fixture.Behavior->GetMusicSeconds(*Fixture.Ambient, Flipped, 0.f), 22.f, 0.01f);

	const FRecordFixture Silent;
	TestEqual(TEXT("음악이 없는 면은 기계가 뒤집어도 길이가 같음"), Silent.Behavior->GetSideMinutes(Silent.MakeContext(), *Silent.Ambient, Flipped), Silent.Behavior->GetSideMinutes(Silent.MakeContext(), *Silent.Ambient, Back), 0.01f);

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
	Fixture.Advance(38);
	TestTrue(TEXT("반대 면도 끝나기 직전까지 재생"), Fixture.State.Gauges[0] > 0.f);
	Fixture.Advance(1);
	TestEqual(TEXT("양면이 끝나면 멈춤"), Fixture.State.Gauges[0], 0.f);
	Fixture.Advance(10);
	TestTrue(TEXT("다시 뒤집지 않음"), Fixture.State.Record.bBackSide && Fixture.State.Gauges[0] == 0.f);

	//뒷면을 위로 올리면 앞면으로 뒤집음
	Fixture.Behavior->UseMaterial(Fixture.MakeContext(), Fixture.State, *Fixture.Ambient);
	Fixture.State.Record.bBackSide = true;
	TestEqual(TEXT("직접 올린 뒷면은 뒤집는 시간이 없음"), Fixture.Behavior->GetSideMinutes(Fixture.MakeContext(), *Fixture.Ambient, Fixture.State.Record), 30.f, 0.01f);
	Fixture.Advance(30);
	TestTrue(TEXT("뒷면 다음은 앞면"), !Fixture.State.Record.bBackSide && Fixture.State.Record.bAutoFlipped && Fixture.State.Gauges[0] == 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordSlotTest, "Streaming24.Record.Slots", TestFlags)

bool FRecordSlotTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	Fixture.DisableSkip();
	Fixture.Behavior->LeadInSeconds = 8.f;
	Fixture.Behavior->TailSeconds = 2.f;
	Fixture.Modifiers.bAutoFlip = true;
	Fixture.Modifiers.SideChangeSeconds = 4.f;
	Fixture.Modifiers.RecordSlots = 3;

	URecordDefinition* CityPop = NewObject<URecordDefinition>();
	CityPop->MaterialId = TEXT("CityPop");
	CityPop->RefillAmount = 1.f;
	Fixture.Definition->Materials.Add(CityPop);

	//모든 면의 곡이 20초이므로 직접 올린 면은 30분, 기계가 올리거나 뒤집은 면은 34분
	for (URecordDefinition* Record : { Fixture.Ambient, Fixture.Jazz, CityPop })
	{
		Fixture.AddTrack(*Record, false, 20.f);
		Fixture.AddTrack(*Record, true, 20.f);
	}

	const URecordBehavior& Behavior = *Fixture.Behavior;
	FChannelState& State = Fixture.State;
	const FRecordDeckState& Deck = State.Record;

	const auto Insert = [&Fixture, &Behavior, &State](const URecordDefinition& Record, int32 AimedSlot)
	{
		Behavior.PlaceJacket(State, Behavior.FindJacketTarget(Fixture.MakeContext(), State, AimedSlot), Record.MaterialId);
		return Behavior.UseMaterial(Fixture.MakeContext(), State, Record);
	};

	//처음 올려 둔 판은 첫 자리에 있음
	TestTrue(TEXT("첫 자리의 판과 재킷"), Deck.Slots.Num() == 1 && Deck.Slots[0].DiscId == TEXT("Ambient") && Deck.Slots[0].JacketId == TEXT("Ambient"));

	Fixture.Advance(10);
	const float Gauge = State.Gauges[0];
	TestTrue(TEXT("트는 동안 다음 판 넣기"), Insert(*Fixture.Jazz, 0));
	Behavior.SetBackSide(State, TEXT("Jazz"), true);
	TestTrue(TEXT("빈자리부터 채움"), Deck.Slots.Num() == 2 && Deck.Slots[1].DiscId == TEXT("Jazz") && Deck.Slots[1].JacketId == TEXT("Jazz"));
	TestTrue(TEXT("틀던 판은 그대로"), State.LoadedMaterialId == TEXT("Ambient") && State.Gauges[0] == Gauge && !Deck.bBackSide);
	TestTrue(TEXT("세 번째 판 넣기"), Insert(*CityPop, 0) && Deck.Slots.Num() == 3);

	//판마다 양면을 틀고 다음 자리로 넘어감
	Fixture.Advance(20);
	TestTrue(TEXT("앞면 다음은 뒷면"), State.LoadedMaterialId == TEXT("Ambient") && Deck.bBackSide && Deck.ExtraLeadSeconds == 4.f);
	Fixture.Advance(33);
	TestEqual(TEXT("끝나기 직전까지 같은 판"), State.LoadedMaterialId, FName(TEXT("Ambient")));
	Fixture.Advance(1);
	TestTrue(TEXT("다음 자리의 판을 넣어 둔 면부터"), State.LoadedMaterialId == TEXT("Jazz") && Deck.PlaySlot == 1 && Deck.bBackSide && !Deck.bAutoFlipped && State.Gauges[0] == 1.f);
	TestTrue(TEXT("앞 판은 다 튼 판"), Deck.Slots[0].bPlayed && Deck.Slots[0].bBackSide);
	TestFalse(TEXT("판이 넘어가도 방송 사고가 아님"), Behavior.IsMainOff(Fixture.MakeContext(), State));

	//다 튼 판을 다시 넣으면 뒤의 판까지 튼 다음에 돌아옴
	TestTrue(TEXT("다 튼 판 꺼내기"), Behavior.TakeOffRecord(Fixture.MakeContext(), State, 0));
	TestEqual(TEXT("꺼내도 틀던 판은 그대로"), State.LoadedMaterialId, FName(TEXT("Jazz")));
	TestFalse(TEXT("꺼낸 자리는 비어 있음"), Behavior.TakeOffRecord(Fixture.MakeContext(), State, 0));
	TestTrue(TEXT("다시 넣기"), Insert(*Fixture.Ambient, 0) && !Deck.Slots[0].bPlayed);
	Fixture.Advance(68);
	TestEqual(TEXT("세 번째 판"), State.LoadedMaterialId, FName(TEXT("CityPop")));
	Fixture.Advance(68);
	TestEqual(TEXT("다시 넣은 첫 자리"), State.LoadedMaterialId, FName(TEXT("Ambient")));
	Fixture.Advance(68);
	TestTrue(TEXT("모두 틀면 멈춤"), State.Gauges[0] == 0.f && Behavior.IsMainOff(Fixture.MakeContext(), State));
	Fixture.Advance(10);
	TestEqual(TEXT("멈춘 뒤에는 넘어가지 않음"), State.LoadedMaterialId, FName(TEXT("Ambient")));

	//멈춘 뒤 다른 자리에 넣으면 바로 틂
	Behavior.TakeOffRecord(Fixture.MakeContext(), State, 2);
	TestTrue(TEXT("멈춘 기계는 넣은 판부터 바로 틂"), Insert(*CityPop, 0) && Deck.PlaySlot == 2 && State.Gauges[0] == 1.f && Deck.ExtraLeadSeconds == 0.f);

	//트는 판을 꺼내면 기다리던 판으로 넘어감
	Behavior.TakeOffRecord(Fixture.MakeContext(), State, 1);
	Insert(*Fixture.Jazz, 0);
	TestTrue(TEXT("트는 판 꺼내기"), Behavior.TakeOffRecord(Fixture.MakeContext(), State, 2));
	TestTrue(TEXT("기다리던 판으로 넘어감"), State.LoadedMaterialId == TEXT("Jazz") && !Deck.bEmpty && State.Gauges[0] == 1.f);
	TestTrue(TEXT("기다리는 판이 없으면 빔"), Behavior.TakeOffRecord(Fixture.MakeContext(), State, 1) && Deck.bEmpty && State.LoadedMaterialId.IsNone());

	//꽉 찬 받침대에서는 바라보는 자리의 재킷과 바꾸고, 판에 씌운 재킷은 자리를 비움
	TestEqual(TEXT("빈자리가 없으면 바라보는 자리"), Behavior.FindJacketTarget(Fixture.MakeContext(), State, 2), 2);
	Behavior.TakeJacket(State, TEXT("Jazz"));
	TestTrue(TEXT("씌운 재킷은 받침대에서 빠짐"), Deck.Slots[1].JacketId.IsNone());
	TestEqual(TEXT("비운 자리부터 채움"), Behavior.FindJacketTarget(Fixture.MakeContext(), State, 2), 1);
	Behavior.PlaceJacket(State, 1, TEXT("Ambient"));
	TestTrue(TEXT("이미 세운 재킷은 또 세우지 않음"), Deck.Slots[1].JacketId.IsNone());

	//그 자리에 다른 판이 있으면 그 판의 재킷을 다시 세우고, 없으면 비움
	FRecordFixture Single;
	Single.Behavior->PlaceJacket(Single.State, 0, TEXT("Jazz"));
	Single.Behavior->TakeJacket(Single.State, TEXT("Jazz"));
	TestEqual(TEXT("틀던 판의 재킷 복구"), Single.State.Record.Slots[0].JacketId, FName(TEXT("Ambient")));
	Single.Behavior->TakeOffRecord(Single.MakeContext(), Single.State, 0);
	TestFalse(TEXT("재킷을 세우지 않은 판은 올릴 수 없음"), Single.Behavior->UseMaterial(Single.MakeContext(), Single.State, *Single.Jazz));
	Single.Behavior->TakeJacket(Single.State, TEXT("Ambient"));
	TestTrue(TEXT("한 자리 받침대도 씌우면 빔"), Single.State.Record.Slots[0].JacketId.IsNone());
	TestFalse(TEXT("재킷을 씌운 판은 올릴 수 없음"), Single.Behavior->UseMaterial(Single.MakeContext(), Single.State, *Single.Ambient));
	Single.Behavior->PlaceJacket(Single.State, 0, TEXT("Ambient"));
	TestTrue(TEXT("다시 세우면 올릴 수 있음"), Single.Behavior->UseMaterial(Single.MakeContext(), Single.State, *Single.Ambient));

	//밖에 나온 판은 기계의 자리 수까지
	FRecordFixture Limit;
	TestFalse(TEXT("한 자리 기계에 판이 있으면 더 꺼낼 수 없음"), URecordBehavior::CanTakeOutRecord(Limit.MakeContext(), Limit.State, 0));
	Limit.Behavior->TakeOffRecord(Limit.MakeContext(), Limit.State, 0);
	TestFalse(TEXT("손에 든 판도 밖에 나온 판"), URecordBehavior::CanTakeOutRecord(Limit.MakeContext(), Limit.State, 1));
	TestTrue(TEXT("모두 꽂으면 꺼낼 수 있음"), URecordBehavior::CanTakeOutRecord(Limit.MakeContext(), Limit.State, 0));
	Limit.Modifiers.RecordSlots = 3;
	Limit.Behavior->PlaceJacket(Limit.State, 0, TEXT("Ambient"));
	Limit.Behavior->UseMaterial(Limit.MakeContext(), Limit.State, *Limit.Ambient);
	TestTrue(TEXT("세 자리 기계는 세 번째 판까지"), URecordBehavior::CanTakeOutRecord(Limit.MakeContext(), Limit.State, 1));
	TestFalse(TEXT("세 장이 나와 있으면 더 꺼낼 수 없음"), URecordBehavior::CanTakeOutRecord(Limit.MakeContext(), Limit.State, 2));

	//자리를 기록하지 않던 저장
	FChannelState Old = Single.State;
	Old.Record = FRecordDeckState();
	Old.Record.bBackSide = true;
	Old.LoadedMaterialId = TEXT("Jazz");
	Old.Gauges[0] = 0.4f;
	Single.Definition->PrepareState(Old);
	TestTrue(TEXT("옛 저장은 올린 판으로 첫 자리를 채움"), Old.Record.Slots.Num() == 1 && Old.Record.Slots[0].DiscId == TEXT("Jazz") && Old.Record.Slots[0].JacketId == TEXT("Jazz") && !Old.Record.Slots[0].bPlayed);
	TestTrue(TEXT("재생 위치와 면은 그대로"), Old.Gauges[0] == 0.4f && Old.Record.bBackSide && Old.LoadedMaterialId == TEXT("Jazz"));

	//분마다 정리해도 트는 중인 상태는 그대로
	const auto Describe = [](const FChannelState& Target)
	{
		FString Text = FString::Printf(TEXT("%s %d %d %d %.3f"), *Target.LoadedMaterialId.ToString(), Target.Record.PlaySlot, Target.Record.bEmpty, Target.Record.bBackSide, Target.Gauges[0]);

		for (const FRecordSlot& Slot : Target.Record.Slots)
		{
			Text += FString::Printf(TEXT(" | %s %s %d %d"), *Slot.JacketId.ToString(), *Slot.DiscId.ToString(), Slot.bBackSide, Slot.bPlayed);
		}

		return Text;
	};

	const auto MakeSaved = [](std::initializer_list<const TCHAR*> Names, int32 PlaySlot)
	{
		FChannelState Saved;
		Saved.Gauges = { 0.4f };
		Saved.Record.PlaySlot = PlaySlot;

		for (const TCHAR* Name : Names)
		{
			FRecordSlot& Slot = Saved.Record.Slots.AddDefaulted_GetRef();
			Slot.JacketId = Name;
			Slot.DiscId = Name;
		}

		Saved.LoadedMaterialId = Saved.Record.Slots[PlaySlot].DiscId;
		return Saved;
	};

	FChannelState Playing = MakeSaved({ TEXT("Ambient"), TEXT("Jazz"), TEXT("CityPop") }, 1);
	Playing.Record.Slots[0].bPlayed = true;
	Playing.Record.bBackSide = true;
	const FString Before = Describe(Playing);
	Fixture.Definition->PrepareState(Playing);
	TestEqual(TEXT("트는 중에 정리해도 그대로"), Describe(Playing), Before);

	//없어진 장르가 섞인 저장
	FChannelState LostWaiting = MakeSaved({ TEXT("Jazz"), TEXT("Lost"), TEXT("CityPop") }, 0);
	Fixture.Definition->PrepareState(LostWaiting);
	TestTrue(TEXT("기다리던 장르가 없어지면 그 자리만 빔"), LostWaiting.LoadedMaterialId == TEXT("Jazz") && LostWaiting.Record.Slots[1].DiscId.IsNone() && LostWaiting.Record.Slots[1].JacketId.IsNone() && LostWaiting.Record.Slots[2].DiscId == TEXT("CityPop"));

	FChannelState LostPlaying = MakeSaved({ TEXT("Lost"), TEXT("Jazz"), TEXT("Ambient") }, 0);
	LostPlaying.Record.Slots[2].DiscId = NAME_None;
	Fixture.Definition->PrepareState(LostPlaying);
	TestTrue(TEXT("틀던 장르가 없어지면 첫 장르로 대신함"), LostPlaying.LoadedMaterialId == TEXT("Ambient") && LostPlaying.Record.PlaySlot == 0 && LostPlaying.Record.Slots[0].DiscId == TEXT("Ambient") && LostPlaying.Record.Slots[0].JacketId == TEXT("Ambient"));
	TestTrue(TEXT("같은 재킷이 두 자리에 서지 않음"), LostPlaying.Record.Slots[2].JacketId.IsNone());

	//판을 꺼내 두거나 재킷만 바꿔 세우고 저장한 뒤 불러옴
	FChannelState Loaded = MakeSaved({ TEXT("Ambient"), TEXT("Jazz") }, 0);
	Loaded.Record.Slots[0].JacketId = TEXT("CityPop");
	Loaded.Record.Slots[1].DiscId = NAME_None;
	Fixture.Definition->PrepareState(Loaded);
	Behavior.ReturnAllJackets(Loaded);
	TestTrue(TEXT("불러오면 재킷을 넣어 둔 판에 맞춤"), Loaded.Record.Slots[0].JacketId == TEXT("Ambient") && Loaded.Record.Slots[1].JacketId.IsNone());

	//여러 기계를 사도 가장 많은 자리와 가장 짧은 시간을 씀
	FChannelModifiers Combined;
	FChannelModifiers Flipper;
	Flipper.SideChangeSeconds = 9.f;
	Combined.Combine(Flipper);
	Combined.Combine(Fixture.Modifiers);
	TestTrue(TEXT("기계 보정 합치기"), Combined.RecordSlots == 3 && Combined.SideChangeSeconds == 4.f);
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

	TestTrue(TEXT("판 집기"), Fixture.Behavior->TakeOffRecord(Fixture.MakeContext(), State, 0));
	TestFalse(TEXT("빈 기계에서는 집을 수 없음"), Fixture.Behavior->TakeOffRecord(Fixture.MakeContext(), State, 0));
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
	Fixture.Behavior->TakeOffRecord(Fixture.MakeContext(), State, 0);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordOpenTest, "Streaming24.Record.Open", TestFlags)

bool FRecordOpenTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	const URecordBehavior& Behavior = *Fixture.Behavior;
	FChannelState& State = Fixture.State;
	State = FChannelState();
	Fixture.Definition->PrepareState(State);
	const FChannelContext Context = Fixture.MakeContext();

	TestTrue(TEXT("빈 플래터로 시작"), State.Record.bEmpty && State.LoadedMaterialId.IsNone());
	TestEqual(TEXT("첫 장르는 가지고 있음"), State.MaterialStock.FindRef(TEXT("Ambient")), 1);
	TestEqual(TEXT("다른 장르는 없음"), State.MaterialStock.FindRef(TEXT("Jazz")), 0);
	TestTrue(TEXT("판이 없으면 방송 사고"), Behavior.IsMainOff(Context, State));
	TestEqual(TEXT("넣은 판 없음"), Behavior.GetStatusCount(Context, State, RecordStatus::LoadedRecords), 0);
	TestEqual(TEXT("가진 판"), Behavior.GetStatusCount(Context, State, RecordStatus::OwnedRecords), 1);
	TestEqual(TEXT("끝난 판은 없음"), Behavior.GetStatusCount(Context, State, RecordStatus::Finished), 0);

	Fixture.Definition->PrepareState(State);
	TestTrue(TEXT("불러와도 그대로"), State.Record.bEmpty && State.MaterialStock.FindRef(TEXT("Ambient")) == 1);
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
