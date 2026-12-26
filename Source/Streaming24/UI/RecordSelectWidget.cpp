//Fill out your copyright notice in the Description page of Project Settings.

#include "UI/RecordSelectWidget.h"
#include "Channel/Record/RecordShelfComponent.h"
#include "Channel/Record/RecordStation.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Player/StreamPlayerCharacter.h"
#include "UI/RecordEntryWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordSelectWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordSelectWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "RecordSelect"

void URecordSelectWidget::SetShelf(URecordShelfComponent& InShelf, AStreamPlayerCharacter& InInteractor)
{
	Shelf = &InShelf;
	Interactor = &InInteractor;
	Selected = InShelf.FindHeldRecord(&InInteractor);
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
	Selected = Selected == &Record ? nullptr : &Record;
	Refresh();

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
		HintText->SetText(FText::Format(LOCTEXT("Selected", "닫으면 {0} 판을 듭니다. 다시 누르면 고르기 취소"), Selected->DisplayName));
	}
	else
	{
		HintText->SetText(Shelf->FindHeldRecord(Interactor.Get()) ? LOCTEXT("PutBack", "닫으면 들고 있던 판을 다시 꽂습니다") : LOCTEXT("Select", "틀고 싶은 판을 고르세요"));
	}
}

FText URecordSelectWidget::GetStatusText(const ARecordStation& Station, const URecordDefinition& Record) const
{
	if (Shelf->FindHeldRecord(Interactor.Get()) == &Record)
	{
		return LOCTEXT("Held", "들고 있음");
	}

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
		return Station.GetTotalStock(Record) > 0 ? LOCTEXT("TakenOut", "꺼내 둠") : LOCTEXT("NotOwned", "없음 - PC에서 구매");
	}
}

void URecordSelectWidget::RequestClose()
{
	//강제 수면처럼 이 함수를 거치지 않고 닫히면 고른 판은 버리고 손에 든 것을 그대로 둠
	if (Shelf.IsValid() && Interactor.IsValid())
	{
		Shelf->HoldRecord(Interactor.Get(), Selected);
	}

	Super::RequestClose();
}

#undef LOCTEXT_NAMESPACE
