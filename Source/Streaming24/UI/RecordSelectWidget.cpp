//Fill out your copyright notice in the Description page of Project Settings.

#include "UI/RecordSelectWidget.h"
#include "Channel/Record/RecordShelfComponent.h"
#include "Channel/Record/RecordStation.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Engine/World.h"
#include "Player/StreamPlayerCharacter.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/RecordEntryWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordSelectWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordSelectWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "RecordSelect"

namespace
{
	//책장을 두 번 누르면 둘째 누름이 화면 가운데의 판에 들어가므로 연 직후의 누름은 무시
	constexpr double IgnoreClickSeconds = 0.3;
}

void URecordSelectWidget::SetShelf(URecordShelfComponent& InShelf, AStreamPlayerCharacter& InInteractor)
{
	Shelf = &InShelf;
	Interactor = &InInteractor;
	Selected = nullptr;
	OpenedTime = FPlatformTime::Seconds();
	RecordList->ClearChildren();
	Entries.Reset();

	const ARecordStation* Station = InShelf.GetStation();

	if (!Station || !Station->GetDefinition() || !EntryClass)
	{
		DEBUG_LOG(TEXT("채널 정의나 EntryClass가 없어 목록을 만들지 않음"));
		return;
	}

	for (const UChannelMaterialDefinition* Material : Station->GetDefinition()->Materials)
	{
		const URecordDefinition* Record = Cast<URecordDefinition>(Material);
		URecordEntryWidget* Entry = Record ? CreateWidget<URecordEntryWidget>(this, EntryClass) : nullptr;

		if (Entry)
		{
			RecordList->AddChild(Entry);
			Entry->SetRecord(*Record);
			Entry->OnClicked.BindUObject(this, &URecordSelectWidget::HandleRecordClicked);
			Entries.Add(Entry);
		}
	}

	Refresh();
}

void URecordSelectWidget::HandleRecordClicked(const URecordDefinition& Record)
{
	if (FPlatformTime::Seconds() - OpenedTime >= IgnoreClickSeconds)
	{
		Selected = Selected == &Record ? nullptr : &Record;
		Refresh();
	}

	//누른 버튼이 포커스를 가져가도 닫기 키를 계속 받음
	SetKeyboardFocus();
}

void URecordSelectWidget::Refresh()
{
	const ARecordStation* Station = Shelf.IsValid() ? Shelf->GetStation() : nullptr;

	if (!Station)
	{
		return;
	}

	for (URecordEntryWidget* Entry : Entries)
	{
		const URecordDefinition* Record = Entry->GetRecord();
		Entry->Refresh(GetStatusText(*Station, *Record), Shelf->CanSelect(*Record), Record == Selected);
	}

	if (Selected)
	{
		HintText->SetText(FText::Format(LOCTEXT("Selected", "창을 닫으면 {0}|hpp(을,를) 꺼냅니다 (다시 누르면 취소)"), Selected->DisplayName));
	}
	else
	{
		HintText->SetText(Station->CanTakeOutRecord() ? LOCTEXT("Select", "꺼낼 레코드를 골라 주세요") : LOCTEXT("Full", "밖에 있는 레코드를 먼저 보관해 주세요"));
	}
}

FText URecordSelectWidget::GetStatusText(const ARecordStation& Station, const URecordDefinition& Record) const
{
	if (Station.GetAvailableStock(Record) > 0)
	{
		return LOCTEXT("Owned", "보관 중");
	}

	switch (Station.GetDiscStatus(Record))
	{
	case ERecordDiscStatus::Playing:
		return LOCTEXT("Playing", "트는 중");
	case ERecordDiscStatus::Waiting:
		return LOCTEXT("Waiting", "기다리는 중");
	case ERecordDiscStatus::Finished:
		return LOCTEXT("Finished", "다 틀었음");
	default:
		return LOCTEXT("NotOwned", "없음");
	}
}

void URecordSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();

	GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->OnChannelClosed.AddUObject(this, &URecordSelectWidget::HandleChannelClosed);
}

void URecordSelectWidget::HandleChannelClosed(FName ChannelId)
{
	const ARecordStation* Station = Shelf.IsValid() ? Shelf->GetStation() : nullptr;

	if (Station && Station->GetDefinition()->ChannelId == ChannelId)
	{
		Selected = nullptr;
		RequestClose();
	}
}

void URecordSelectWidget::RequestClose()
{
	//강제 수면처럼 이 함수를 거치지 않고 닫히면 고른 판은 꺼내지 않음
	if (Selected && Shelf.IsValid() && Interactor.IsValid())
	{
		Shelf->TakeOutRecord(*Interactor, *Selected);
	}

	Super::RequestClose();
}

void URecordSelectWidget::NativeDestruct()
{
	if (UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>())
	{
		Progress->OnChannelClosed.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
