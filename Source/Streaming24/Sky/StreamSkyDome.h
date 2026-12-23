// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreamSkyDome.generated.h"

class UCurveFloat;
class UCurveLinearColor;
class UCurveVector;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;
class UStreamTuningData;
struct FStreamCelestialPose;
struct FWeatherLook;

//하늘 돔 머티리얼에 시각과 기후를 전달. 스스로 갱신하지 않으며 조명과 같은 순간에 바뀌도록 ADayNightController가 호출
UCLASS()
class STREAMING24_API AStreamSkyDome : public AActor
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AStreamSkyDome();

	virtual void OnConstruction(const FTransform& Transform) override;

	//TotalMinutes는 스텝 사이 진행분까지 포함
	void ApplySky(double TotalMinutes, const FStreamCelestialPose& Pose, const FWeatherLook& Weather, const UStreamTuningData& Tuning);
#pragma endregion

protected:
#pragma region "Protected Variables"
	//메시, 머티리얼, 곡선은 BP에서 지정
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sky")
	TObjectPtr<UStaticMeshComponent> Dome;

	//시각·기후에 따라 바뀌지 않는 값은 이 머티리얼에서 조절
	UPROPERTY(EditDefaultsOnly, Category = "Sky")
	TObjectPtr<UMaterialInterface> SkyMaterial;

	//곡선의 가로축은 StreamSky::GetCurveHour 기준 시각
	UPROPERTY(EditDefaultsOnly, Category = "Sky|Curves")
	TObjectPtr<UCurveLinearColor> OverlayColor;

	UPROPERTY(EditDefaultsOnly, Category = "Sky|Curves")
	TObjectPtr<UCurveLinearColor> DomeColor;

	UPROPERTY(EditDefaultsOnly, Category = "Sky|Curves")
	TObjectPtr<UCurveVector> HorizonColor;

	UPROPERTY(EditDefaultsOnly, Category = "Sky|Curves")
	TObjectPtr<UCurveLinearColor> CloudColor;

	UPROPERTY(EditDefaultsOnly, Category = "Sky|Curves")
	TObjectPtr<UCurveFloat> SunLight;

	//별과 달이 함께 나타나는 정도
	UPROPERTY(EditDefaultsOnly, Category = "Sky|Curves")
	TObjectPtr<UCurveFloat> NightAmount;

	//구름량이 이 범위를 지나며 별이 가려짐
	UPROPERTY(EditDefaultsOnly, Category = "Sky|Weather")
	FVector2f StarFadeCoverage = FVector2f(0.35f, 0.75f);

	UPROPERTY(EditDefaultsOnly, Category = "Sky|Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float CoveredStarVisibility = 0.04f;

	//구름량이 이 범위를 지나며 달이 흐려짐
	UPROPERTY(EditDefaultsOnly, Category = "Sky|Weather")
	FVector2f MoonFadeCoverage = FVector2f(0.5f, 0.9f);

	UPROPERTY(EditDefaultsOnly, Category = "Sky|Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float CoveredMoonBrightness = 0.3f;

	//FWeatherLook::Overcast가 1일 때 하늘색의 밝기에 곱하는 색
	UPROPERTY(EditDefaultsOnly, Category = "Sky|Weather", meta = (HideAlphaChannel))
	FLinearColor OvercastTint = FLinearColor(0.7f, 0.78f, 0.88f);

	//FWeatherLook::Overcast가 이 값에 이르면 해가 완전히 가려짐
	UPROPERTY(EditDefaultsOnly, Category = "Sky|Weather", meta = (ClampMin = "0.01", ClampMax = "1"))
	float SunHiddenOvercast = 0.5f;

	//에디터 뷰포트에 보여 줄 맑은 날의 시각
	UPROPERTY(EditAnywhere, Category = "Sky", meta = (ClampMin = "0", ClampMax = "24", Units = "Hours"))
	float PreviewHour = 13.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient, DuplicateTransient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
#pragma endregion

#pragma region "Private Functions"
	bool EnsureMaterial();

	void ApplyTime(double TotalMinutes, float CurveHour, const FStreamCelestialPose& Pose, float Overcast, int32 MoonCycleDays);

	void ApplyClouds(float Coverage);

	//SkyMaterial에 지정된 값. 구름량·흐림 배율의 기준
	float GetBaseScalar(FName Parameter) const;

	FLinearColor ApplyOvercast(const FLinearColor& Color, float Overcast) const;
#pragma endregion
};
