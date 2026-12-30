//Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Channel/Campfire/CampfireBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogCampfireBehaviorTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogCampfireBehaviorTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	struct FCampfireFixture
	{
		UChannelDefinition* Channel = NewObject<UChannelDefinition>();
		UCampfireBehavior* Fire = NewObject<UCampfireBehavior>();
		FChannelState State;

		explicit FCampfireFixture(float Fuel)
		{
			Channel->ChannelId = TEXT("Campfire");
			Channel->Gauges.SetNum(1);
			State.ChannelId = Channel->ChannelId;
			State.Gauges = { Fuel };
		}

		FChannelContext MakeContext(float Rain = 0.f) const
		{
			FChannelContext Context{ *Channel, FDayPhaseWeights() };
			Context.RainStrength = Rain;
			return Context;
		}

		bool IsOut() const { return UCampfireBehavior::IsOut(State); }

		//비에 젖어 꺼질 때까지 걸린 분. Limit 안에 꺼지지 않거나 연료가 먼저 바닥나면 INDEX_NONE
		//RampMinutes 동안 비가 서서히 세짐
		int32 BurnInRain(float Rain, int32 Limit, float RampMinutes = 0.f)
		{
			for (int32 Minute = 1; Minute <= Limit; ++Minute)
			{
				Fire->AdvanceMinute(MakeContext(RampMinutes > 0.f ? Rain * FMath::SmoothStep(0.f, RampMinutes, static_cast<float>(Minute)) : Rain), State);

				if (IsOut())
				{
					return State.Gauges[0] > 0.f ? Minute : INDEX_NONE;
				}
			}

			return INDEX_NONE;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampfireIgniteTest, "Streaming24.Campfire.Ignite", TestFlags)

bool FCampfireIgniteTest::RunTest(const FString& Parameters)
{
	FCampfireFixture Fixture(0.5f);
	const UCampfireBehavior& Fire = *Fixture.Fire;
	FChannelState& State = Fixture.State;

	TestFalse(TEXT("기본값은 타는 불"), Fire.IsMainOff(Fixture.MakeContext(), State));
	TestTrue(TEXT("타는 불에는 붙일 수 없음"), Fire.GetIgniteBlock(Fixture.MakeContext(), State) == EIgniteBlock::AlreadyLit);
	TestTrue(TEXT("끄기"), UCampfireBehavior::PutOut(State));
	TestFalse(TEXT("꺼진 불은 다시 끌 수 없음"), UCampfireBehavior::PutOut(State));
	TestTrue(TEXT("꺼지면 메인 꺼짐"), Fire.IsMainOff(Fixture.MakeContext(), State));

	Fire.AdvanceMinute(Fixture.MakeContext(), State);
	TestEqual(TEXT("꺼진 동안 연료가 줄지 않음"), State.Gauges[0], 0.5f);
	TestTrue(TEXT("꺼진 불에도 장작을 넣을 수 있음"), Fire.Refill(Fixture.MakeContext(), State, 0, 0.2f));
	TestTrue(TEXT("장작만 넣어서는 붙지 않음"), Fixture.IsOut());

	TestFalse(TEXT("센 비에는 붙일 수 없음"), Fire.Ignite(Fixture.MakeContext(1.f), State));
	TestTrue(TEXT("약한 비에는 붙일 수 있음"), Fire.Ignite(Fixture.MakeContext(0.2f), State));
	TestFalse(TEXT("붙이면 메인 켜짐"), Fire.IsMainOff(Fixture.MakeContext(), State));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampfireBurnOutTest, "Streaming24.Campfire.BurnOut", TestFlags)

bool FCampfireBurnOutTest::RunTest(const FString& Parameters)
{
	FCampfireFixture Fixture(0.0001f);
	const UCampfireBehavior& Fire = *Fixture.Fire;
	FChannelState& State = Fixture.State;

	Fire.AdvanceMinute(Fixture.MakeContext(), State);
	TestTrue(TEXT("연료가 바닥나면 꺼짐"), State.Campfire.bOut);
	TestTrue(TEXT("연료가 없으면 붙일 수 없음"), Fire.GetIgniteBlock(Fixture.MakeContext(), State) == EIgniteBlock::NoFuel);
	Fire.Refill(Fixture.MakeContext(), State, 0, 0.3f);
	TestTrue(TEXT("채워도 붙이기 전에는 꺼진 불"), Fixture.IsOut());
	TestTrue(TEXT("붙이기"), Fire.Ignite(Fixture.MakeContext(), State));
	TestTrue(TEXT("타는 불에 장작 넣기"), Fire.Refill(Fixture.MakeContext(), State, 0, 0.3f));
	TestFalse(TEXT("타는 불은 그대로"), Fixture.IsOut());

	//불 상태가 생기기 전의 저장. 연료가 0이어도 bOut이 기록되어 있지 않음
	FCampfireFixture Old(0.f);
	TestTrue(TEXT("옛 저장의 연료 없는 불은 꺼진 불"), Old.IsOut());
	Fire.Refill(Old.MakeContext(), Old.State, 0, 0.3f);
	TestTrue(TEXT("옛 저장도 채운 것만으로 붙지 않음"), Old.IsOut());

	//가득 차서 넣지 못하면 상태도 그대로
	FCampfireFixture Full(1.f);
	TestFalse(TEXT("가득 차면 넣지 못함"), Fire.Refill(Full.MakeContext(), Full.State, 0, 0.3f));
	TestFalse(TEXT("넣지 못해도 불은 그대로"), Full.IsOut());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampfireRainTest, "Streaming24.Campfire.Rain", TestFlags)

bool FCampfireRainTest::RunTest(const FString& Parameters)
{
	const int32 FullMinutes = FCampfireFixture(1.f).BurnInRain(1.f, 240);
	const int32 LowMinutes = FCampfireFixture(0.15f).BurnInRain(1.f, 240);
	const int32 RampMinutes = FCampfireFixture(1.f).BurnInRain(1.f, 240, 30.f);
	TestTrue(TEXT("센 비에는 가득한 불도 35~45분에 꺼짐"), FullMinutes >= 35 && FullMinutes <= 45);
	TestTrue(TEXT("30분에 걸쳐 세지는 비에는 50~60분에 꺼짐"), RampMinutes >= 50 && RampMinutes <= 60);
	TestTrue(TEXT("연료가 적으면 더 빨리 꺼짐"), LowMinutes >= 10 && LowMinutes <= 20);

	FCampfireFixture Light(1.f);
	TestEqual(TEXT("약한 비에는 잘 타는 불이 꺼지지 않음"), Light.BurnInRain(0.3f, 120), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("약한 비에는 젖지도 않음"), Light.State.Campfire.Dampness, 0.f);
	TestNotEqual(TEXT("약한 비에도 연료가 적은 불은 다 타기 전에 젖어 꺼짐"), FCampfireFixture(0.2f).BurnInRain(0.3f, 240), static_cast<int32>(INDEX_NONE));

	FCampfireFixture Drying(1.f);
	Drying.BurnInRain(1.f, 20);
	const float Damp = Drying.State.Campfire.Dampness;
	TestTrue(TEXT("비를 맞으면 젖음"), Damp > 0.3f && Damp < 1.f);
	Drying.BurnInRain(0.f, 60);
	TestTrue(TEXT("그치면 다시 마름"), !Drying.IsOut() && Drying.State.Campfire.Dampness == 0.f);
	return true;
}

#endif
