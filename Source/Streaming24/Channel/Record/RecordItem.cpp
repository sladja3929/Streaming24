//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordItem.h"
#include "Channel/Record/RecordStation.h"
#include "Components/StaticMeshComponent.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Interaction/StreamAction.h"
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
	//재킷 앞면(메시 +Y)이 플레이어를 보고 살짝 뒤로 기운 각도
	HeldRotation = FRotator(0.f, 90.f, -12.f);

	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	DiscMesh->SetupAttachment(Mesh);
	DiscMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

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

	//판과 재킷을 넘겨주는 프레임에 스테이션이 같은 자리에서 이어 그리게 함
	InStation.AddTickPrerequisiteActor(this);
}

void ARecordItem::Tick(float DeltaSeconds)
{
	//놓으러 가는 동안에는 떠날 때의 모습 그대로 옮기기만 함
	if (IsLeaving())
	{
		Super::Tick(DeltaSeconds);
		return;
	}

	UpdateShine(DeltaSeconds);

	//들고 있는 동안에도 먼지가 쌓임
	if (DustInstance)
	{
		DustInstance->SetScalarParameterValue(TEXT("Dust"), GetDrawnDust());
	}

	//반짝임까지 보여 준 뒤 닦기를 끝냄
	if (bCleaning && bFinished && ShineAlpha < 0.f)
	{
		OnUseFinished.ExecuteIfBound();
	}

	const bool bInJacket = IsInJacket();

	if (!bInJacket)
	{
		JacketOnStand = GetRecordStation()->GetJacketPose(*GetMaterial());
	}

	const bool bCovered = IsDiscCovered();

	//벗기는 중에 누른 뒤집기와 닦기는 재킷이 판에서 빠진 뒤에 시작
	if (!bCovered)
	{
		CleanAlpha = FMath::FInterpConstantTo(CleanAlpha, bCleaning ? 1.f : 0.f, DeltaSeconds, 1.f / MoveTime);
		TurnAlpha = FMath::FInterpConstantTo(TurnAlpha, bBackSide ? 1.f : 0.f, DeltaSeconds, 1.f / MoveTime);
	}

	const float PreviousJacket = JacketAlpha;
	JacketAlpha = FMath::FInterpConstantTo(JacketAlpha, bInJacket ? 1.f : 0.f, DeltaSeconds, 1.f / JacketTime);

	//뒤집던 판은 다 돈 뒤에 덮음
	if (!bCovered && IsDiscCovered() && TurnAlpha != (bBackSide ? 1.f : 0.f))
	{
		JacketAlpha = PreviousJacket;
	}

	BrushMesh->SetVisibility(bCleaning && !IsDiscCovered());
	Super::Tick(DeltaSeconds);
	PlaceDisc();
}

void ARecordItem::OnPickedUp()
{
	bGripDisc = !IsInJacket();
	JacketAlpha = bGripDisc ? 0.f : 1.f;

	if (bGripDisc)
	{
		JacketOnStand = GetRecordStation()->GetJacketPose(*GetMaterial());
	}

	Super::OnPickedUp();
	PlaceDisc();
	RefreshDust();

	ARecordStation* RecordStation = GetRecordStation();

	if (FMath::Max(RecordStation->GetDust(*GetMaterial(), false), RecordStation->GetDust(*GetMaterial(), true)) >= DustyLevel)
	{
		RecordStation->RecordAction(StreamAction::TakeDustyRecord);
	}
}

void ARecordItem::OnLeavingHand()
{
	//오가던 재킷은 도착한 것으로 봄
	bGripDisc = !IsInJacket();
	JacketAlpha = bGripDisc ? 0.f : 1.f;
	TurnAlpha = bBackSide ? 1.f : 0.f;
	PlaceDisc();
}

void ARecordItem::SetBackSide(bool bInBackSide)
{
	bBackSide = bInBackSide;
	TurnAlpha = bBackSide ? 1.f : 0.f;
}

const FTransform& ARecordItem::GetDiscTransform() const
{
	return DiscMesh->GetComponentTransform();
}

FText ARecordItem::GetHeldName() const
{
	const FText Name = Super::GetHeldName();

	//재킷 안에 든 판은 어느 면인지 보이지 않음
	if (Name.IsEmpty() || IsInJacket())
	{
		return Name;
	}

	return FText::Format(LOCTEXT("HeldName", "{0} {1}"), Name, bBackSide ? LOCTEXT("Back", "뒷면") : LOCTEXT("Front", "앞면"));
}

FText ARecordItem::GetHeldHint() const
{
	if (!GetMaterial() || IsInJacket())
	{
		return FText::GetEmpty();
	}

	return bCleaning ? LOCTEXT("CleaningHint", "[LMB] 누른 채 문지르기   [R] 뒤집기   [F] 그만 닦기") : IsSideClean() ? LOCTEXT("CleanHint", "[R] 뒤집기") : LOCTEXT("Hint", "[R] 뒤집기   [F] 닦기");
}

FText ARecordItem::GetDisabledHint() const
{
	if (IsInJacket())
	{
		return LOCTEXT("JacketDisabled", "[R] 뒤집기   [F] 닦기");
	}

	return !bCleaning && IsSideClean() ? LOCTEXT("CleanDisabled", "[F] 닦기") : FText::GetEmpty();
}

void ARecordItem::TurnOver()
{
	if (IsInJacket())
	{
		return;
	}

	bBackSide = !bBackSide;
	RefreshDust();
}

bool ARecordItem::BeginUse()
{
	const ARecordStation* RecordStation = GetRecordStation();

	if (!RecordStation || !GetMaterial() || IsInJacket() || IsSideClean())
	{
		return false;
	}

	const int32 Side = bBackSide ? 1 : 0;

	//다 닦은 뒤 먼지가 다시 쌓인 면은 처음부터 닦음
	if (!bMaskStarted[Side] || Masks[Side].IsDone())
	{
		bMaskStarted[Side] = true;
		StartDust[Side] = RecordStation->GetDust(*GetMaterial(), bBackSide);
		Masks[Side].Reset(GetDiscRadius(), LabelRadius);
	}

	bCleaning = true;
	bFinished = false;
	bRubbing = false;
	Brush = FVector2D::ZeroVector;
	BrushMesh->SetVisibility(!IsDiscCovered());
	PlaceBrush();
	RefreshDust();
	return true;
}

void ARecordItem::SetUsePressed(bool bPressed)
{
	bRubbing = bPressed;

	//움직이지 않아도 솔을 댄 자리는 닦임
	MoveBrush(FVector2D::ZeroVector);
}

void ARecordItem::MoveUse(const FVector2D& Delta)
{
	MoveBrush(Delta);
}

void ARecordItem::MoveBrush(const FVector2D& Delta)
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

	if (!bRubbing || IsDiscCovered())
	{
		return;
	}

	const float Wiped = Masks[Side].Wipe(ToDisc(Previous), ToDisc(Brush), BrushRadius);

	if (Wiped <= 0.f)
	{
		return;
	}

	float Dust = RecordStation->GetDust(*GetMaterial(), bBackSide) - StartDust[Side] * Wiped;

	const bool bDone = Masks[Side].IsDone();

	if (bDone)
	{
		Masks[Side].MarkAllClean();
		Dust = 0.f;
	}

	RecordStation->SetDust(*GetMaterial(), bBackSide, Dust);
	RefreshDust();

	if (bDone)
	{
		bFinished = true;
		StartShine();
		RecordStation->RecordAction(StreamAction::CleanRecord);
	}
}

void ARecordItem::EndUse()
{
	bCleaning = false;
	bRubbing = false;
	BrushMesh->SetVisibility(false);
}

ARecordStation* ARecordItem::GetRecordStation() const
{
	return Cast<ARecordStation>(GetStation());
}

bool ARecordItem::IsInJacket() const
{
	const ARecordStation* RecordStation = GetRecordStation();
	return !RecordStation || !GetMaterial() || !RecordStation->IsJacketOnStand(*GetMaterial());
}

bool ARecordItem::IsSideClean() const
{
	const ARecordStation* RecordStation = GetRecordStation();
	const int32 Side = bBackSide ? 1 : 0;
	const bool bPartial = bMaskStarted[Side] && !Masks[Side].IsDone();
	return RecordStation && GetMaterial() && !bPartial && RecordStation->GetDust(*GetMaterial(), bBackSide) <= CleanDust;
}

float ARecordItem::GetDiscRadius() const
{
	const UStaticMesh* Disc = DiscMesh->GetStaticMesh();
	return Disc ? Disc->GetBoundingBox().GetExtent().X : 15.f;
}

FVector2D ARecordItem::GetJacketProgress() const
{
	//받침대에서 판 옆까지 오는 데 쓰는 비율
	constexpr float Reach = 0.45f;
	const float Eased = FMath::SmoothStep(0.f, 1.f, JacketAlpha);
	return FVector2D(FMath::Min(Eased / Reach, 1.f), FMath::Max((Eased - Reach) / (1.f - Reach), 0.f));
}

FTransform ARecordItem::GetHeldPose() const
{
	const FTransform Covered = Super::GetHeldPose();
	const USceneComponent* Anchor = Mesh->GetAttachParent();

	if (JacketAlpha >= 1.f || !Anchor)
	{
		return Covered;
	}

	const FVector2D Progress = GetJacketProgress();
	FTransform Beside = Covered;
	Beside.AddToTranslation(FVector(0., -JacketSlide * (1. - Progress.Y), 0.));

	FTransform Pose;
	Pose.Blend(JacketOnStand.GetRelativeTransform(FTransform(Anchor->GetComponentQuat(), Anchor->GetComponentLocation())), Beside, Progress.X);
	return Pose;
}

FTransform ARecordItem::GetGripPose() const
{
	return bGripDisc ? GetDiscPose() : GetHeldPose();
}

FTransform ARecordItem::GetDiscPose() const
{
	FTransform Bare;
	Bare.Blend(DiscHeld, DiscCleaning, FMath::SmoothStep(0.f, 1.f, CleanAlpha));

	//재킷이 덮기 전에 판이 먼저 재킷과 같은 면에 와 있어야 뚫고 지나가지 않음
	FTransform Disc;
	Disc.Blend(Bare, DiscInJacket, GetJacketProgress().X);

	//판의 로컬 X가 화면 위쪽이므로 X축으로 돌리면 책장을 넘기듯 뒤집힘. 두께 가운데를 축으로 돌아 뒤집은 채로도 재킷 가운데에 들어감
	const UStaticMesh* DiscShape = DiscMesh->GetStaticMesh();
	const FVector Center(0., 0., DiscShape ? DiscShape->GetBoundingBox().GetCenter().Z : 0.);
	const FQuat Turn(FVector::XAxisVector, PI * FMath::SmoothStep(0.f, 1.f, TurnAlpha));
	return FTransform(Turn, Center - Turn.RotateVector(Center)) * Disc;
}

void ARecordItem::PlaceDisc()
{
	//판도 재킷의 자식이므로 재킷만 숨김
	Mesh->SetVisibility(JacketAlpha > 0.f);

	//판이 재킷에 붙어 있으므로 드는 기준점의 자리를 재킷 기준으로 바꿈
	DiscMesh->SetRelativeTransform(GetDiscPose().GetRelativeTransform(GetHeldPose()));
}

void ARecordItem::PlaceBrush()
{
	const UStaticMesh* Disc = DiscMesh->GetStaticMesh();
	const FBox Bounds = Disc ? Disc->GetBoundingBox() : FBox(FVector::ZeroVector, FVector::ZeroVector);
	const FQuat Facing = bBackSide ? FQuat(FVector::XAxisVector, PI) : FQuat::Identity;
	const float Hover = bRubbing ? 0.f : BrushHover;
	BrushMesh->SetRelativeLocationAndRotation(FVector(ToDisc(Brush), bBackSide ? Bounds.Min.Z - Hover : Bounds.Max.Z + Hover), Facing);
}

float ARecordItem::GetDrawnDust() const
{
	const ARecordStation* RecordStation = GetRecordStation();
	const int32 Side = bBackSide ? 1 : 0;

	if (bMaskStarted[Side] && !Masks[Side].IsDone())
	{
		return StartDust[Side];
	}

	return RecordStation && GetMaterial() ? RecordStation->GetDust(*GetMaterial(), bBackSide) : 0.f;
}

void ARecordItem::RefreshDust()
{
	StopShine();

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
	DustInstance->SetScalarParameterValue(TEXT("Dust"), GetDrawnDust());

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

void ARecordItem::StartShine()
{
	if (!ShineMaterial)
	{
		return;
	}

	if (!ShineInstance)
	{
		ShineInstance = UMaterialInstanceDynamic::Create(ShineMaterial, this);
	}

	//덧그리는 자리는 하나뿐이고 다 닦은 면에는 그릴 먼지가 없으므로 잠깐 바꿔 끼움
	ShineAlpha = 0.f;
	ShineInstance->SetScalarParameterValue(TEXT("Shine"), ShineAlpha);
	ShineInstance->SetScalarParameterValue(TEXT("Back"), bBackSide ? 1.f : 0.f);
	DiscMesh->SetOverlayMaterial(ShineInstance);
	DEBUG_LOG(TEXT("다 닦음: %s %s"), *GetMaterial()->MaterialId.ToString(), bBackSide ? TEXT("뒷면") : TEXT("앞면"));
}

void ARecordItem::UpdateShine(float DeltaSeconds)
{
	if (ShineAlpha < 0.f)
	{
		return;
	}

	ShineAlpha += DeltaSeconds / ShineTime;

	if (ShineAlpha >= 1.f)
	{
		StopShine();
		return;
	}

	ShineInstance->SetScalarParameterValue(TEXT("Shine"), ShineAlpha);
}

void ARecordItem::StopShine()
{
	if (ShineAlpha < 0.f)
	{
		return;
	}

	ShineAlpha = -1.f;
	DiscMesh->SetOverlayMaterial(DustInstance);
}

#undef LOCTEXT_NAMESPACE
