//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/AudioComponent.h"
#include "RecordMusicComponent.generated.h"

class URecordDefinition;
class USoundBase;

//지금 들려야 하는 재생 상태
struct FRecordPlayback
{
	//멈췄거나 판이 없으면 nullptr
	const URecordDefinition* Record = nullptr;

	bool bBackSide = false;

	//면의 첫 곡이 시작된 뒤 흐른 현실 시간. 아직 시작되지 않았으면 음수
	float Seconds = 0.f;

	bool bSkipping = false;

	//시계가 멈춰 재생 위치도 나아가지 않는 상태
	bool bPaused = false;

	float ClockSpeed = 1.f;
};

//레코드판의 곡을 이어서 재생. 배경음악을 대신하므로 어디에 있어도 같은 크기로 들림
//재생 위치의 기준은 남은 재생 시간(게이지)이고, 크게 어긋났을 때만 다시 맞춤
UCLASS(ClassGroup = (Streaming24))
class STREAMING24_API URecordMusicComponent : public UAudioComponent
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	URecordMusicComponent();

	//매 프레임 호출
	void UpdatePlayback(const FRecordPlayback& Playback);

	//FadeTime 동안 잦아들며 멈춤
	void StopPlayback(float FadeTime = 0.1f);
#pragma endregion

protected:
#pragma region "Protected Variables"
	//튈 때마다 한 번 내는 소리
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<USoundBase> SkipSound;

	//튀는 동안 되풀이하는 구간의 길이. 판이 한 바퀴 도는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.1", Units = "s"))
	float SkipLoopSeconds = 1.8f;

	//게이지와 이만큼 넘게 어긋나면 다시 맞춤. 배속이면 그만큼 늘어남
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "1", Units = "s"))
	float ResyncSeconds = 3.f;
#pragma endregion

private:
#pragma region "Private Variables"
	TWeakObjectPtr<const URecordDefinition> PlayingRecord;

	bool bPlayingBackSide = false;

	int32 PlayingTrack = INDEX_NONE;

	//마지막으로 재생을 시작한 위치와 그 뒤 흐른 시간
	float StartSeconds = 0.f;

	float ElapsedSeconds = 0.f;

	bool bWasSkipping = false;
#pragma endregion

#pragma region "Private Functions"
	//Seconds가 들어 있는 곡과 그 곡 안에서의 위치. 면이 끝났거나 곡이 없으면 INDEX_NONE
	static int32 FindTrack(const FRecordPlayback& Playback, float Seconds, float& OutOffset);

	void StartAt(const FRecordPlayback& Playback, float Seconds);
#pragma endregion
};
