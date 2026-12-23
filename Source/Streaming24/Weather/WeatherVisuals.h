// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeatherVisuals.generated.h"

class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UStaticMeshComponent;

//비·눈과 지면의 젖음·눈 덮임 표현. 레벨에 하나 배치
//빗줄기와 눈송이는 머티리얼이 보는 카메라 주위에 배치하므로 방송 카메라에도 그대로 보임
UCLASS()
class STREAMING24_API AWeatherVisuals : public AActor
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AWeatherVisuals();

	virtual void Tick(float DeltaTime) override;

	//디버그 패널이나 콘솔로 젖음·눈 덮임을 강제하는 중
	static bool IsSurfaceOverridden();
#pragma endregion

protected:
#pragma region "Protected Variables"
	//메시와 머티리얼은 BP에서 지정
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather")
	TObjectPtr<UStaticMeshComponent> Rain;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather")
	TObjectPtr<UStaticMeshComponent> Snow;

	//낙하 주기 하나(머티리얼의 FallPhase 0~1)에 걸리는 시간. 길수록 천천히 떨어짐
	UPROPERTY(EditDefaultsOnly, Category = "Weather", meta = (ClampMin = "0.1", Units = "s"))
	float RainCycleSeconds = 8.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weather", meta = (ClampMin = "0.1", Units = "s"))
	float SnowCycleSeconds = 40.f;

	//지면의 젖음·눈 덮임이 목표를 따라가는 속도. 1분 스텝마다 계단처럼 바뀌지 않게 함
	UPROPERTY(EditDefaultsOnly, Category = "Weather", meta = (ClampMin = "0.1"))
	float SurfaceInterpSpeed = 1.5f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RainMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SnowMaterial;

	//UStreamSettings::SeasonCollection
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> SeasonCollection;

	float RainPhase = 0.f;

	float SnowPhase = 0.f;

	float ShownWetness = 0.f;

	float ShownSnowCover = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void UpdatePrecipitation(float DeltaTime);

	//Interpolation이 1이면 목표값 바로 적용
	void UpdateSurface(float Interpolation);
#pragma endregion
};
