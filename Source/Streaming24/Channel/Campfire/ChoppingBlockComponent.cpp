//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Campfire/ChoppingBlockComponent.h"
#include "Camera/CameraComponent.h"
#include "Channel/Campfire/CampfireStation.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/StockDisplayComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/FirewoodBlockDefinition.h"
#include "Data/FirewoodDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamAction.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "Sound/SoundBase.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChoppingBlock, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChoppingBlock, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ChoppingBlock"

namespace
{
	FText MakeNoRoomText(const UFirewoodBlockDefinition& Block)
	{
		return FText::Format(LOCTEXT("NoRoom", "{0} 보관함이 가득 찼습니다"), Block.Firewood ? Block.Firewood->DisplayName : FText::GetEmpty());
	}

	//금이 간 자리가 벌어져 보이는 각도 (한쪽)
	constexpr float CrackTilt = 1.6f;

	//갈라진 반쪽이 서는 자리 (토막 반지름 기준). 서로 닿지 않게 FWoodChop::HalfCenter보다 조금 더 벌림
	constexpr double HalfSpread = 1.08;

	//반원의 무게중심이 자른 면에서 떨어진 거리 (반지름 기준)
	constexpr double HalfCentroid = 0.42;

	constexpr float SplitMoveTime = 0.22f;
	constexpr float DropMoveTime = 0.42f;

	//갈라지지 않은 타격에서 날이 박히는 깊이
	constexpr double CrackDepth = 3.;

	//도끼가 평소 자세와 치켜든 자세를 따라가는 속도
	constexpr float AxeFollowSpeed = 14.f;

	//Direction 쪽으로 넘어지는 회전
	FQuat TiltToward(const FVector& Direction, float Degrees)
	{
		return FQuat(FVector::CrossProduct(FVector::UpVector, Direction.GetSafeNormal2D()), FMath::DegreesToRadians(Degrees));
	}
}

UChoppingBlockComponent::UChoppingBlockComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	InitBoxExtent(FVector(30., 30., 38.));

	//조준만 받는 영역
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CanCharacterStepUpOn = ECB_No;
}

void UChoppingBlockComponent::BeginPlay()
{
	Super::BeginPlay();

	WholePiece = MakePiece();
	Halves.SetNum(2);
	Quarters.SetNum(UFirewoodBlockDefinition::PieceCount);

	for (FChopPieceMove& Piece : Halves)
	{
		Piece.Mesh = MakePiece();
	}

	for (FChopPieceMove& Piece : Quarters)
	{
		Piece.Mesh = MakePiece();
	}

	Axe = MakePiece();
	Axe->SetStaticMesh(AxeMesh);
	//몸이 보이지 않아 도끼 그림자만 떠다니는 것 방지
	Axe->SetCastShadow(false);
}

void UChoppingBlockComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateSwing(DeltaTime);
	UpdateAxe(DeltaTime);
	UpdatePieces(DeltaTime);
}

bool UChoppingBlockComponent::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const ACampfireStation* Station = GetStation();

	if (!Interactor || !Station || !Station->CanOperate())
	{
		return false;
	}

	//절단목을 올리거나 빈손으로 패는 곳. 할 수 없을 때도 이유를 프롬프트로 보여 줌
	return !Interactor->GetCarryComponent()->IsCarrying() || GetCarriedBlock(Interactor);
}

FText UChoppingBlockComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (!Interactor)
	{
		return FText::GetEmpty();
	}

	if (GetCarriedBlock(Interactor))
	{
		return LOCTEXT("Place", "절단목 올리기");
	}

	if (CanTakeBack())
	{
		return FText::Format(LOCTEXT("TakeBack", "{0} 들기"), Block->DisplayName);
	}

	return Interactor->GetInteractionComponent()->IsReadyToRelease() ? LOCTEXT("Strike", "내려치기") : LOCTEXT("Raise", "도끼 들기");
}

FText UChoppingBlockComponent::GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	//도끼 대신 절단목을 들게 되는 까닭. 되풀이하는 패기에서는 가운데를 비워 둠
	return CanTakeBack() && !GetCarriedBlock(Interactor) ? MakeNoRoomText(*Block) : FText::GetEmpty();
}

FText UChoppingBlockComponent::GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const ACampfireStation* Station = GetStation();

	if (!Station || !Interactor)
	{
		return FText::GetEmpty();
	}

	const AChannelMaterialItem* Item = GetCarriedBlock(Interactor);

	//장작이 날아가는 동안에도 안내가 사라졌다 나타나지 않게 대상으로 남김
	if (IsCollecting())
	{
		return Item ? LOCTEXT("Collecting", "장작을 옮기는 중입니다") : LOCTEXT("NeedBlock", "절단목을 올려 주세요");
	}

	if (Block && Item)
	{
		return LOCTEXT("Occupied", "그루터기에 이미 절단목이 있습니다");
	}

	const UFirewoodBlockDefinition* Target = Block ? Block.Get() : Item ? Cast<UFirewoodBlockDefinition>(Item->GetMaterial()) : nullptr;

	if (!Target)
	{
		return LOCTEXT("NeedBlock", "절단목을 올려 주세요");
	}

	//가득 차도 그루터기에 있는 절단목은 다시 들 수 있음
	if (CanTakeBack() || Station->HasRoomForPieces(*Target))
	{
		return FText::GetEmpty();
	}

	return MakeNoRoomText(*Target);
}

float UChoppingBlockComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return GetCarriedBlock(Interactor) || CanTakeBack() ? StreamInteraction::Press : RaiseTime;
}

bool UChoppingBlockComponent::ExecutesOnRelease_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return Block && !CanTakeBack();
}

FName UChoppingBlockComponent::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (GetCarriedBlock(Interactor))
	{
		return StreamAction::PlaceBlock;
	}

	return CanTakeBack() ? StreamAction::TakeOutBlock : UFirewoodBlockDefinition::ChopActionName;
}

void UChoppingBlockComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	if (CanTakeBack())
	{
		TakeBack(*Interactor);
		return;
	}

	if (Block)
	{
		if (!IsSwinging())
		{
			StartSwing(*Interactor);
		}

		return;
	}

	if (AChannelMaterialItem* Item = GetCarriedBlock(Interactor))
	{
		//꺼낸 절단목은 재고에 포함되어 있으므로 물체만 그루터기로 보냄
		PlaceBlock(*CastChecked<UFirewoodBlockDefinition>(Item->GetMaterial()), Interactor->GetViewRotation().Yaw);
		Item->OnArrived.BindUObject(this, &UChoppingBlockComponent::LandBlock);
		Item->LeaveHand(FTransform(GetFrameRotation()) * GetComponentTransform());
		GetStation()->RecordAction(StreamAction::PlaceBlock);
	}
}

int32 UChoppingBlockComponent::GetFlyingCount(const UChannelMaterialDefinition& Firewood) const
{
	if (FlyingFirewood != &Firewood)
	{
		return 0;
	}

	int32 Count = 0;

	for (const FChopPieceMove& Piece : Quarters)
	{
		Count += Piece.Mesh && Piece.Mesh->IsVisible() ? 1 : 0;
	}

	return Count;
}

void UChoppingBlockComponent::Clear()
{
	Block = nullptr;
	FlyingFirewood = nullptr;
	SwingElapsed = -1.f;
	CollectCountdown = -1.f;

	if (WholePiece)
	{
		WholePiece->SetVisibility(false);
	}

	for (TArray<FChopPieceMove>* Pieces : { &Halves, &Quarters })
	{
		for (FChopPieceMove& Piece : *Pieces)
		{
			Piece.Duration = 0.f;
			Piece.Mesh->SetVisibility(false);
		}
	}
}

ACampfireStation* UChoppingBlockComponent::GetStation() const
{
	return Cast<ACampfireStation>(GetOwner());
}

AChannelMaterialItem* UChoppingBlockComponent::GetCarriedBlock(const AStreamPlayerCharacter* Interactor) const
{
	AChannelMaterialItem* Item = Interactor ? Cast<AChannelMaterialItem>(Interactor->GetCarryComponent()->GetCarriedItem()) : nullptr;
	return Item && Item->GetStation() == GetStation() && Cast<UFirewoodBlockDefinition>(Item->GetMaterial()) ? Item : nullptr;
}

double UChoppingBlockComponent::GetBlockRadius() const
{
	return Block && Block->BlockMesh ? FMath::Max(Block->BlockMesh->GetBoundingBox().GetExtent().X, 1.) : 13.;
}

double UChoppingBlockComponent::GetBlockHeight() const
{
	return Block && Block->BlockMesh ? Block->BlockMesh->GetBoundingBox().Max.Z : 35.;
}

bool UChoppingBlockComponent::CanTakeBack() const
{
	const ACampfireStation* Station = GetStation();
	return Block && Station && !IsSwinging() && !IsCollecting() && !Station->HasRoomForPieces(*Block);
}

void UChoppingBlockComponent::TakeBack(AStreamPlayerCharacter& Interactor)
{
	const UFirewoodBlockDefinition* Taken = Block;
	const FTransform From = FTransform(GetFrameRotation()) * GetComponentTransform();
	//그루터기에 있는 동안은 꺼낼 수 있는 재고에서 빠지므로 먼저 비움. 패다 만 것도 온전한 절단목으로 돌아감
	Clear();
	AChannelMaterialItem* Item = GetStation()->TakeOutMaterial(*Taken, From);

	if (Item && !Interactor.GetCarryComponent()->PickUp(Item))
	{
		Item->Destroy();
	}
}

void UChoppingBlockComponent::PlaceBlock(const UFirewoodBlockDefinition& NewBlock, float Yaw)
{
	Clear();
	Block = &NewBlock;
	Chop = FWoodChop(NewBlock.ExtraHits);
	FrameYaw = Yaw;
	bLanded = false;
}

void UChoppingBlockComponent::LandBlock()
{
	//오는 사이에 도로 들거나 치웠으면 놓을 것이 없음
	if (Block)
	{
		bLanded = true;
		ShowPieces();
		PlaySound(StrikeSound, 0.35f);
	}
}

void UChoppingBlockComponent::StartSwing(const AStreamPlayerCharacter& Interactor)
{
	FVector ViewLocation;
	FRotator ViewRotation;
	Interactor.GetActorEyesViewPoint(ViewLocation, ViewRotation);

	//아직 갈라지지 않았으면 지금 치는 방향으로 갈라짐
	const bool bFrameFixed = Chop.IsHalved() || Chop.IsBlockCracked();
	SwingYaw = bFrameFixed ? FrameYaw : ViewRotation.Yaw;

	const FVector Surface = GetComponentLocation();
	const double Top = Surface.Z + GetBlockHeight();
	const FVector View = ViewRotation.Vector();
	const double Radius = GetBlockRadius();

	//서 있는 나무의 윗면과 시선이 만나는 곳. 거의 수평으로 보고 있으면 나무 너머를 친 것으로 봄
	FVector Hit = Surface + ViewRotation.Vector().GetSafeNormal2D() * Radius * 3.;

	if (View.Z < -0.05 && ViewLocation.Z > Top)
	{
		Hit = ViewLocation + View * ((Top - ViewLocation.Z) / View.Z);
	}

	const FVector Offset = FRotator(0., SwingYaw, 0.).UnrotateVector(Hit - Surface);
	SwingAim = FVector2D(Offset.Y, Offset.X) / Radius;

	//결과에 따라 날이 멈추는 높이가 다르므로 사본으로 미리 확인
	FWoodChop Trial = Chop;
	const EWoodChopResult Result = Trial.Strike(SwingAim).Result;
	const FVector Reach = (Hit - Surface).GetClampedToMaxSize2D(Radius * 2.);
	SwingImpactHeight = Result == EWoodChopResult::Missed ? Surface.Z : Top;
	const double StopHeight = Result == EWoodChopResult::Cracked ? Top - CrackDepth : Surface.Z;
	SwingTarget = FVector(Surface.X + Reach.X, Surface.Y + Reach.Y, StopHeight);

	//자루는 플레이어 쪽으로 눕고 날은 아래를 향함
	const FVector Away = (SwingTarget - ViewLocation).GetSafeNormal2D();
	SwingRotation = FRotationMatrix::MakeFromXZ(FVector::DownVector, (Away - FVector::UpVector * 0.12).GetSafeNormal()).ToQuat();
	SwingElapsed = 0.f;
	bImpactDone = false;
}

void UChoppingBlockComponent::Impact()
{
	bImpactDone = true;

	if (!Block)
	{
		return;
	}

	const FWoodChopStrike Strike = Chop.Strike(SwingAim);
	DEBUG_LOG(TEXT("내려치기: %s (%.2f, %.2f), 결과 %d, 반쪽 %d"), *Block->MaterialId.ToString(), SwingAim.X, SwingAim.Y, static_cast<int32>(Strike.Result), Strike.Half);

	switch (Strike.Result)
	{
	case EWoodChopResult::Missed:
		PlaySound(StrikeSound, 0.6f);
		return;
	case EWoodChopResult::Cracked:
		PlaySound(StrikeSound);

		if (!Chop.IsHalved())
		{
			FrameYaw = SwingYaw;
		}

		ShowPieces();
		return;
	case EWoodChopResult::Halved:
		PlaySound(SplitSound);
		FrameYaw = SwingYaw;
		SplitBlock();
		return;
	case EWoodChopResult::Quartered:
		PlaySound(SplitSound);
		SplitHalf(Strike.Half);
		break;
	}

	ACampfireStation* Station = GetStation();

	if (Chop.IsFinished() && Station && Station->FinishBlock(*Block))
	{
		FlyingFirewood = Block->Firewood;
		CollectCountdown = CollectDelay;
	}
}

void UChoppingBlockComponent::ShowPieces()
{
	if (!Block)
	{
		return;
	}

	const FQuat Frame = GetFrameRotation();

	if (!Chop.IsHalved())
	{
		const bool bCracked = Chop.IsBlockCracked();

		if (!bCracked)
		{
			ShowPiece(*WholePiece, Block->BlockMesh, FTransform(Frame));
			return;
		}

		//반쪽 둘을 붙여 세우고 위쪽만 살짝 벌려 금으로 보이게 함
		WholePiece->SetVisibility(false);

		for (int32 Half = 0; Half < 2; ++Half)
		{
			const FQuat Yaw(FVector::UpVector, Half == 0 ? PI : 0.);
			const FQuat Tilt = TiltToward(Half == 0 ? -FVector::RightVector : FVector::RightVector, CrackTilt);
			ShowPiece(*Halves[Half].Mesh, Block->HalfMesh, FTransform(Frame * Tilt * Yaw));
		}

		return;
	}

	for (int32 Half = 0; Half < 2; ++Half)
	{
		if (Chop.IsHalfDone(Half) || !Chop.IsHalfCracked(Half))
		{
			continue;
		}

		const FTransform HalfPose = GetHalfPose(Half);
		Halves[Half].Duration = 0.f;
		Halves[Half].Mesh->SetVisibility(false);

		for (int32 Side = 0; Side < 2; ++Side)
		{
			ShowPiece(*Quarters[Half * 2 + Side].Mesh, Block->QuarterMesh, GetQuarterPose(HalfPose, Side, CrackTilt));
		}
	}
}

void UChoppingBlockComponent::SplitBlock()
{
	WholePiece->SetVisibility(false);
	const FQuat Frame = GetFrameRotation();

	for (int32 Half = 0; Half < 2; ++Half)
	{
		ShowPiece(*Halves[Half].Mesh, Block->HalfMesh, FTransform(Frame * FQuat(FVector::UpVector, Half == 0 ? PI : 0.)));
		MovePiece(Halves[Half], GetHalfPose(Half), SplitMoveTime, 3.f);
	}
}

void UChoppingBlockComponent::SplitHalf(int32 Half)
{
	const FTransform HalfPose = GetHalfPose(Half);
	Halves[Half].Duration = 0.f;
	Halves[Half].Mesh->SetVisibility(false);

	const FQuat Frame = GetFrameRotation();
	const FVector Outward = Frame.RotateVector(Half == 0 ? -FVector::RightVector : FVector::RightVector);
	const FVector Forward = Frame.GetForwardVector();

	for (int32 Side = 0; Side < 2; ++Side)
	{
		FChopPieceMove& Piece = Quarters[Half * 2 + Side];
		const FTransform Standing = GetQuarterPose(HalfPose, Side, 0.f);
		ShowPiece(*Piece.Mesh, Block->QuarterMesh, Standing);

		//앞뒤로 나뉘어 그루터기 옆 땅에 누움
		const double Along = Side == 0 ? -1. : 1.;
		const FVector Direction = (Outward + Forward * Along * 0.35).GetSafeNormal();
		const FQuat Lying = TiltToward(Direction, 90.f) * Standing.GetRotation();
		FVector Location = Outward * DropDistance + Forward * Along * GetBlockRadius() * 1.1;

		//누운 조각의 가장 낮은 곳이 땅에 닿는 높이
		const FBox LyingBox = Block->QuarterMesh ? Block->QuarterMesh->GetBoundingBox().TransformBy(FTransform(Lying)) : FBox(FVector::ZeroVector, FVector::ZeroVector);
		Location.Z = -SurfaceHeight - LyingBox.Min.Z;
		MovePiece(Piece, FTransform(Lying, Location), DropMoveTime, 14.f);
	}
}

void UChoppingBlockComponent::StartCollecting()
{
	Block = nullptr;
	const TInlineComponentArray<UStockDisplayComponent*> Displays(GetOwner());
	UStockDisplayComponent* const* Display = Displays.FindByPredicate([this](const UStockDisplayComponent* Candidate) { return Candidate->GetMaterialDefinition() == FlyingFirewood; });
	const FTransform& ToWorld = GetComponentTransform();

	for (int32 Index = 0; Index < Quarters.Num(); ++Index)
	{
		FTransform Target = Quarters[Index].To;

		if (Display)
		{
			//조각은 세로(+Z, 원점 밑면), 보관함 자리는 눕힌 장작(+X, 원점 가운데) 기준이라 눕혀서 가운데를 맞춤
			const FQuat Lay = FQuat::FindBetweenNormals(FVector::UpVector, FVector::ForwardVector);
			const UStaticMesh* Mesh = Quarters[Index].Mesh->GetStaticMesh();
			const FVector Center = Mesh ? Mesh->GetBoundingBox().GetCenter() : FVector::ZeroVector;
			Target = (FTransform(Lay, -Lay.RotateVector(Center)) * (*Display)->GetNextSlotTransform(Index)).GetRelativeTransform(ToWorld);
			Target.SetScale3D(FVector::OneVector);
		}

		MovePiece(Quarters[Index], Target, CollectTime, CollectArcHeight, Index * 0.12f, CollectTravelEnd);
	}
}

void UChoppingBlockComponent::UpdateSwing(float DeltaTime)
{
	if (!IsSwinging())
	{
		return;
	}

	SwingElapsed += DeltaTime;

	//도끼를 볼 플레이어가 없어도 결과는 반영
	if (!bImpactDone && SwingElapsed >= SwingTime)
	{
		Impact();
	}

	if (SwingElapsed >= SwingTime + StickTime)
	{
		SwingElapsed = -1.f;
	}
}

void UChoppingBlockComponent::UpdateAxe(float DeltaTime)
{
	if (!Block && !IsSwinging())
	{
		Axe->SetVisibility(false);
		return;
	}

	const AStreamPlayerController* Controller = Cast<AStreamPlayerController>(GetWorld()->GetFirstPlayerController());
	const AStreamPlayerCharacter* Player = Controller ? Controller->GetPawn<AStreamPlayerCharacter>() : nullptr;
	UCameraComponent* Camera = Player ? Player->FindComponentByClass<UCameraComponent>() : nullptr;

	const bool bNear = Player && FVector::Dist2D(Player->GetActorLocation(), GetComponentLocation()) <= AxeRange;
	const bool bWanted = Camera && bNear && (IsSwinging() || (Block && bLanded && !IsCollecting() && !CanTakeBack())) && !Player->GetCarryComponent()->IsCarrying() && !Controller->IsScreenOpen();

	if (!bWanted)
	{
		Axe->SetVisibility(false);
		return;
	}

	if (Axe->GetAttachParent() != Camera)
	{
		Axe->AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	if (!Axe->IsVisible())
	{
		//아래에서 올라오며 손에 잡힘
		FTransform Start = AxeIdle;
		Start.AddToTranslation(FVector(0., 0., -45.));
		Axe->SetRelativeTransform(Start);
		Axe->SetVisibility(true);
	}

	if (IsSwinging())
	{
		//끝 자세는 월드에 고정되어 있어 치는 동안 시점을 돌려도 맞은 자리에 박혀 있음
		const FTransform Struck(SwingRotation, SwingTarget - SwingRotation.RotateVector(AxeEdge));
		const float Alpha = FMath::Square(FMath::Clamp(SwingElapsed / SwingTime, 0.f, 1.f));
		FTransform Pose;
		Pose.Blend(AxeRaised, Struck.GetRelativeTransform(Camera->GetComponentTransform()), Alpha);
		Axe->SetRelativeTransform(Pose);

		if (!bImpactDone && Axe->GetComponentTransform().TransformPosition(AxeEdge).Z <= SwingImpactHeight)
		{
			Impact();
		}

		return;
	}

	const UInteractionComponent* Interaction = Player->GetInteractionComponent();
	const float Raise = Interaction->GetFocusedTarget() == this ? Interaction->GetHoldProgress() : 0.f;
	FTransform Target;
	Target.Blend(AxeIdle, AxeRaised, FMath::SmoothStep(0.f, 1.f, Raise));
	FTransform Pose;
	Pose.Blend(Axe->GetRelativeTransform(), Target, FMath::Clamp(DeltaTime * AxeFollowSpeed, 0.f, 1.f));
	Axe->SetRelativeTransform(Pose);
}

void UChoppingBlockComponent::UpdatePieces(float DeltaTime)
{
	for (TArray<FChopPieceMove>* Pieces : { &Halves, &Quarters })
	{
		for (FChopPieceMove& Piece : *Pieces)
		{
			if (Piece.Duration <= 0.f)
			{
				continue;
			}

			Piece.Elapsed += DeltaTime;
			const float Alpha = FMath::Clamp(Piece.Elapsed / Piece.Duration, 0.f, 1.f);
			FTransform Pose;
			Pose.Blend(Piece.From, Piece.To, FMath::Min(Alpha / Piece.TravelEnd, 1.f));
			FVector Location = Pose.GetTranslation();
			Location.Z = FMath::Lerp(Piece.From.GetTranslation().Z, Piece.To.GetTranslation().Z, Alpha) + Piece.ArcHeight * 4.f * Alpha * (1.f - Alpha);
			Pose.SetTranslation(Location);
			Piece.Mesh->SetRelativeTransform(Pose);

			if (Alpha >= 1.f)
			{
				Piece.Duration = 0.f;

				//Block은 옮기기 시작할 때 비움
				if (IsCollecting() && !Block)
				{
					Piece.Mesh->SetVisibility(false);
				}
			}
		}
	}

	if (!IsCollecting())
	{
		return;
	}

	if (CollectCountdown >= 0.f)
	{
		CollectCountdown -= DeltaTime;

		if (CollectCountdown < 0.f)
		{
			StartCollecting();
		}
	}
	else if (GetFlyingCount(*FlyingFirewood) == 0)
	{
		Clear();
	}
}

FQuat UChoppingBlockComponent::GetFrameRotation() const
{
	return GetComponentQuat().Inverse() * FRotator(0., FrameYaw, 0.).Quaternion();
}

FTransform UChoppingBlockComponent::GetHalfPose(int32 Half) const
{
	//자른 면이 플레이어 쪽을 보게 돌려 세움. 다음 타격이 그 면을 가름
	const double Radius = GetBlockRadius();
	const FVector Location((FWoodChop::HalfCenter.Y - HalfCentroid) * Radius, (Half == 0 ? -HalfSpread : HalfSpread) * Radius, 0.);
	const FQuat Frame = GetFrameRotation();
	return FTransform(Frame * FQuat(FVector::UpVector, -HALF_PI), Frame.RotateVector(Location));
}

FTransform UChoppingBlockComponent::GetQuarterPose(const FTransform& HalfPose, int32 Side, float Tilt) const
{
	const FQuat Yaw(FVector::UpVector, Side == 0 ? 0. : HALF_PI);
	const FQuat Lean = TiltToward(Side == 0 ? FVector::ForwardVector : -FVector::ForwardVector, Tilt);
	return FTransform(HalfPose.GetRotation() * Lean * Yaw, HalfPose.GetLocation());
}

UStaticMeshComponent* UChoppingBlockComponent::MakePiece()
{
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner());
	Piece->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Piece->SetupAttachment(this);
	Piece->SetVisibility(false);
	Piece->RegisterComponent();
	return Piece;
}

void UChoppingBlockComponent::ShowPiece(UStaticMeshComponent& Piece, UStaticMesh* PieceMesh, const FTransform& Pose) const
{
	Piece.SetStaticMesh(PieceMesh);
	Piece.EmptyOverrideMaterials();

	//모든 칸이 같은 재질을 쓰는 메시라 수종 재질로 모두 바꿈
	if (Block && Block->BlockMaterial)
	{
		for (int32 Slot = 0; Slot < Piece.GetNumMaterials(); ++Slot)
		{
			Piece.SetMaterial(Slot, Block->BlockMaterial);
		}
	}

	Piece.SetRelativeTransform(Pose);
	Piece.SetVisibility(true);
}

void UChoppingBlockComponent::MovePiece(FChopPieceMove& Piece, const FTransform& To, float Duration, float ArcHeight, float Delay, float TravelEnd) const
{
	Piece.From = Piece.Mesh->GetRelativeTransform();
	Piece.To = To;
	Piece.Elapsed = -Delay;
	Piece.Duration = Duration;
	Piece.ArcHeight = ArcHeight;
	Piece.TravelEnd = TravelEnd;
}

void UChoppingBlockComponent::PlaySound(USoundBase* Sound, float Volume) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetComponentLocation(), Volume);
	}
}

void UChoppingBlockComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//카메라에 붙어 있어 함께 사라지지 않음
	if (Axe)
	{
		Axe->DestroyComponent();
		Axe = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
