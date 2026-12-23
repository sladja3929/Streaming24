// Fill out your copyright notice in the Description page of Project Settings.

#include "Weather/WeatherVisuals.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Data/StreamSettings.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherVisuals, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherVisuals, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

//단계별 값은 DefaultScalability.ini의 EffectsQuality
static TAutoConsoleVariable<float> CVarPrecipitationDensity(TEXT("Stream.PrecipitationDensity"), 1.f, TEXT("그리는 빗줄기·눈송이의 비율 (0~1)"), ECVF_Scalability);

//디버그 패널에서 사용. 0 미만이면 기후를 따름
static TAutoConsoleVariable<float> CVarPrecipitationOverride(TEXT("Stream.PrecipitationOverride"), -1.f, TEXT("비·눈의 세기 강제 (0~1, -1이면 자동). 기후가 비나 눈일 때만 보임"), ECVF_Cheat);
static TAutoConsoleVariable<float> CVarWetnessOverride(TEXT("Stream.WetnessOverride"), -1.f, TEXT("지면의 젖음 강제 (0~1, -1이면 자동)"), ECVF_Cheat);
static TAutoConsoleVariable<float> CVarSnowCoverOverride(TEXT("Stream.SnowCoverOverride"), -1.f, TEXT("지면의 눈 덮임 강제 (0~1, -1이면 자동)"), ECVF_Cheat);

namespace
{
	//비·눈 머티리얼의 스칼라 이름
	const FName AmountName(TEXT("Amount"));
	const FName FallPhaseName(TEXT("FallPhase"));

	//UStreamSettings::SeasonCollection(MPC_Season)의 스칼라 이름
	const FName WetnessName(TEXT("Wetness"));
	const FName WinterAmountName(TEXT("WinterAmount"));

	UStaticMeshComponent* CreatePrecipitationComponent(AActor& Owner, FName Name)
	{
		UStaticMeshComponent* Component = Owner.CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Owner.GetRootComponent());
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetReceivesDecals(false);
		Component->bAffectDynamicIndirectLighting = false;
		Component->bAffectDistanceFieldLighting = false;
		Component->bVisibleInRayTracing = false;
		Component->SetVisibility(false);
		return Component;
	}

	void UpdateLayer(UStaticMeshComponent& Component, UMaterialInstanceDynamic* Material, float Amount, float Phase)
	{
		const bool bVisible = Material && Amount > KINDA_SMALL_NUMBER;
		Component.SetVisibility(bVisible);

		if (bVisible)
		{
			Material->SetScalarParameterValue(AmountName, Amount);
			Material->SetScalarParameterValue(FallPhaseName, Phase);
		}
	}
}

AWeatherVisuals::AWeatherVisuals()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Rain = CreatePrecipitationComponent(*this, TEXT("Rain"));
	Snow = CreatePrecipitationComponent(*this, TEXT("Snow"));

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

void AWeatherVisuals::BeginPlay()
{
	Super::BeginPlay();

	if (!Rain->GetStaticMesh() || !Snow->GetStaticMesh())
	{
		DEBUG_LOG(TEXT("비·눈 메시가 지정되지 않아 보이지 않음: %s"), *GetNameSafe(this));
	}

	RainMaterial = Rain->GetMaterial(0) ? Rain->CreateDynamicMaterialInstance(0) : nullptr;
	SnowMaterial = Snow->GetMaterial(0) ? Snow->CreateDynamicMaterialInstance(0) : nullptr;

	SeasonCollection = GetDefault<UStreamSettings>()->SeasonCollection.LoadSynchronous();

	if (!SeasonCollection)
	{
		DEBUG_LOG(TEXT("프로젝트 설정에 SeasonCollection이 없어 젖음·눈 덮임을 표시하지 않음"));
	}

	UpdatePrecipitation(0.f);
	UpdateSurface(1.f);
}

void AWeatherVisuals::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdatePrecipitation(DeltaTime);
	UpdateSurface(FMath::Clamp(DeltaTime * SurfaceInterpSpeed, 0.f, 1.f));
}

void AWeatherVisuals::UpdatePrecipitation(float DeltaTime)
{
	const UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();
	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();

	if (!Weather || !Clock)
	{
		return;
	}

	//오래 켜 두어도 정밀도가 떨어지지 않도록 주기 안의 비율만 전달
	RainPhase = FMath::Frac(RainPhase + DeltaTime / FMath::Max(RainCycleSeconds, 0.1f));
	SnowPhase = FMath::Frac(SnowPhase + DeltaTime / FMath::Max(SnowCycleSeconds, 0.1f));

	const FWeatherLook Look = Clock->GetTuning().Weather.GetBlendedLook(Weather->GetWeatherWeights());
	const float Density = FMath::Clamp(CVarPrecipitationDensity.GetValueOnGameThread(), 0.f, 1.f);
	const float Override = CVarPrecipitationOverride.GetValueOnGameThread();

	const auto Scale = [Density, Override](float Amount)
	{
		return Density * (Override >= 0.f && Amount > 0.f ? FMath::Min(Override, 1.f) : Amount);
	};

	UpdateLayer(*Rain, RainMaterial, Scale(Look.RainAmount), RainPhase);
	UpdateLayer(*Snow, SnowMaterial, Scale(Look.SnowAmount), SnowPhase);
}

void AWeatherVisuals::UpdateSurface(float Interpolation)
{
	const UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();
	UMaterialParameterCollectionInstance* Parameters = SeasonCollection ? GetWorld()->GetParameterCollectionInstance(SeasonCollection) : nullptr;

	if (!Weather || !Parameters)
	{
		return;
	}

	const float WetnessOverride = CVarWetnessOverride.GetValueOnGameThread();
	const float SnowCoverOverride = CVarSnowCoverOverride.GetValueOnGameThread();
	const float Wetness = WetnessOverride >= 0.f ? WetnessOverride : Weather->GetSurface().Wetness;
	const float SnowCover = SnowCoverOverride >= 0.f ? SnowCoverOverride : Weather->GetSurface().SnowCover;

	ShownWetness = FMath::Lerp(ShownWetness, Wetness, Interpolation);
	ShownSnowCover = FMath::Lerp(ShownSnowCover, SnowCover, Interpolation);
	Parameters->SetScalarParameterValue(WetnessName, ShownWetness);
	Parameters->SetScalarParameterValue(WinterAmountName, ShownSnowCover);
}

bool AWeatherVisuals::IsSurfaceOverridden()
{
	return CVarWetnessOverride.GetValueOnGameThread() >= 0.f || CVarSnowCoverOverride.GetValueOnGameThread() >= 0.f;
}

void AWeatherVisuals::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//콘솔 변수는 에디터가 켜져 있는 동안 남으므로 다음 플레이로 넘어가지 않게 되돌림
	CVarPrecipitationOverride->SetWithCurrentPriority(-1.f);
	CVarWetnessOverride->SetWithCurrentPriority(-1.f);
	CVarSnowCoverOverride->SetWithCurrentPriority(-1.f);

	Super::EndPlay(EndPlayReason);
}
