//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/DecorSlotComponent.h"
#include "Channel/ChannelStation.h"
#include "Components/PointLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogDecorSlotComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogDecorSlotComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UDecorSlotComponent::UDecorSlotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

void UDecorSlotComponent::BeginPlay()
{
	Super::BeginPlay();

	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	const AChannelStation* Station = Cast<AChannelStation>(GetOwner());
	const UShopSubsystem* Shop = GetWorld()->GetSubsystem<UShopSubsystem>();

	if (Progress && Station && Shop)
	{
		Item = Cast<UDecorShopItem>(Shop->FindItem(ItemId));
	}

	if (!Item || Item->Channel != Station->GetDefinition())
	{
		DEBUG_LOG(TEXT("%s: 이 채널의 상점 목록에 없어 놓지 않는 꾸미기 %s"), *GetNameSafe(GetOwner()), *ItemId.ToString());
		Item = nullptr;
		SetComponentTickEnabled(false);
	}
}

void UDecorSlotComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bPlaced = Item->IsPlaced(*Progress);

	if (bPlaced != bShown)
	{
		SetShown(bPlaced);
	}

	if (!bShown)
	{
		return;
	}

	//PIE 중에 에셋의 불빛을 고치면 바로 보이도록 매 틱 적용
	ApplyLight(Item->Light);

	if (Item->Light.Intensity > 0.f)
	{
		FlickerTime += DeltaTime;
		const float Level = Item->Light.GetLevel(GetWorld(), FlickerTime);
		LightComponent->SetIntensity(Item->Light.Intensity * Level);
		SetGlow(Level);
	}
}

void UDecorSlotComponent::SetShown(bool bInShown)
{
	bShown = bInShown;
	SetStaticMesh(bShown ? Item->Mesh : nullptr);

	for (UStaticMeshComponent* Part : PartMeshes)
	{
		Part->DestroyComponent();
	}

	PartMeshes.Reset();

	if (bShown)
	{
		for (const FDecorPart& Part : Item->Parts)
		{
			UStaticMeshComponent* PartMesh = NewObject<UStaticMeshComponent>(GetOwner());
			PartMesh->SetStaticMesh(Part.Mesh);
			PartMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
			PartMesh->SetCastShadow(false);
			PartMesh->SetupAttachment(this);
			PartMesh->SetRelativeLocation(Part.Location);
			PartMesh->SetRelativeScale3D(FVector(Part.Scale));
			PartMesh->RegisterComponent();
			PartMeshes.Add(PartMesh);
		}
	}

	ApplyLight(bShown ? Item->Light : FAccentLight());
	SetGlow(1.f);
}

void UDecorSlotComponent::ApplyLight(const FAccentLight& Light)
{
	if (!LightComponent && Light.Intensity > 0.f)
	{
		LightComponent = NewObject<UPointLightComponent>(GetOwner());
		FAccentLight::InitLight(*LightComponent);
		LightComponent->SetupAttachment(this);
		LightComponent->RegisterComponent();
	}

	if (LightComponent)
	{
		Light.ApplyTo(*LightComponent);
	}
}

void UDecorSlotComponent::SetGlow(float Level)
{
	SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, Level);

	for (UStaticMeshComponent* Part : PartMeshes)
	{
		Part->SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, Level);
	}
}
