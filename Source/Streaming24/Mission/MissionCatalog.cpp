// Fill out your copyright notice in the Description page of Project Settings.

#include "Mission/MissionCatalog.h"

#include "Data/StreamSettings.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMissionCatalog, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMissionCatalog, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

const UMissionCatalog* UMissionCatalog::Get()
{
	const TSoftObjectPtr<UMissionCatalog>& Asset = GetDefault<UStreamSettings>()->MissionCatalog;
	const UMissionCatalog* Loaded = Asset.LoadSynchronous();

	if (!Loaded)
	{
		DEBUG_LOG(TEXT("임무 에셋을 찾지 못해 임무 없이 진행: %s"), *Asset.ToString());
	}

	return Loaded;
}

const FMissionGroupDefinition* UMissionCatalog::FindGroup(FName GroupId) const
{
	const auto HasId = [GroupId](const FMissionGroupDefinition& Group) { return !GroupId.IsNone() && Group.GroupId == GroupId; };
	const FMissionGroupDefinition* Found = TutorialGroups.FindByPredicate(HasId);
	return Found ? Found : OnceGroups.FindByPredicate(HasId);
}

#if WITH_EDITOR
EDataValidationResult UMissionCatalog::IsDataValid(FDataValidationContext& Context) const
{
	constexpr int32 MaxLines = 4;
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<FName> GroupIds;

	for (const TArray<FMissionGroupDefinition>* Groups : { &TutorialGroups, &OnceGroups })
	{
		for (const FMissionGroupDefinition& Group : *Groups)
		{
			bool bDuplicated = false;
			GroupIds.Add(Group.GroupId, &bDuplicated);

			if (Group.GroupId.IsNone() || bDuplicated)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("GroupId가 비어 있거나 겹침: %s"), *Group.GroupId.ToString())));
				Result = EDataValidationResult::Invalid;
			}

			if (Group.Lines.IsEmpty() || Group.Lines.Num() > MaxLines)
			{
				Context.AddError(FText::FromString(FString::Printf(TEXT("%s: 임무는 1~%d줄이어야 함"), *Group.GroupId.ToString(), MaxLines)));
				Result = EDataValidationResult::Invalid;
			}

			for (const FMissionLineDefinition& Line : Group.Lines)
			{
				if (Line.Label.IsEmpty())
				{
					Context.AddError(FText::FromString(FString::Printf(TEXT("%s: Label이 비어 있음"), *Group.GroupId.ToString())));
					Result = EDataValidationResult::Invalid;
				}
			}
		}
	}

	return Result;
}
#endif
