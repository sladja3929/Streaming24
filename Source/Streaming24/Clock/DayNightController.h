// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayNightController.generated.h"

class ADirectionalLight;
class ASkyLight;
struct FDayPhaseLook;

//게임 시각에 맞춰 레벨의 태양과 스카이 라이트를 움직임. 밤에는 같은 라이트를 달빛으로 사용
UCLASS()
class STREAMING24_API ADayNightController : public AActor
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	ADayNightController();

	virtual void Tick(float DeltaTime) override;
#pragma endregion

protected:
#pragma region "Protected Variables"
	//Sky Atmosphere의 태양으로 지정된 라이트
	UPROPERTY(EditInstanceOnly, Category = "Sky")
	TObjectPtr<ADirectionalLight> Sun;

	UPROPERTY(EditInstanceOnly, Category = "Sky")
	TObjectPtr<ASkyLight> SkyLight;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void ApplyTime();
#pragma endregion
};
