//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/AccentLight.h"
#include "Shop/ShopItemDefinition.h"
#include "DecorShopItem.generated.h"

class UStaticMesh;

//본체와 따로 그리는 부분 (불꽃, 연기, 유리)
USTRUCT(BlueprintType)
struct FDecorPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor")
	TObjectPtr<UStaticMesh> Mesh;

	//본체 기준 위치
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0.01"))
	float Scale = 1.f;
};

//채널 공간의 정해진 자리에 놓는 물건. 자리는 ItemId가 같은 UDecorSlotComponent
//사면 바로 놓이고 PC에서 치웠다 다시 놓을 수 있음. 보정은 놓았는지와 상관없이 산 뒤 계속 적용
UCLASS()
class STREAMING24_API UDecorShopItem : public UModifierShopItem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Decor")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Decor")
	TArray<FDecorPart> Parts;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Decor")
	FAccentLight Light;
#pragma endregion

#pragma region "Public Functions"
	bool IsOwned(const UStreamProgressSubsystem& Progress) const;

	//샀고 치우지 않은 상태인지 여부
	bool IsPlaced(const UStreamProgressSubsystem& Progress) const;

	//놓거나 치움. 사지 않은 물건은 무시
	void SetPlaced(UStreamProgressSubsystem& Progress, bool bPlaced) const;

	virtual FText GetOwnedText(const UStreamProgressSubsystem& Progress) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
