// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "StreamWeather.generated.h"

UENUM(BlueprintType, meta = (EnumDisplayNameFn = "StreamWeather::GetWeatherName"))
enum class EStreamWeather : uint8
{
	Clear UMETA(DisplayName = "맑음"),
	Cloudy UMETA(DisplayName = "흐림"),
	Rain UMETA(DisplayName = "비"),
	Snow UMETA(DisplayName = "눈"),
	Fog UMETA(DisplayName = "안개")
};

UENUM(BlueprintType, meta = (EnumDisplayNameFn = "StreamWeather::GetSeasonName"))
enum class EStreamSeason : uint8
{
	Spring UMETA(DisplayName = "봄"),
	Summer UMETA(DisplayName = "여름"),
	Autumn UMETA(DisplayName = "가을"),
	Winter UMETA(DisplayName = "겨울")
};

namespace StreamWeather
{
	constexpr int32 WeatherCount = 5;
	constexpr int32 SeasonCount = 4;

	//패키지 빌드용 이름. UMETA DisplayName은 에디터에만 있어 같은 이름을 유지
	STREAMING24_API FText GetWeatherName(int32 Index);
	STREAMING24_API FText GetSeasonName(int32 Index);
}

//기후별 비중. 합은 항상 1이며 기후가 바뀐 직후에만 두 기후가 섞임
struct FWeatherWeights
{
	TStaticArray<float, StreamWeather::WeatherCount> Values{ InPlace, 0.f };

	float& operator[](EStreamWeather Weather) { return Values[static_cast<uint32>(Weather)]; }
	float operator[](EStreamWeather Weather) const { return Values[static_cast<uint32>(Weather)]; }
};

//한 계절의 기후별 상대 확률. 합이 100일 필요는 없음
USTRUCT(BlueprintType)
struct STREAMING24_API FSeasonWeatherChances
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0"))
	float Clear = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0"))
	float Cloudy = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0"))
	float Rain = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0"))
	float Snow = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0"))
	float Fog = 0.f;

	//Roll은 0 이상 1 미만. 확률이 모두 0이면 맑음
	EStreamWeather Pick(float Roll, float FogMultiplier) const;
};

//기후 하나의 조명·안개·강수 값. 시간대 값에 곱하거나 더함
USTRUCT(BlueprintType)
struct FWeatherLook
{
	GENERATED_BODY()

	//해·달빛에 곱하는 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float LightScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float SkyLightScale = 1.f;

	//시간대 안개 밀도에 더하는 값
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float AddedFogDensity = 0.f;

	//안개가 받는 하늘색에 곱하는 색. 해가 약해져 어두워진 안개를 밝히고 푸른빛을 누름
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (HideAlphaChannel))
	FLinearColor FogTint = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "1"))
	float RainAmount = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "1"))
	float SnowAmount = 0.f;

	//하늘에 깔리는 구름의 양. 별과 달도 이만큼 가려짐
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "1"))
	float CloudCoverage = 0.2f;

	//하늘과 구름의 색을 잿빛으로 누르고 해를 가리는 정도
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "1"))
	float Overcast = 0.f;
};

//기후·계절 튜닝 수치. 일정에 관한 값을 바꾸면 이미 지난 기후와 예보도 함께 바뀜
USTRUCT(BlueprintType)
struct STREAMING24_API FWeatherTuning
{
	GENERATED_BODY()

	//기후를 새로 정하는 간격. 자정부터 나누어떨어지는 값 사용
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule", meta = (ClampMin = "1", ClampMax = "24", Units = "Hours"))
	int32 BlockHours = 4;

	//바뀐 기후가 화면에 완전히 나타날 때까지의 시간. 시청자 배율은 바로 바뀜
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule", meta = (ClampMin = "0", Units = "Minutes"))
	float BlendMinutes = 30.f;

	//PC 일기예보에 표시하는 범위
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Schedule", meta = (ClampMin = "1", Units = "Hours"))
	int32 ForecastHours = 72;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (ClampMin = "1", Units = "Days"))
	int32 SeasonLengthDays = 7;

	//1일차의 계절
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	EStreamSeason FirstSeason = EStreamSeason::Spring;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FSeasonWeatherChances Spring = { 35.f, 25.f, 22.f, 0.f, 18.f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FSeasonWeatherChances Summer = { 50.f, 18.f, 27.f, 0.f, 5.f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FSeasonWeatherChances Autumn = { 58.f, 22.f, 10.f, 0.f, 10.f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FSeasonWeatherChances Winter = { 38.f, 20.f, 0.f, 32.f, 10.f };

	//아침 구간에서 안개 확률에 곱하는 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (ClampMin = "0"))
	float MorningFogMultiplier = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FWeatherLook ClearLook;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FWeatherLook CloudyLook = { 0.25f, 1.1f, 0.03f, FLinearColor(1.15f, 1.f, 0.88f), 0.f, 0.f, 0.8f, 0.5f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FWeatherLook RainLook = { 0.12f, 1.5f, 0.25f, FLinearColor(2.4f, 1.9f, 1.45f), 1.f, 0.f, 1.f, 0.8f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FWeatherLook SnowLook = { 0.2f, 1.6f, 0.35f, FLinearColor(3.2f, 2.6f, 2.1f), 0.f, 1.f, 0.9f, 0.7f };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FWeatherLook FogLook = { 0.4f, 2.f, 1.4f, FLinearColor(4.f, 3.2f, 2.5f), 0.f, 0.f, 0.6f, 0.4f };

	//밤에는 LightScale이 이 값보다 작아도 달빛을 이만큼 남김. 캄캄해서 길을 못 찾는 것을 막음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "1"))
	float MinMoonLightScale = 0.6f;

	//비가 내려 완전히 젖을 때까지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0.1", Units = "Hours"))
	float WetHours = 1.f;

	//비가 그친 뒤 완전히 마를 때까지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0.1", Units = "Hours"))
	float DryHours = 5.f;

	//눈이 완전히 덮일 때까지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0.1", Units = "Hours"))
	float SnowCoverHours = 4.f;

	//눈이 그친 뒤 완전히 녹을 때까지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0.1", Units = "Hours"))
	float SnowMeltHours = 20.f;

	const FSeasonWeatherChances& GetChances(EStreamSeason Season) const;

	const FWeatherLook& GetLook(EStreamWeather Weather) const;

	FWeatherLook GetBlendedLook(const FWeatherWeights& Weights) const;
};

//지면에 남는 비·눈의 흔적 (0~1)
struct STREAMING24_API FWeatherSurface
{
	float Wetness = 0.f;

	float SnowCover = 0.f;

	//같은 기후가 이어진 시간만큼 한 번에 진행
	void Advance(EStreamWeather Weather, const FWeatherTuning& Tuning, float Minutes);
};
