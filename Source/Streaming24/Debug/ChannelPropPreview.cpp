//Fill out your copyright notice in the Description page of Project Settings.

#include "Debug/ChannelPropPreview.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelPropPreview, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelPropPreview, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//컴포넌트가 속한 단계 표시. 첫 단계가 1
	FName GetStageTag(int32 Stage)
	{
		return FName(TEXT("PropStage"), Stage);
	}

	const FName OnAirTag(TEXT("PropOnAir"));

	//M_CamTally·M_CamLive의 On 칸. AChannelStation과 같은 번호
	constexpr int32 OnAirDataIndex = 0;

	//빛이 +X로 나가므로 아래로 눕히고, 가로가 액터 X와 나란하게 돌림
	const FRotator DownwardRotation(-90., -90., 0.);

	//이보다 멀면 조명을 그리지 않음. 닿는 범위가 좁아 마당 끝에서는 차이가 보이지 않음
	constexpr float LightDrawDistance = 2500.f;
	constexpr float LightFadeRange = 500.f;
}

AChannelPropPreview::AChannelPropPreview()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AChannelPropPreview::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	for (int32 Index = 0; Index < Stages.Num(); ++Index)
	{
		for (const FChannelPropPart& Part : Stages[Index].Parts)
		{
			UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
			Mesh->SetStaticMesh(Part.Mesh);
			Mesh->SetRelativeTransform(Part.Transform);
			Mesh->SetCastShadow(Part.bCastShadow);
			Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Mesh->CanCharacterStepUpOn = ECB_No;

			if (Part.bOnAir)
			{
				Mesh->ComponentTags.Add(OnAirTag);
			}

			AddStageComponent(*Mesh, Index);
		}

		for (const FChannelPropLight& Light : Stages[Index].Lights)
		{
			ULocalLightComponent* Component = nullptr;

			if (Light.Size.IsNearlyZero())
			{
				UPointLightComponent* PointLight = NewObject<UPointLightComponent>(this);

				if (Light.bOnAir)
				{
					//공용 방송 카메라의 표시등과 같은 감쇠. 거리 제곱이면 등 바로 옆만 하얗게 탐
					PointLight->bUseInverseSquaredFalloff = false;
					PointLight->LightFalloffExponent = 3.f;
				}

				Component = PointLight;
			}
			else
			{
				URectLightComponent* RectLight = NewObject<URectLightComponent>(this);
				RectLight->SetSourceWidth(Light.Size.X);
				RectLight->SetSourceHeight(Light.Size.Y);
				RectLight->SetRelativeRotation(DownwardRotation);
				Component = RectLight;
			}

			Component->SetRelativeLocation(Light.Location);
			Component->SetIntensityUnits(ELightUnits::Candelas);
			Component->SetIntensity(Light.Candelas);
			Component->SetLightColor(Light.Color);
			Component->SetAttenuationRadius(Light.Radius);
			Component->MaxDrawDistance = LightDrawDistance;
			Component->MaxDistanceFadeRange = LightFadeRange;

			if (Light.bOnAir)
			{
				//표시등은 둘레만 물들임. 안개·간접광까지 붉어지지 않게 함
				Component->SetCastShadows(false);
				Component->SetIndirectLightingIntensity(0.f);
				Component->SetVolumetricScatteringIntensity(0.f);
				Component->ComponentTags.Add(OnAirTag);
			}

			AddStageComponent(*Component, Index);

			if (Light.GlowMaterial)
			{
				UMaterialBillboardComponent* Glow = NewObject<UMaterialBillboardComponent>(this);
				Glow->SetRelativeLocation(Light.Location);
				Glow->AddElement(Light.GlowMaterial, nullptr, false, Light.GlowRadius, Light.GlowRadius, nullptr);

				if (Light.bOnAir)
				{
					Glow->ComponentTags.Add(OnAirTag);
				}

				AddStageComponent(*Glow, Index);
			}
		}
	}

	ApplyStage();
}

void AChannelPropPreview::AddStageComponent(USceneComponent& Component, int32 StageIndex)
{
	//액터를 다시 만들 때 엔진이 이전 컴포넌트를 지우도록 표시
	Component.CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Component.ComponentTags.Add(GetStageTag(StageIndex + 1));
	Component.SetMobility(EComponentMobility::Movable);
	Component.SetupAttachment(RootComponent);
	Component.RegisterComponent();
}

void AChannelPropPreview::SetStage(int32 NewStage)
{
	Stage = FMath::Clamp(NewStage, 0, Stages.Num());
	ApplyStage();
}

void AChannelPropPreview::SetOnAir(bool bNewOnAir)
{
	bOnAir = bNewOnAir;
	ApplyStage();
}

bool AChannelPropPreview::HasOnAirSign() const
{
	return Stages.ContainsByPredicate([](const FChannelPropStage& PropStage)
	{
		return PropStage.Parts.ContainsByPredicate([](const FChannelPropPart& Part) { return Part.bOnAir; });
	});
}

void AChannelPropPreview::ApplyStage()
{
	const FName StageTag = GetStageTag(Stage);

	for (UActorComponent* Component : GetComponents())
	{
		USceneComponent* Part = Cast<USceneComponent>(Component);

		if (!Part || Part == RootComponent)
		{
			continue;
		}

		const bool bShown = Part->ComponentHasTag(StageTag);
		const bool bOnAirPart = Part->ComponentHasTag(OnAirTag);

		//조명과 빛 번짐만 숨김. 표시등 메시는 재질이 끄거나(카메라의 등과 화면) 사라지게 함(LIVE 등)
		Part->SetVisibility(bShown && (!bOnAirPart || bOnAir || Part->IsA<UStaticMeshComponent>()));

		if (UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Part))
		{
			if (bOnAirPart)
			{
				Mesh->SetCustomPrimitiveDataFloat(OnAirDataIndex, bOnAir ? 1.f : 0.f);
			}

			Mesh->SetCollisionEnabled(bShown ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
	}
}
