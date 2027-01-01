//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/ChannelMaterialDefinition.h"
#include "FirewoodBlockDefinition.generated.h"

class UFirewoodDefinition;
class UMaterialInterface;
class UStaticMesh;
struct FChannelState;

//PC에서 사는 자른 통나무 토막(절단목) 한 수종. 불에는 넣을 수 없고 그루터기에서 패면 Firewood가 됨
UCLASS(BlueprintType)
class STREAMING24_API UFirewoodBlockDefinition : public UChannelMaterialDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//FChannelState::ActionCounts에서 다 팬 절단목 수를 세는 키. 출시 후 변경 금지
	static const FName ChopActionName;

	//절단목 1개에서 나오는 쪼갬목 수. 쪼개는 연출이 네 조각이라 고정
	static constexpr int32 PieceCount = 4;

	//패면 나오는 쪼갬목. 같은 채널의 Materials에 있어야 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Block")
	TObjectPtr<UFirewoodDefinition> Firewood;

	//처음 반으로 쪼갤 때 더 드는 타수. 단단한 나무일수록 큼
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Block", meta = (ClampMin = "0"))
	int32 ExtraHits = 0;

	//바닥 가운데가 원점이고 +Z로 서 있는 토막
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Block|Look")
	TObjectPtr<UStaticMesh> BlockMesh;

	//토막의 +Y 쪽 반. 원점은 토막과 같음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Block|Look")
	TObjectPtr<UStaticMesh> HalfMesh;

	//토막의 +X +Y 쪽 4분의 1. 원점은 토막과 같음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Block|Look")
	TObjectPtr<UStaticMesh> QuarterMesh;

	//세 메시에 입히는 수종별 재질. 비우면 메시의 기본 재질
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Block|Look")
	TObjectPtr<UMaterialInterface> BlockMaterial;
#pragma endregion

#pragma region "Public Functions"
	UFirewoodBlockDefinition();

	virtual FName GetTakeOutAction() const override;

	//나올 쪼갬목을 모두 보관할 자리가 있는지 여부
	bool HasRoomForPieces(const FChannelState& State) const;

	//절단목 1개를 쪼갬목으로 바꾸고 팬 횟수를 셈. 절단목이 없으면 아무것도 바꾸지 않고 false 반환
	bool Finish(FChannelState& State) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
