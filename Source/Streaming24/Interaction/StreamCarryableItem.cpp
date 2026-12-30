// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/StreamCarryableItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"

namespace
{
	//내려놓기에서 자리 위까지 옮기는 구간의 끝과 아래로 내리기 시작하는 때 (전체 시간 대비). 겹치는 동안 멈추지 않고 이어짐
	constexpr float PutDownCarryEnd = 0.72f;
	constexpr float PutDownLowerStart = 0.5f;

	//거리와 관계없이 지키는 내려놓기 시간의 범위 (초)
	constexpr float MinPutDownTime = 0.8f;
	constexpr float MaxPutDownTime = 1.5f;
}

AStreamCarryableItem::AStreamCarryableItem()
{
	//손에 든 뒤에만 틱을 켬
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

void AStreamCarryableItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bLeaving)
	{
		UpdateLeave(DeltaSeconds);
		return;
	}

	MoveAlpha = FMath::Min(MoveAlpha + DeltaSeconds / CarryTime, 1.f);
	PlaceInHand();
}

void AStreamCarryableItem::OnPickedUp()
{
	MoveFrom = FTransform(Mesh->GetRelativeRotation(), Mesh->GetRelativeLocation());
	MoveAlpha = 0.f;
	SetActorTickEnabled(true);
	PlaceInHand();
}

void AStreamCarryableItem::LeaveHand(const FTransform& To, bool bWait)
{
	if (bLeaving)
	{
		return;
	}

	OnLeavingHand();
	PlaceInHand();

	//손에 붙어 있어야 드는 자리를 알 수 있는 물건이 있으므로 떼기 전에 구함
	const FTransform Held = GetHeldPose();
	const FTransform Grip = GetGripPose();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	MeshFromGrip = Held.GetRelativeTransform(Grip);
	MoveFrom = Grip.GetRelativeTransform(Held) * FTransform(GetActorQuat(), GetActorLocation());
	MoveTo = FTransform(To.GetRotation(), To.GetLocation());
	MoveAlpha = 0.f;
	LeaveTime = CarryTime;
	bLeaving = true;
	bWaitAtTarget = bWait;
	SetActorTickEnabled(true);
	OnLeftHand.ExecuteIfBound();
}

void AStreamCarryableItem::PutDown(const FTransform& To)
{
	if (bLeaving)
	{
		return;
	}

	LeaveHand(To);
	bPuttingDown = true;
	ScaleFrom = GetActorScale3D();
	ScaleTo = To.GetScale3D();
	LeaveTime = FMath::Clamp(static_cast<float>(FVector::Dist(MoveFrom.GetLocation(), MoveTo.GetLocation())) / PutDownSpeed, MinPutDownTime, MaxPutDownTime);
}

void AStreamCarryableItem::PlaceInHand()
{
	//맞출 부분이 옮겨 간 만큼 메시 전체를 함께 옮김
	const FTransform Grip = GetGripPose();
	const FTransform Pose = GetHeldPose() * Grip.Inverse() * BlendMove(Grip);
	SetActorRelativeLocation(Pose.GetLocation());
	SetActorRelativeRotation(Pose.GetRotation());
}

void AStreamCarryableItem::UpdateLeave(float DeltaSeconds)
{
	MoveAlpha = FMath::Min(MoveAlpha + DeltaSeconds / LeaveTime, 1.f);
	const FTransform Pose = MeshFromGrip * (bPuttingDown ? BlendPutDown() : BlendMove(MoveTo));
	SetActorLocationAndRotation(Pose.GetLocation(), Pose.GetRotation());

	if (bPuttingDown)
	{
		SetActorScale3D(FMath::Lerp(ScaleFrom, ScaleTo, FMath::SmoothStep(0.f, 1.f, MoveAlpha)));
	}

	if (MoveAlpha >= 1.f && !bWaitAtTarget)
	{
		OnArrived.ExecuteIfBound();
		Destroy();
	}
}

FTransform AStreamCarryableItem::BlendMove(const FTransform& To) const
{
	FTransform Pose;
	Pose.Blend(MoveFrom, To, FMath::SmoothStep(0.f, 1.f, MoveAlpha));
	return Pose;
}

FTransform AStreamCarryableItem::BlendPutDown() const
{
	const FVector Lift(0., 0., PutDownLift);
	const float Carry = FMath::SmoothStep(0.f, PutDownCarryEnd, MoveAlpha);
	const float Lower = FMath::SmoothStep(PutDownLowerStart, 1.f, MoveAlpha);
	const FVector Location = FMath::Lerp(MoveFrom.GetLocation(), MoveTo.GetLocation() + Lift, Carry) - Lift * Lower;
	return FTransform(FQuat::Slerp(MoveFrom.GetRotation(), MoveTo.GetRotation(), Carry), Location);
}

FTransform AStreamCarryableItem::GetHeldPose() const
{
	return FTransform(HeldRotation, -HeldRotation.RotateVector(GetScaledLocalBounds().GetCenter()));
}

FBox AStreamCarryableItem::GetScaledLocalBounds() const
{
	const UStaticMesh* StaticMesh = Mesh->GetStaticMesh();

	if (!StaticMesh)
	{
		return FBox(FVector::ZeroVector, FVector::ZeroVector);
	}

	return StaticMesh->GetBoundingBox().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, GetActorScale3D()));
}
