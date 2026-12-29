// Fill out your copyright notice in the Description page of Project Settings.

#include "Sky/StreamSkyDome.h"
#include "Clock/DayPhase.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Curves/CurveLinearColor.h"
#include "Curves/CurveVector.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sky/StreamSkyMath.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSkyDome, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSkyDome, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

//디버그 패널에서 사용. 0 미만이면 기후를 따름
static TAutoConsoleVariable<float> CVarCloudOverride(TEXT("Stream.CloudOverride"), -1.f, TEXT("하늘의 구름량 강제 (0~1, -1이면 자동)"), ECVF_Cheat);

namespace
{
	//하늘 머티리얼의 파라미터 이름. 철자는 머티리얼 원본 그대로
	const FName CurveHourName(TEXT("Global TimeFloat Input"));
	const FName OverlayColorName(TEXT("Curve_AllOverlayColor"));
	const FName DomeColorName(TEXT("Curve_BackGroundSkyDomeColor"));
	const FName HorizonColorName(TEXT("Curve_BackGroundHorizonColor"));
	const FName CloudColorName(TEXT("Curve_BaseCloudColorAndIntensity"));
	const FName SunLightName(TEXT("Sun Curve Light Intensity"));
	const FName SunBrightnessName(TEXT("Sun Self Birghtness Intensity"));
	const FName LightDirectionName(TEXT("Light direction"));
	const FName UseStarName(TEXT("UseStar"));
	const FName UseMoonName(TEXT("UseMoon"));
	const FName StarRotationName(TEXT("StarRotation"));
	const FName StarVisibilityName(TEXT("Star Visibility"));
	const FName MoonPhaseName(TEXT("MoonPhase"));
	const FName MoonDirectionName(TEXT("MoonDirection"));
	const FName MoonRightName(TEXT("MoonRight"));
	const FName MoonUpName(TEXT("MoonUp"));

	//값이 작을수록 구름이 넓게 퍼지는 파라미터
	const FName CloudFalloffNames[] = { TEXT("Main Clouds Falloff Intensity"), TEXT("Second Clouds Falloff Intensity"), TEXT("All Clouds Falloff Intensity") };
	const FName CloudIntensityNames[] = { TEXT("Third Clouds Intensity"), TEXT("All Clouds Intensity") };

	//머티리얼에 지정된 구름 값이 그대로 나오는 구름량
	constexpr float BaseCloudCoverage = 0.8f;

	//그믐에도 달이 사라지지 않도록 위상 범위를 좁힘
	constexpr float MinMoonPhase = 0.12f;
	constexpr float MaxMoonPhase = 0.88f;

	//메시 반지름 약 1 m. 레벨에서 보이는 가장 먼 지형보다 크게 잡음
	constexpr double DomeScale = 790.0;

	float FadeByCoverage(float Coverage, const FVector2f& Range, float CoveredValue)
	{
		return FMath::GetMappedRangeValueClamped(Range, FVector2f(1.f, CoveredValue), Coverage);
	}

	float Evaluate(const UCurveFloat* Curve, float Hour)
	{
		return Curve ? Curve->GetFloatValue(Hour) : 0.f;
	}

	FLinearColor Evaluate(const UCurveLinearColor* Curve, float Hour)
	{
		return Curve ? Curve->GetLinearColorValue(Hour) : FLinearColor::Black;
	}
}

AStreamSkyDome::AStreamSkyDome()
{
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Dome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Dome"));
	Dome->SetupAttachment(GetRootComponent());
	Dome->SetRelativeScale3D(FVector(DomeScale));
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->SetGenerateOverlapEvents(false);
	Dome->SetCanEverAffectNavigation(false);
	Dome->SetCastShadow(false);
	Dome->SetReceivesDecals(false);
	Dome->bAffectDynamicIndirectLighting = false;
	Dome->bAffectDistanceFieldLighting = false;

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
	//뷰포트에서 액터에 초점을 맞출 때 돔 전체가 잡히지 않게 함
	Dome->SetIgnoreBoundsForEditorFocus(true);
#endif
}

void AStreamSkyDome::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const UWorld* World = GetWorld();

	if (!World || World->IsGameWorld())
	{
		return;
	}

	//SkyMaterial이나 곡선을 바꾼 결과가 바로 보이도록 다시 만듦
	DynamicMaterial = nullptr;

	const UStreamTuningData& Tuning = *UStreamTuningData::Get();
	ApplySky(PreviewHour * GameTime::MinutesPerHour, StreamSky::GetCelestialPose(PreviewHour, Tuning), Tuning.Weather.ClearLook, Tuning);
}

void AStreamSkyDome::BeginPlay()
{
	Super::BeginPlay();

	if (!SkyMaterial || !Dome->GetStaticMesh() || !OverlayColor || !DomeColor || !HorizonColor || !CloudColor || !SunLight || !NightAmount)
	{
		DEBUG_LOG(TEXT("하늘 메시·머티리얼·곡선 중 지정되지 않은 것이 있음: %s"), *GetNameSafe(this));
	}
}

void AStreamSkyDome::ApplySky(double TotalMinutes, const FStreamCelestialPose& Pose, const FWeatherLook& Weather, const UStreamTuningData& Tuning)
{
	if (!EnsureMaterial())
	{
		return;
	}

	const float HourOfDay = static_cast<float>(FMath::Fmod(TotalMinutes, static_cast<double>(GameTime::MinutesPerDay)) / GameTime::MinutesPerHour);
	const float Override = CVarCloudOverride.GetValueOnGameThread();

	const float CurveHour = StreamSky::GetCurveHour(HourOfDay, Tuning);
	const float Coverage = FMath::Clamp(Override >= 0.f ? Override : Weather.CloudCoverage, 0.f, 1.f);

	ApplyTime(TotalMinutes, CurveHour, Weather.Overcast);
	ApplySunMoon(TotalMinutes, CurveHour, Pose, Coverage, Tuning.MoonCycleDays);
	ApplyClouds(Coverage);
}

bool AStreamSkyDome::EnsureMaterial()
{
	if (DynamicMaterial)
	{
		return true;
	}

	if (!SkyMaterial || !Dome->GetStaticMesh())
	{
		return false;
	}

	//레벨에 저장되지 않게 함
	DynamicMaterial = UMaterialInstanceDynamic::Create(SkyMaterial, this);
	DynamicMaterial->SetFlags(RF_Transient);
	Dome->SetMaterial(0, DynamicMaterial);
	return true;
}

void AStreamSkyDome::ApplyTime(double TotalMinutes, float CurveHour, float Overcast)
{
	DynamicMaterial->SetScalarParameterValue(CurveHourName, CurveHour);
	DynamicMaterial->SetVectorParameterValue(OverlayColorName, ApplyOvercast(Evaluate(OverlayColor, CurveHour), Overcast));
	DynamicMaterial->SetVectorParameterValue(DomeColorName, ApplyOvercast(Evaluate(DomeColor, CurveHour), Overcast));
	DynamicMaterial->SetVectorParameterValue(HorizonColorName, ApplyOvercast(HorizonColor ? FLinearColor(HorizonColor->GetVectorValue(CurveHour)) : FLinearColor::Black, Overcast));
	DynamicMaterial->SetVectorParameterValue(CloudColorName, ApplyOvercast(Evaluate(CloudColor, CurveHour), Overcast));

	DynamicMaterial->SetScalarParameterValue(UseStarName, Evaluate(NightAmount, CurveHour));
	DynamicMaterial->SetScalarParameterValue(StarRotationName, StreamSky::GetStarRotation(TotalMinutes));
}

void AStreamSkyDome::ApplySunMoon(double TotalMinutes, float CurveHour, const FStreamCelestialPose& Pose, float Coverage, int32 MoonCycleDays)
{
	const float Visibility = FadeByCoverage(Coverage, SunMoonFadeCoverage, 0.f);

	DynamicMaterial->SetVectorParameterValue(LightDirectionName, FLinearColor(-Pose.SunDirection));
	DynamicMaterial->SetScalarParameterValue(SunLightName, Evaluate(SunLight, CurveHour));
	//해는 화면에서 하얗게 넘칠 만큼 밝아 그대로 곱하면 끝에서 갑자기 사라져 보임
	DynamicMaterial->SetScalarParameterValue(SunBrightnessName, GetBaseScalar(SunBrightnessName) * FMath::Square(Visibility));

	//달 원반뿐 아니라 달무리와 빛 번짐까지 함께 줄어드는 파라미터
	DynamicMaterial->SetScalarParameterValue(UseMoonName, Evaluate(NightAmount, CurveHour) * Visibility);

	if (!Pose.bSunUp)
	{
		const FVector MoonDirection = Pose.BodyRotation.Vector();
		const FQuat FromZenith = FQuat::FindBetweenNormals(FVector::UpVector, MoonDirection);
		const float Phase = StreamSky::GetMoonPhase(FMath::FloorToInt32(TotalMinutes), MoonCycleDays);
		DynamicMaterial->SetVectorParameterValue(MoonDirectionName, FLinearColor(MoonDirection));
		DynamicMaterial->SetVectorParameterValue(MoonRightName, FLinearColor(FromZenith.RotateVector(FVector::BackwardVector)));
		DynamicMaterial->SetVectorParameterValue(MoonUpName, FLinearColor(FromZenith.RotateVector(FVector::LeftVector)));
		DynamicMaterial->SetScalarParameterValue(MoonPhaseName, FMath::Lerp(MinMoonPhase, MaxMoonPhase, Phase));
	}
}

void AStreamSkyDome::ApplyClouds(float Coverage)
{
	const float Amount = Coverage / BaseCloudCoverage;

	for (const FName Name : CloudFalloffNames)
	{
		DynamicMaterial->SetScalarParameterValue(Name, GetBaseScalar(Name) / FMath::Max(Amount, 0.001f));
	}

	for (const FName Name : CloudIntensityNames)
	{
		DynamicMaterial->SetScalarParameterValue(Name, GetBaseScalar(Name) * Amount);
	}

	DynamicMaterial->SetScalarParameterValue(StarVisibilityName, FadeByCoverage(Coverage, StarFadeCoverage, CoveredStarVisibility));
}

float AStreamSkyDome::GetBaseScalar(FName Parameter) const
{
	float Value = 0.f;
	SkyMaterial->GetScalarParameterValue(FHashedMaterialParameterInfo(Parameter), Value);
	return Value;
}

FLinearColor AStreamSkyDome::ApplyOvercast(const FLinearColor& Color, float Overcast) const
{
	//알파는 색이 아니라 머티리얼이 쓰는 세기
	FLinearColor Result = FMath::Lerp(Color, OvercastTint * Color.GetLuminance(), FMath::Clamp(Overcast, 0.f, 1.f));
	Result.A = Color.A;
	return Result;
}

void AStreamSkyDome::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//콘솔 변수는 에디터가 켜져 있는 동안 남으므로 다음 플레이로 넘어가지 않게 되돌림
	CVarCloudOverride->SetWithCurrentPriority(-1.f);

	Super::EndPlay(EndPlayReason);
}
