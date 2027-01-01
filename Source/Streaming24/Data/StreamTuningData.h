// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Data/ClipEventDefinition.h"
#include "Engine/DataAsset.h"
#include "Weather/StreamWeather.h"
#include "StreamTuningData.generated.h"

class UStaticMesh;

//구간 하나의 조명·안개 값
USTRUCT(BlueprintType)
struct FDayPhaseLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor LightColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float LightIntensity = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float SkyLightIntensity = 1.f;

	//안개 색은 Sky Atmosphere를 자동으로 따라가므로 밀도만 지정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float FogDensity = 0.04f;
};

//방송 화면(PIP) 구성과 캡처 비용. 그래픽 단계별 축소는 Stream.BroadcastView.* 콘솔 변수가 여기에 곱함
USTRUCT(BlueprintType)
struct FBroadcastViewTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View")
	FIntPoint Resolution = FIntPoint(640, 360);

	//조작 중인 화면을 새로 찍는 간격. 게임 시계 배속과 무관하고, 게임을 일시정지하면 함께 멈춤
	//60fps에서 낮음 15, 중간 20, 높음 30fps로 나옴. 본 화면을 가리는 PC 전체 화면은 단계와 무관하게 30fps
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View", meta = (ClampMin = "0.016", Units = "s"))
	float CaptureInterval = 1.f / 30.f;

	//조작 중이 아닌 화면을 새로 찍는 간격
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View", meta = (ClampMin = "0.016", Units = "s"))
	float BackgroundCaptureInterval = 0.1f;

	//본 화면이 느려서 휴대 화면을 덜 찍을 때 조작 중인 화면의 가장 긴 간격. 조작 중이 아닌 화면은 이 두 배까지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View", meta = (ClampMin = "0.016", Units = "s"))
	float SlowestCaptureInterval = 0.2f;

	//방송 화면이 본 화면을 가린 동안 환경광을 갱신하는 간격. 0이면 갱신하지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View", meta = (ClampMin = "0", Units = "s"))
	float AmbientRefreshInterval = 15.f;

	//위 간격 전이라도 게임 시각이 이만큼 바뀌면 환경광을 갱신. 시각 이동·고배속에서 옛 밝기가 남지 않게 함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View", meta = (ClampMin = "1", Units = "min"))
	float AmbientRefreshGameMinutes = 20.f;

	//들고 다니며 보는 휴대 화면의 개수
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View", meta = (ClampMin = "1", ClampMax = "2"))
	int32 HandheldViewCount = 1;

	//낮은 그래픽 단계(Stream.BroadcastView.FullDetail 0)의 방송 화면에서 뺄 식생 메시. 충돌이 있는 인스턴스는 남음. 먼 숲은 여기에 없어도 뺌
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "View")
	TArray<TSoftObjectPtr<UStaticMesh>> SkippedFoliage;
};

//전역 튜닝 수치. 사용하는 쪽이 매번 읽으므로 PIE 중 수정이 바로 반영됨
UCLASS(BlueprintType)
class STREAMING24_API UStreamTuningData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//게임 1시간에 해당하는 현실 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "0.1", Units = "s"))
	float RealSecondsPerGameHour = 60.f;

	//새 게임의 1일차 시작 시각
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time", meta = (ClampMin = "0", ClampMax = "23", Units = "Hours"))
	int32 NewGameStartHour = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Time")
	FDayPhaseSchedule PhaseSchedule;

	//한 번 잘 때의 수면 길이
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sleep", meta = (ClampMin = "1", ClampMax = "24", Units = "Hours"))
	float SleepHours = 8.f;

	//이 시간을 넘겨 깨어 있으면 그 자리에서 잠듦
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sleep", meta = (ClampMin = "1", Units = "Hours"))
	float MaxAwakeHours = 16.f;

	//상한까지 이 시간만큼 남았을 때부터 화면이 점점 흐려짐. 0이면 흐려지지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sleep", meta = (ClampMin = "0", Units = "Hours"))
	float DrowsyHours = 2.f;

	//잠들 때 화면이 어두워지는 현실 시간. 이 동안 게임 시간은 멈춤
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sleep", meta = (ClampMin = "0.1", Units = "s"))
	float FallAsleepSeconds = 1.5f;

	//수면 한 번을 빠르게 진행하는 현실 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sleep", meta = (ClampMin = "0.1", Units = "s"))
	float SleepRealSeconds = 4.f;

	//리포트를 닫은 뒤 화면이 밝아지는 현실 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sleep", meta = (ClampMin = "0.1", Units = "s"))
	float WakeFadeSeconds = 1.f;

	//시청자 1명이 게임 1시간 동안 내는 수익 (달러)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "0"))
	float RevenuePerViewerHour = 0.015f;

	//상환일마다 갚을 대출금 (달러). 모두 갚으면 목표 달성이고, 비우면 대출 없음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loan", meta = (ClampMin = "0"))
	TArray<double> LoanPayments = { 100.0, 100.0, 150.0, 200.0, 250.0, 300.0, 350.0, 400.0 };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loan", meta = (ClampMin = "1"))
	int32 LoanIntervalDays = 5;

	//첫 상환일. 튜토리얼이 길어지면 그만큼 미뤄짐
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loan", meta = (ClampMin = "2"))
	int32 LoanFirstPaymentDay = 7;

	//시청자가 목표보다 적을 때 차이가 절반으로 줄어드는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadcast", meta = (ClampMin = "1", Units = "Minutes"))
	float ViewerRiseHalfLifeMinutes = 45.f;

	//시청자가 목표보다 많을 때 차이가 절반으로 줄어드는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadcast", meta = (ClampMin = "1", Units = "Minutes"))
	float ViewerFallHalfLifeMinutes = 60.f;

	//방송 사고 중 시청자가 절반으로 줄어드는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadcast", meta = (ClampMin = "1", Units = "Minutes"))
	float AccidentViewerHalfLifeMinutes = 60.f;

	//방송 사고 중 구독자가 절반으로 줄어드는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Broadcast", meta = (ClampMin = "1", Units = "Hours"))
	float AccidentSubscriberHalfLifeHours = 48.f;

	//신선도와 채널이 버티는 정도의 차이가 절반으로 줄어드는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1", Units = "Hours"))
	float FreshnessHalfLifeHours = 72.f;

	//업그레이드나 꾸미기를 살 때 오르는 신선도
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0", ClampMax = "1"))
	float UpgradeFreshnessGain = 0.5f;

	//새로운 것이 없어도 절반을 버티는 구독자 수. 채널이 클수록 신선도가 덜 내려가고 방송 사고의 손해가 커짐
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1"))
	double EstablishedSubscribers = 500.0;

	//신선도가 0일 때 남는 기본 유입의 비율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0", ClampMax = "1"))
	float StaleInflowRatio = 0.2f;

	//신선도가 0이고 버티는 힘이 없는 채널에서 하루에 떠나는 구독자의 비율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0", ClampMax = "1"))
	float StaleChurnPerDay = 0.12f;

	//구독자가 이 수에 가까워질수록 새 구독자가 줄어듦
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1"))
	double SubscriberCap = 600.0;

	//산 업그레이드·꾸미기 하나마다 늘어나는 구독자 상한
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0"))
	double SubscriberCapPerUpgrade = 250.0;

	//신선도가 이보다 낮고 내려가는 중이면 정산에서 시청자가 줄고 있다고 알림
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0", ClampMax = "1"))
	float StaleNoticeFreshness = 0.6f;

	//폐쇄한 채널을 다시 열 때의 초반 유입. 처음 열 때를 1로 본 세기
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0", ClampMax = "1"))
	float ReopenLaunchScale = 0.333f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "0", ClampMax = "12", Units = "Hours"))
	float SunriseHour = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "12", ClampMax = "24", Units = "Hours"))
	float SunsetHour = 20.5f;

	//노을이 가시고 완전한 밤하늘이 되는 시각
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "12", ClampMax = "24", Units = "Hours"))
	float DuskEndHour = 22.f;

	//해가 뜨는 방위 (월드 Yaw)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (Units = "deg"))
	float SunriseAzimuth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "5", ClampMax = "90", Units = "deg"))
	float MaxSunElevation = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "15", ClampMax = "90", Units = "deg"))
	float MaxMoonElevation = 45.f;

	//보름에서 다음 보름까지. 첫날 밤이 보름
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "1", Units = "Days"))
	int32 MoonCycleDays = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FDayPhaseLook MorningLook = { FLinearColor(1.f, 0.82f, 0.62f), 5.f, 1.f, 0.2f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FDayPhaseLook DayLook = { FLinearColor(1.f, 0.97f, 0.92f), 8.f, 1.f, 0.04f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FDayPhaseLook EveningLook = { FLinearColor(1.f, 0.55f, 0.3f), 5.f, 0.9f, 0.08f };

	//밤 조명은 달빛
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FDayPhaseLook NightLook = { FLinearColor(0.45f, 0.6f, 1.f), 0.25f, 0.8f, 0.05f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	FWeatherTuning Weather;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip")
	FClipTuning Clip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BroadcastView")
	FBroadcastViewTuning BroadcastView;
#pragma endregion

#pragma region "Public Functions"
	//프로젝트 설정에 지정된 에셋. 지정이 없으면 클래스 기본값
	static const UStreamTuningData* Get();

	const FDayPhaseLook& GetLook(EDayPhase Phase) const;

	FDayPhaseLook GetBlendedLook(const FDayPhaseWeights& Weights) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
