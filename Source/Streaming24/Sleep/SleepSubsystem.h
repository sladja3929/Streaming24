// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Sleep/SleepReport.h"
#include "Subsystems/WorldSubsystem.h"
#include "SleepSubsystem.generated.h"

class UBroadcastSimSubsystem;
class UGameClockSubsystem;
class UStreamProgressSubsystem;
class UWeatherSubsystem;

enum class ESleepState : uint8
{
	Awake,
	//화면이 어두워지는 동안. 게임 시간은 멈춤
	FallingAsleep,
	//게임 시간을 빠르게 진행하는 중
	Sleeping,
	//깨어나 저장까지 마치고 리포트를 읽는 중. 게임 시간은 멈춤
	Report
};

//수면의 시작부터 리포트를 닫을 때까지의 진행. 화면 표시와 입력 차단은 AStreamPlayerCharacter가 신호를 받아 처리
UCLASS()
class STREAMING24_API USleepSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//침대에 눕거나 깨어 있는 시간 상한을 넘겨 잠들기 시작한 순간
	FSimpleMulticastDelegate OnSleepStarted;

	//깨어나 리포트가 준비된 순간
	FSimpleMulticastDelegate OnReportReady;

	//리포트를 닫거나 로드로 수면이 취소되어 다시 조작할 수 있는 순간
	FSimpleMulticastDelegate OnSleepEnded;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	virtual void Tick(float DeltaTime) override;

	virtual TStatId GetStatId() const override;

	ESleepState GetState() const { return State; }

	//이미 자고 있거나 리포트를 읽는 중이면 false 반환
	bool StartSleep();

	//리포트를 닫고 게임 시간을 다시 흐르게 함. 리포트를 읽는 중이 아니면 무시
	void DismissReport();

	//마지막 수면의 결과
	const FSleepReport& GetReport() const { return Report; }

	//깨어난 뒤 흐른 게임 시간
	float GetAwakeHours() const;

	//지금 잠들면 깨어나는 시각 (1일차 0시부터 누적한 게임 분)
	int32 GetExpectedWakeMinutes() const;

	//0이면 멀쩡하고 1이면 곧 잠드는 상태
	float GetDrowsiness() const;

	//깨어 있던 시간을 직접 지정. 디버그용
	void SetAwakeHours(float Hours);

	//깨어 있던 시간을 늘리지 않고 시간을 건너뜀. 자고 있거나 리포트를 읽는 중이면 false 반환. 디버그용
	bool SkipMinutes(int32 Minutes);
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TObjectPtr<UWeatherSubsystem> Weather;

	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	ESleepState State = ESleepState::Awake;

	FSleepReportRecorder Recorder;

	FSleepReport Report;

	//잠드는 연출이 끝나기까지 남은 현실 시간
	float FallAsleepRemaining = 0.f;

	int32 WakeMinutes = 0;

	//한 프레임에 1분보다 적게 진행할 때 쌓이는 나머지
	float PendingMinutes = 0.f;

	//잠들기 전의 시계 정지 여부. 끝나면 되돌림
	bool bClockWasPaused = false;
#pragma endregion

#pragma region "Private Functions"
	int32 GetSleepMinutes() const;

	void AdvanceSleep(float DeltaTime);
	void WakeUp();
	void EndSleep();

	void HandleMinuteSimulated(int32 TotalMinutes);
	void HandleProgressLoaded();
#pragma endregion
};
