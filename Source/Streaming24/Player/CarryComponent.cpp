// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/CarryComponent.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamCarryableItem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogCarryComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogCarryComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//조준만 막는 상호작용 영역 위에 물체가 놓이지 않도록, 실제 물체를 막는 채널로 놓을 자리 탐색
	constexpr ECollisionChannel PutDownChannel = ECC_PhysicsBody;
}

UCarryComponent::UCarryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCarryComponent::SetCarryAnchor(USceneComponent* InAnchor)
{
	CarryAnchor = InAnchor;
}

bool UCarryComponent::CanPutDown() const
{
	FVector Location;
	FRotator Rotation;
	return IsCarrying() && FindPutDownTransform(Location, Rotation);
}

bool UCarryComponent::IsCarrying() const
{
	return IsValid(CarriedItem);
}

AStreamCarryableItem* UCarryComponent::GetCarriedItem() const
{
	return IsCarrying() ? CarriedItem.Get() : nullptr;
}

bool UCarryComponent::PickUp(AStreamCarryableItem* Item)
{
	if (!IsValid(Item) || IsCarrying() || !CarryAnchor)
	{
		return false;
	}

	CarriedItem = Item;
	Item->OnDestroyed.AddDynamic(this, &UCarryComponent::HandleCarriedItemDestroyed);
	Item->SetActorEnableCollision(false);
	Item->AttachToComponent(CarryAnchor, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::KeepWorld, false));
	//피벗이 바닥에 있어도 메시 중심이 기준점에 오도록 보정
	const FRotator HeldRotation = Item->GetHeldRotation();
	Item->SetActorRelativeRotation(HeldRotation);
	Item->SetActorRelativeLocation(-HeldRotation.RotateVector(Item->GetScaledLocalBounds().GetCenter()));
	Item->OnPickedUp();

	DEBUG_LOG(TEXT("들기: %s"), *GetNameSafe(Item));
	OnCarriedItemChanged.Broadcast(Item);
	return true;
}

bool UCarryComponent::PutDown()
{
	if (!IsCarrying())
	{
		return false;
	}

	FVector Location;
	FRotator Rotation;

	if (!FindPutDownTransform(Location, Rotation))
	{
		DEBUG_LOG(TEXT("내려놓을 자리 없음: %s"), *GetNameSafe(CarriedItem));
		return false;
	}

	AStreamCarryableItem* Item = CarriedItem;
	CarriedItem = nullptr;
	Item->OnDestroyed.RemoveDynamic(this, &UCarryComponent::HandleCarriedItemDestroyed);
	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Item->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	Item->SetActorEnableCollision(true);
	Item->OnPutDown();

	DEBUG_LOG(TEXT("내려놓기: %s %s"), *GetNameSafe(Item), *Location.ToCompactString());
	OnCarriedItemChanged.Broadcast(nullptr);
	return true;
}

void UCarryComponent::HandleCarriedItemDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor == CarriedItem)
	{
		CarriedItem = nullptr;
		OnCarriedItemChanged.Broadcast(nullptr);
	}
}

bool UCarryComponent::FindPutDownTransform(FVector& OutLocation, FRotator& OutRotation) const
{
	FVector ViewLocation;
	FRotator ViewRotation;
	GetOwner()->GetActorEyesViewPoint(ViewLocation, ViewRotation);

	const FRotator ItemRotation(0.f, ViewRotation.Yaw + CarriedItem->GetPutDownYaw(), 0.f);
	const FQuat ItemQuat = ItemRotation.Quaternion();
	const FBox Bounds = CarriedItem->GetScaledLocalBounds();
	const FVector Extent = Bounds.GetExtent();
	const FVector ReachEnd = ViewLocation + ViewRotation.Vector() * PutDownReach;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(StreamPutDown), false, GetOwner());
	Params.AddIgnoredActor(CarriedItem);

	OutRotation = ItemRotation;
	const FVector PivotOffset = ItemRotation.RotateVector(Bounds.GetCenter());
	FVector Center;

	//놓은 자리에서 다시 집을 수 있도록 상호작용 거리 안으로 제한
	const UInteractionComponent* Interaction = GetOwner()->FindComponentByClass<UInteractionComponent>();
	const float MaxRestDistance = Interaction ? Interaction->GetTraceDistance() - 10.f : TNumericLimits<float>::Max();

	//바라보는 면이 평평하면 조준한 그 자리에 놓음
	FHitResult AimHit;

	if (GetWorld()->LineTraceSingleByChannel(AimHit, ViewLocation, ReachEnd, PutDownChannel, Params) && IsWalkableSurface(AimHit.ImpactNormal))
	{
		const FVector AboveAim = AimHit.ImpactPoint + FVector::UpVector * (Extent.Z + 5.f);

		if (FindRestCenter(AboveAim, ItemQuat, Extent, Params, Center) && FVector::Dist(ViewLocation, Center) <= MaxRestDistance)
		{
			OutLocation = Center - PivotOffset;
			return true;
		}
	}

	//벽이나 허공을 볼 때는 물체 크기로 앞을 훑어, 막히지 않은 구간에서 먼 쪽부터 놓을 자리 탐색
	FHitResult ReachHit;
	const bool bReachBlocked = GetWorld()->SweepSingleByChannel(ReachHit, ViewLocation, ReachEnd, ItemQuat, PutDownChannel, FCollisionShape::MakeBox(Extent), Params);

	if (bReachBlocked && ReachHit.bStartPenetrating)
	{
		return false;
	}

	const FVector FarPoint = bReachBlocked ? ReachHit.Location : ReachEnd;
	constexpr int32 NumSteps = 5;

	for (int32 Step = 0; Step < NumSteps; ++Step)
	{
		FVector Start = FMath::Lerp(FarPoint, ViewLocation, static_cast<float>(Step) / NumSteps);
		//위를 볼 때 보이지 않는 높은 가구 윗면에 놓이지 않도록 눈높이로 제한
		Start.Z = FMath::Min(Start.Z, ViewLocation.Z);

		if (FindRestCenter(Start, ItemQuat, Extent, Params, Center) && FVector::Dist(ViewLocation, Center) <= MaxRestDistance)
		{
			OutLocation = Center - PivotOffset;
			return true;
		}
	}

	return false;
}

bool UCarryComponent::FindRestCenter(const FVector& Start, const FQuat& Rotation, const FVector& Extent, const FCollisionQueryParams& Params, FVector& OutCenter) const
{
	const FVector End = Start - FVector::UpVector * PutDownDropHeight;
	FHitResult DropHit;

	if (!GetWorld()->SweepSingleByChannel(DropHit, Start, End, Rotation, PutDownChannel, FCollisionShape::MakeBox(Extent), Params) || DropHit.bStartPenetrating)
	{
		return false;
	}

	//물리를 쓰지 않아 아래 물체를 집으면 위 물체가 공중에 남으므로 겹쳐 쌓기 금지
	if (!IsWalkableSurface(DropHit.ImpactNormal) || Cast<AStreamCarryableItem>(DropHit.GetActor()))
	{
		return false;
	}

	//모서리만 걸친 채 공중에 고정되지 않도록 중심 아래 지지면 확인
	const FVector SupportEnd = DropHit.Location - FVector::UpVector * (Extent.Z + 2.f);
	FHitResult SupportHit;

	if (!GetWorld()->LineTraceSingleByChannel(SupportHit, DropHit.Location, SupportEnd, PutDownChannel, Params))
	{
		return false;
	}

	OutCenter = DropHit.Location;
	return true;
}

bool UCarryComponent::IsWalkableSurface(const FVector& Normal) const
{
	return Normal.Z >= FMath::Cos(FMath::DegreesToRadians(MaxSurfaceAngle));
}
