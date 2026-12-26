//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "RecordDefinition.generated.h"

class UMaterialInterface;
class USoundWave;
class UTexture2D;

//레코드판 한 장르. 한 번 사면 계속 씀. 한 면의 재생 시간은 그 면에 넣은 곡 길이의 합이고, 트는 동안 이 장르의 배율이 적용됨
UCLASS(BlueprintType)
class STREAMING24_API URecordDefinition : public UChannelMaterialDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//재킷 재질. 받침대, 책장, 손에 든 재킷에 함께 씀
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> JacketMaterial;

	//판 선택 화면에 보이는 재킷 그림. 재킷 재질과 같은 텍스처
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UTexture2D> JacketTexture;

	//판 가운데 라벨 재질
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> LabelMaterial;

	//잘 맞는 구간만 1보다 크게 둠. 채널 정의의 구간 배율과 곱함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FDayPhaseMultipliers PhaseMultipliers;

	//잘 맞는 기후만 1보다 크게 둠. 채널 정의의 기후 배율과 곱함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FWeatherMultipliers WeatherMultipliers;

	//앞면에 담긴 곡. 순서대로 이어서 재생. 비우면 채널 게이지에 적힌 시간만큼 소리 없이 재생
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Music")
	TArray<TObjectPtr<USoundWave>> FrontTracks;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Music")
	TArray<TObjectPtr<USoundWave>> BackTracks;
#pragma endregion

#pragma region "Public Functions"
	URecordDefinition()
	{
		UsePrompt = NSLOCTEXT("RecordDefinition", "Use", "{0} 올리기");
		BlockedPrompt = NSLOCTEXT("RecordDefinition", "Blocked", "{0} 재킷을 먼저 받침대에 세우기");
		bReusable = true;
		InitialStock = 0;
	}

	//배율이 1보다 큰 구간과 기후의 이름. 없으면 빈 텍스트
	FText GetFitText() const;

	const TArray<TObjectPtr<USoundWave>>& GetTracks(bool bBackSide) const { return bBackSide ? BackTracks : FrontTracks; }

	//한 면에 담긴 곡 길이의 합 (현실 초). 곡이 없으면 0
	float GetMusicLength(bool bBackSide) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
