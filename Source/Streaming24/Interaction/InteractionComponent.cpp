// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/InteractionComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Interaction/StreamInteractable.h"
#include "Player/StreamPlayerCharacter.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogInteractionComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogInteractionComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<AStreamPlayerCharacter>(GetOwner());

	if (!OwnerCharacter)
	{
		DEBUG_LOG(TEXT("소유자가 AStreamPlayerCharacter가 아님: %s"), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
	}
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateFocus();
	UpdateHold(DeltaTime);
}

void UInteractionComponent::BeginInteract()
{
	if (!CanInteractNow())
	{
		return;
	}

	if (FocusedHoldTime == 0.f)
	{
		ExecuteInteract();
		return;
	}

	bHolding = true;
	HoldElapsed = 0.f;
	bExecuteOnRelease = IStreamInteractable::Execute_ExecutesOnRelease(FocusedTarget.Get(), OwnerCharacter);
}

void UInteractionComponent::EndInteract()
{
	const bool bExecute = IsReadyToRelease();
	CancelHold();

	if (bExecute)
	{
		ExecuteInteract();
	}
}

float UInteractionComponent::GetHoldProgress() const
{
	return bHolding && FocusedHoldTime > 0.f ? FMath::Clamp(HoldElapsed / FocusedHoldTime, 0.f, 1.f) : 0.f;
}

UObject* UInteractionComponent::FindTarget() const
{
	FVector ViewLocation;
	FRotator ViewRotation;
	OwnerCharacter->GetActorEyesViewPoint(ViewLocation, ViewRotation);

	const FCollisionQueryParams Params(SCENE_QUERY_STAT(StreamInteraction), false, OwnerCharacter);
	FHitResult Hit;
	FVector TraceEnd = ViewLocation + ViewRotation.Vector() * TraceDistance;

	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, Params))
	{
		if (UObject* Target = ResolveInteractable(Hit.GetActor(), Hit.GetComponent()))
		{
			return Target;
		}

		TraceEnd = Hit.ImpactPoint;
	}

	return FindTargetNearAim(ViewLocation, TraceEnd, Params);
}

UObject* UInteractionComponent::FindTargetNearAim(const FVector& Start, const FVector& End, const FCollisionQueryParams& Params) const
{
	const FVector Segment = End - Start;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(AimAssistRadius, Segment.Size() * 0.5f + AimAssistRadius);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByChannel(Overlaps, (Start + End) * 0.5f, FRotationMatrix::MakeFromZ(Segment).ToQuat(), ECC_Visibility, Shape, Params);

	UObject* BestTarget = nullptr;
	float BestDistance = TNumericLimits<float>::Max();

	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Component = Overlap.GetComponent();
		UObject* Target = Component ? ResolveInteractable(Overlap.GetActor(), Overlap.GetComponent()) : nullptr;

		if (!Target)
		{
			continue;
		}

		const FVector Center = Component->Bounds.Origin;
		const float Distance = FMath::PointDistToSegment(Center, Start, End);

		if (Distance >= BestDistance)
		{
			continue;
		}

		//벽이나 가구에 가려진 대상 제외
		FHitResult Blocker;

		if (GetWorld()->LineTraceSingleByChannel(Blocker, Start, Center, ECC_Visibility, Params)
			&& (Target == Overlap.GetActor() ? Blocker.GetActor() != Target : Blocker.GetComponent() != Component))
		{
			continue;
		}

		BestTarget = Target;
		BestDistance = Distance;
	}

	return BestTarget;
}

UObject* UInteractionComponent::ResolveInteractable(AActor* Actor, UActorComponent* Component) const
{
	//한 액터에 상호작용 지점이 여럿일 수 있어 컴포넌트를 액터보다 먼저 확인
	UObject* const Candidates[] = { Component, Actor };

	for (UObject* Candidate : Candidates)
	{
		if (Candidate && Candidate->Implements<UStreamInteractable>() && IStreamInteractable::Execute_CanInteract(Candidate, OwnerCharacter))
		{
			return Candidate;
		}
	}

	return nullptr;
}

void UInteractionComponent::UpdateFocus()
{
	UObject* NewTarget = FindTarget();
	const FText NewPrompt = NewTarget ? IStreamInteractable::Execute_GetInteractionPrompt(NewTarget, OwnerCharacter) : FText::GetEmpty();
	const FText NewStatus = NewTarget ? IStreamInteractable::Execute_GetInteractionStatus(NewTarget, OwnerCharacter) : FText::GetEmpty();
	const FText NewBlockReason = NewTarget ? IStreamInteractable::Execute_GetInteractionBlockReason(NewTarget, OwnerCharacter) : FText::GetEmpty();
	const float NewHoldTime = NewTarget ? IStreamInteractable::Execute_GetInteractionHoldTime(NewTarget, OwnerCharacter) : 0.f;
	const FName NewSubject = NewTarget ? IStreamInteractable::Execute_GetInteractionSubject(NewTarget, OwnerCharacter) : FName();

	//파괴된 대상과 nullptr을 구분해야 프롬프트 숨김 알림이 빠지지 않음
	const bool bTargetChanged = !FocusedTarget.HasSameIndexAndSerialNumber(TWeakObjectPtr<UObject>(NewTarget));

	//같은 대상이라도 할 일이 바뀌면 처음부터 다시 눌러야 함. 문구와 상태는 누르는 중에도 바뀔 수 있어 비교하지 않음
	const bool bBlockChanged = NewBlockReason.IsEmpty() != FocusedBlockReason.IsEmpty();
	const bool bActionChanged = bTargetChanged || bBlockChanged || NewHoldTime != FocusedHoldTime || NewSubject != FocusedSubject;

	if (!bActionChanged && NewPrompt.EqualTo(FocusedPrompt) && NewStatus.EqualTo(FocusedStatus) && NewBlockReason.EqualTo(FocusedBlockReason))
	{
		return;
	}

	if (bActionChanged)
	{
		CancelHold();
	}

	FocusedTarget = NewTarget;
	FocusedPrompt = NewPrompt;
	FocusedStatus = NewStatus;
	FocusedBlockReason = NewBlockReason;
	FocusedHoldTime = NewHoldTime;
	FocusedSubject = NewSubject;

	OnFocusChanged.Broadcast(NewTarget, NewPrompt, NewStatus, NewHoldTime, NewBlockReason);
}

void UInteractionComponent::UpdateHold(float DeltaTime)
{
	if (!bHolding)
	{
		return;
	}

	HoldElapsed += DeltaTime;

	if (HoldElapsed < FocusedHoldTime || bExecuteOnRelease)
	{
		OnHoldProgress.Broadcast(GetHoldProgress());
		return;
	}

	CancelHold();
	ExecuteInteract();
}

void UInteractionComponent::CancelHold()
{
	if (!bHolding)
	{
		return;
	}

	bHolding = false;
	HoldElapsed = 0.f;
	OnHoldProgress.Broadcast(0.f);
}

void UInteractionComponent::ExecuteInteract()
{
	UObject* Target = FocusedTarget.Get();

	//포커스 갱신 이후 대상 상태가 바뀌었을 수 있어 실행 직전 재확인
	if (Target && IStreamInteractable::Execute_CanInteract(Target, OwnerCharacter)
		&& IStreamInteractable::Execute_GetInteractionBlockReason(Target, OwnerCharacter).IsEmpty()
		&& IStreamInteractable::Execute_GetInteractionHoldTime(Target, OwnerCharacter) == FocusedHoldTime
		&& IStreamInteractable::Execute_GetInteractionSubject(Target, OwnerCharacter) == FocusedSubject)
	{
		DEBUG_LOG(TEXT("상호작용 실행: %s"), *GetNameSafe(Target));
		IStreamInteractable::Execute_Interact(Target, OwnerCharacter);
	}
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelHold();

	Super::EndPlay(EndPlayReason);
}
