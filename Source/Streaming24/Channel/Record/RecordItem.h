//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelMaterialItem.h"
#include "RecordItem.generated.h"

//책장에서 꺼내 손에 든 레코드 1장. 재킷 그림은 장르 정의를 따름
UCLASS()
class STREAMING24_API ARecordItem : public AChannelMaterialItem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	ARecordItem();

	virtual void InitializeMaterial(AChannelStation& InStation, const UChannelMaterialDefinition& InMaterial) override;
#pragma endregion
};
