//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Campfire/FireStarterComponent.h"
#include "Camera/CameraComponent.h"
#include "Channel/AccentLight.h"
#include "Channel/Campfire/CampfireStation.h"
#include "Channel/MaterialRefillComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "Interaction/InteractionComponent.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogFireStarterComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogFireStarterComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//이만큼 들었을 때부터 불을 켬
	constexpr float JetRaise = 0.7f;

	//불줄기가 켜지고 꺼지는 빠르기 (1초에 바뀌는 세기)
	constexpr float JetSpeed = 9.f;
}

UFireStarterComponent::UFireStarterComponent()
{
	//토치를 든 동안에만 켬
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UFireStarterComponent::BeginPlay()
{
	Super::BeginPlay();

	Torch = MakePart(TorchMesh);
	JetPart = MakePart(JetMesh);
	JetPart->AttachToComponent(Torch, FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	JetLight = NewObject<UPointLightComponent>(GetOwner());
	JetLight->SetupAttachment(Torch);
	JetLight->SetRelativeLocation(FVector(12., 0., 0.));
	FAccentLight::InitLight(*JetLight);
	JetLight->LightColor = FColor(150, 180, 255);
	JetLight->AttenuationRadius = 140.f;
	//잠깐 켜는 작은 불빛이라 간접광과 안개에는 넣지 않음
	JetLight->IndirectLightingIntensity = 0.f;
	JetLight->VolumetricScatteringIntensity = 0.f;
	JetLight->SetVisibility(false);
	JetLight->RegisterComponent();
}

void UFireStarterComponent::Advance(float DeltaTime, bool bCanIgnite)
{
	const float Progress = bCanIgnite ? GetHoldProgress() : 0.f;
	const bool bHeld = Progress > 0.f;

	if (!bHeld && Raise <= 0.f && Jet <= 0.f && Catch <= 0.f)
	{
		return;
	}

	Raise = FMath::FInterpConstantTo(Raise, bHeld ? 1.f : 0.f, DeltaTime, 1.f / (bHeld ? RaiseTime : LowerTime));
	Jet = FMath::FInterpConstantTo(Jet, bHeld && Raise >= JetRaise ? 1.f : 0.f, DeltaTime, JetSpeed);

	//불줄기가 닿은 뒤부터 누른 정도를 따라 옮겨붙음
	const float Start = FMath::Min(RaiseTime / HoldTime, 0.9f);
	const float Target = FMath::SmoothStep(Start, 1.f, Progress);
	Catch = Target > Catch ? Target : FMath::FInterpConstantTo(Catch, Target, DeltaTime, 1.f / FadeTime);

	//다 내렸으면 여기서 감추고, 든 동안의 자세는 카메라가 움직인 뒤에 맞춤
	if (Raise > 0.f)
	{
		SetComponentTickEnabled(true);
	}
	else
	{
		ShowTorch();
	}
}

void UFireStarterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ShowTorch();
}

void UFireStarterComponent::Clear()
{
	Raise = 0.f;
	Jet = 0.f;
	Catch = 0.f;
	ShowTorch();
}

void UFireStarterComponent::ShowTorch()
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	UCameraComponent* Camera = Raise > 0.f && Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	const bool bLit = Camera && Jet > 0.01f;
	Torch->SetVisibility(Camera != nullptr);
	JetPart->SetVisibility(bLit);
	JetLight->SetVisibility(bLit);

	if (!Camera)
	{
		SetComponentTickEnabled(false);
		return;
	}

	if (Torch->GetAttachParent() != Camera)
	{
		Torch->AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	//끝 자세는 화로에 고정되어 있어 시점을 돌려도 장작을 겨눔
	FTransform Pose;
	Pose.Blend(StowedPose, GetTouchPose(Camera->GetComponentTransform()), FMath::SmoothStep(0.f, 1.f, Raise));
	Torch->SetRelativeTransform(Pose);

	if (bLit)
	{
		//불이 켜지며 앞으로 뻗음
		JetPart->SetRelativeScale3D(FVector(Jet, FMath::Lerp(0.6f, 1.f, Jet), FMath::Lerp(0.6f, 1.f, Jet)));
		JetPart->SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, Jet);
		JetLight->SetIntensity(JetLightIntensity * GetStation()->GetLightPhaseScale() * Jet);
	}
}

FTransform UFireStarterComponent::GetTouchPose(const FTransform& Camera) const
{
	const FVector ToFire = (GetComponentLocation() - Camera.GetLocation()).GetSafeNormal2D();
	const FQuat Rotation = FRotator(TouchPitch, ToFire.Rotation().Yaw + TouchYaw, 0.).Quaternion();
	//불 자리가 커진 단계에서는 그만큼 물러남
	const double Distance = TouchDistance * GetComponentScale().X;
	return FTransform(Rotation, GetComponentLocation() - Rotation.GetForwardVector() * Distance).GetRelativeTransform(Camera);
}

UStaticMeshComponent* UFireStarterComponent::MakePart(UStaticMesh* Mesh) const
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	//몸이 보이지 않아 손에 든 것의 그림자만 떠다니는 것 방지
	Part->SetCastShadow(false);
	Part->SetVisibility(false);
	Part->RegisterComponent();
	return Part;
}

const ACampfireStation* UFireStarterComponent::GetStation() const
{
	return CastChecked<ACampfireStation>(GetOwner());
}

AStreamPlayerCharacter* UFireStarterComponent::GetFreePlayer() const
{
	const AStreamPlayerController* Controller = Cast<AStreamPlayerController>(GetWorld()->GetFirstPlayerController());
	AStreamPlayerCharacter* Player = Controller ? Controller->GetPawn<AStreamPlayerCharacter>() : nullptr;
	return Player && !Controller->IsScreenOpen() && !Player->GetCarryComponent()->IsCarrying() ? Player : nullptr;
}

float UFireStarterComponent::GetHoldProgress() const
{
	const AStreamPlayerCharacter* Player = GetFreePlayer();
	const UInteractionComponent* Interaction = Player ? Player->GetInteractionComponent() : nullptr;
	const UMaterialRefillComponent* Target = Interaction ? Cast<UMaterialRefillComponent>(Interaction->GetFocusedTarget()) : nullptr;
	return Target && Target->GetOwner() == GetOwner() ? Interaction->GetHoldProgress() : 0.f;
}

void UFireStarterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//카메라에 붙어 있을 수 있어 함께 사라지지 않음
	for (UStaticMeshComponent* Part : { Torch.Get(), JetPart.Get() })
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}

	if (JetLight)
	{
		JetLight->DestroyComponent();
	}

	Super::EndPlay(EndPlayReason);
}
