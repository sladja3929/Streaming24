//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordItem.h"
#include "Channel/Record/RecordStation.h"
#include "Components/StaticMeshComponent.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordItem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordItem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "RecordItem"

ARecordItem::ARecordItem()
{
	//손에 들고 있는 동안에만 틱을 켬
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	//재킷 앞면(메시 +Y)이 플레이어 쪽으로 비스듬히 보이는 각도
	HeldRotation = FRotator(0.f, 135.f, 0.f);
	PutDownYaw = 90.f;

	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	DiscMesh->SetupAttachment(Mesh);
	DiscMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	DiscMesh->SetVisibility(false);

	BrushMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BrushMesh"));
	BrushMesh->SetupAttachment(DiscMesh);
	BrushMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	BrushMesh->SetVisibility(false);
}

void ARecordItem::InitializeMaterial(AChannelStation& InStation, const UChannelMaterialDefinition& InMaterial)
{
	Super::InitializeMaterial(InStation, InMaterial);

	if (const URecordDefinition* Record = Cast<URecordDefinition>(&InMaterial))
	{
		Mesh->SetMaterial(0, Record->JacketMaterial);
		DiscMesh->SetMaterial(1, Record->LabelMaterial);
	}
}

void ARecordItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float CleanTarget = bCleaning ? 1.f : 0.f;
	const float TurnTarget = bBackSide ? 1.f : 0.f;

	if (CleanAlpha == CleanTarget && TurnAlpha == TurnTarget)
	{
		return;
	}

	CleanAlpha = FMath::FInterpConstantTo(CleanAlpha, CleanTarget, DeltaSeconds, 1.f / MoveTime);
	TurnAlpha = FMath::FInterpConstantTo(TurnAlpha, TurnTarget, DeltaSeconds, 1.f / MoveTime);
	PlaceDisc();
}

void ARecordItem::OnPickedUp()
{
	SetActorTickEnabled(true);
	RefreshLook();
	PlaceDisc();
}

void ARecordItem::OnPutDown()
{
	EndUse();
	CleanAlpha = 0.f;
	SetActorTickEnabled(false);
	RefreshLook();
}

void ARecordItem::SetBackSide(bool bInBackSide)
{
	bBackSide = bInBackSide;
	TurnAlpha = bBackSide ? 1.f : 0.f;
}

void ARecordItem::RefreshLook()
{
	const ARecordStation* RecordStation = GetRecordStation();
	const bool bHeld = IsHeld();

	const bool bHasJacket = !RecordStation || !GetMaterial() || !RecordStation->IsJacketOnStand(*GetMaterial());

	//재킷째 내려놓으면 판은 재킷 안에 있고, 재킷을 세워 둔 판은 맨 판으로 놓임
	Mesh->SetVisibility(bHasJacket);
	DiscMesh->SetVisibility(bHeld || !bHasJacket);

	if (!bHeld)
	{
		//재킷이 서 있을 자리에 같은 방향으로 세움
		const FQuat Upright = FRotationMatrix::MakeFromZX(FVector::YAxisVector, FVector::ZAxisVector).ToQuat();
		const FQuat Side = bBackSide ? FQuat(FVector::XAxisVector, PI) : FQuat::Identity;
		DiscMesh->SetRelativeTransform(FTransform(Upright * Side, FVector(0., 0., GetDiscRadius())));
	}

	RefreshDust();
}

FText ARecordItem::GetHeldHint() const
{
	const ARecordStation* RecordStation = GetRecordStation();

	if (!RecordStation || !GetMaterial())
	{
		return FText::GetEmpty();
	}

	const float Dust = RecordStation->GetDust(*GetMaterial(), bBackSide);
	const FText DustText = Dust <= RecordStation->GetCleanDust() ? LOCTEXT("Clean", "깨끗함") : Dust < 0.5f ? LOCTEXT("SomeDust", "먼지 조금") : LOCTEXT("MuchDust", "먼지 많음");
	return FText::Format(LOCTEXT("Hint", "{0} {1} ({2})   [R] 뒤집기   [F] 누른 채 마우스로 닦기"), GetMaterial()->DisplayName, bBackSide ? LOCTEXT("Back", "뒷면") : LOCTEXT("Front", "앞면"), DustText);
}

void ARecordItem::TurnOver()
{
	bBackSide = !bBackSide;
	RefreshDust();
}

bool ARecordItem::BeginUse()
{
	const ARecordStation* RecordStation = GetRecordStation();

	if (!IsHeld() || !RecordStation || !GetMaterial())
	{
		return false;
	}

	const int32 Side = bBackSide ? 1 : 0;
	const float Dust = RecordStation->GetDust(*GetMaterial(), bBackSide);

	//다 닦은 면도 다시 누르면 처음부터 닦음
	if (!bMaskStarted[Side] || Masks[Side].IsDone())
	{
		bMaskStarted[Side] = true;
		StartDust[Side] = Dust;
		Masks[Side].Reset(GetDiscRadius(), LabelRadius);
	}

	bCleaning = true;
	Brush = FVector2D::ZeroVector;
	BrushMesh->SetVisibility(true);
	PlaceBrush();
	RefreshDust();
	return true;
}

void ARecordItem::MoveUse(const FVector2D& Delta)
{
	ARecordStation* RecordStation = GetRecordStation();

	if (!bCleaning || !RecordStation)
	{
		return;
	}

	const int32 Side = bBackSide ? 1 : 0;
	const FVector2D Previous = Brush;
	Brush = (Brush + Delta * BrushSpeed).GetClampedToMaxSize(GetDiscRadius());
	PlaceBrush();
	const float Wiped = Masks[Side].Wipe(ToDisc(Previous), ToDisc(Brush), BrushRadius);

	if (Wiped <= 0.f)
	{
		return;
	}

	float Dust = RecordStation->GetDust(*GetMaterial(), bBackSide) - StartDust[Side] * Wiped;

	if (Masks[Side].IsDone())
	{
		Masks[Side].MarkAllClean();
		Dust = 0.f;
	}

	RecordStation->SetDust(*GetMaterial(), bBackSide, Dust);
	RefreshDust();
}

void ARecordItem::EndUse()
{
	bCleaning = false;
	BrushMesh->SetVisibility(false);
}

float ARecordItem::GetUseProgress() const
{
	const FRecordCleanMask& Mask = Masks[bBackSide ? 1 : 0];
	return Mask.IsDone() ? 1.f : Mask.GetCleanRatio();
}

ARecordStation* ARecordItem::GetRecordStation() const
{
	return Cast<ARecordStation>(GetStation());
}

bool ARecordItem::IsHeld() const
{
	return GetAttachParentActor() != nullptr;
}

float ARecordItem::GetDiscRadius() const
{
	const UStaticMesh* Disc = DiscMesh->GetStaticMesh();
	return Disc ? Disc->GetBoundingBox().GetExtent().X : 15.f;
}

void ARecordItem::PlaceDisc()
{
	FTransform Disc;
	Disc.Blend(DiscHeld, DiscCleaning, FMath::SmoothStep(0.f, 1.f, CleanAlpha));

	//판의 로컬 X가 화면 위쪽이므로 X축으로 돌리면 책장을 넘기듯 뒤집힘
	Disc.SetRotation(Disc.GetRotation() * FQuat(FVector::XAxisVector, PI * FMath::SmoothStep(0.f, 1.f, TurnAlpha)));

	//재킷이 비스듬히 붙어 있으므로 드는 기준점의 자리를 재킷 기준으로 바꿈
	DiscMesh->SetRelativeTransform(Disc.GetRelativeTransform(Mesh->GetRelativeTransform()));
}

void ARecordItem::PlaceBrush()
{
	const UStaticMesh* Disc = DiscMesh->GetStaticMesh();
	const FBox Bounds = Disc ? Disc->GetBoundingBox() : FBox(FVector::ZeroVector, FVector::ZeroVector);
	const FQuat Facing = bBackSide ? FQuat(FVector::XAxisVector, PI) : FQuat::Identity;
	BrushMesh->SetRelativeLocationAndRotation(FVector(ToDisc(Brush), bBackSide ? Bounds.Min.Z : Bounds.Max.Z), Facing);
}

void ARecordItem::RefreshDust()
{
	const ARecordStation* RecordStation = GetRecordStation();

	if (!DustMaterial || !RecordStation || !GetMaterial())
	{
		return;
	}

	if (!DustInstance)
	{
		constexpr int32 Size = FRecordCleanMask::GridSize;
		DustTexture = UTexture2D::CreateTransient(Size, Size, PF_G8);
		DustTexture->SRGB = false;
		DustTexture->AddressX = TA_Clamp;
		DustTexture->AddressY = TA_Clamp;
		DustTexture->UpdateResource();
		DustInstance = UMaterialInstanceDynamic::Create(DustMaterial, this);
		DustInstance->SetTextureParameterValue(TEXT("DustMask"), DustTexture);
		DiscMesh->SetOverlayMaterial(DustInstance);
	}

	const int32 Side = bBackSide ? 1 : 0;
	const bool bPartial = bMaskStarted[Side] && !Masks[Side].IsDone();
	DustInstance->SetScalarParameterValue(TEXT("Dust"), bPartial ? StartDust[Side] : RecordStation->GetDust(*GetMaterial(), bBackSide));

	//렌더 스레드가 다 쓸 때까지 남아 있어야 하므로 사본을 넘기고 거기서 지움
	constexpr int32 Size = FRecordCleanMask::GridSize;
	uint8* Pixels = new uint8[Size * Size];

	if (bPartial)
	{
		FMemory::Memcpy(Pixels, Masks[Side].GetPixels().GetData(), Size * Size);
	}
	else
	{
		FMemory::Memset(Pixels, 255, Size * Size);
	}

	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Size, Size);
	DustTexture->UpdateTextureRegions(0, 1, Region, Size, 1, Pixels, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] Data;
		delete Regions;
	});
}

#undef LOCTEXT_NAMESPACE
