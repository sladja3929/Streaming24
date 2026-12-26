//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordMusicComponent.h"
#include "Data/RecordDefinition.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordMusicComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordMusicComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

URecordMusicComponent::URecordMusicComponent()
{
	bAutoActivate = false;
	bAllowSpatialization = false;
}

void URecordMusicComponent::UpdatePlayback(const FRecordPlayback& Playback)
{
	if (!Playback.Record)
	{
		StopPlayback();
		return;
	}

	SetPaused(Playback.bPaused);

	if (Playback.bPaused)
	{
		return;
	}

	ElapsedSeconds += GetWorld()->GetDeltaSeconds();

	if (Playback.bSkipping)
	{
		//바늘이 같은 홈으로 되돌아가 한 바퀴를 되풀이. 곡이 없는 판도 튀는 소리는 남
		if (!bWasSkipping)
		{
			bWasSkipping = true;
			StartSeconds = PlayingTrack != INDEX_NONE ? StartSeconds + ElapsedSeconds : Playback.Seconds;
			ElapsedSeconds = SkipLoopSeconds;
		}

		if (ElapsedSeconds >= SkipLoopSeconds)
		{
			StartAt(Playback, StartSeconds);
			UGameplayStatics::PlaySound2D(this, SkipSound);
		}

		return;
	}

	const float Played = StartSeconds + ElapsedSeconds;
	const bool bSameSide = PlayingRecord == Playback.Record && bPlayingBackSide == Playback.bBackSide;

	if (bWasSkipping || !bSameSide || FMath::Abs(Playback.Seconds - Played) > ResyncSeconds * FMath::Max(Playback.ClockSpeed, 1.f))
	{
		bWasSkipping = false;
		StartAt(Playback, Playback.Seconds);
		return;
	}

	//곡이 끝났으면 이어서 다음 곡
	float Offset = 0.f;

	if (FindTrack(Playback, Played, Offset) != PlayingTrack)
	{
		StartAt(Playback, Played);
	}
}

void URecordMusicComponent::StopPlayback(float FadeTime)
{
	//매 프레임 불려도 잦아드는 중인 소리를 끊지 않도록 처음 한 번만 처리
	if (PlayingTrack != INDEX_NONE)
	{
		SetPaused(false);
		FadeOut(FadeTime, 0.f);
	}

	PlayingRecord.Reset();
	PlayingTrack = INDEX_NONE;
	bWasSkipping = false;
}

int32 URecordMusicComponent::FindTrack(const FRecordPlayback& Playback, float Seconds, float& OutOffset)
{
	if (Seconds < 0.f)
	{
		return INDEX_NONE;
	}

	const TArray<TObjectPtr<USoundWave>>& Tracks = Playback.Record->GetTracks(Playback.bBackSide);
	OutOffset = Seconds;

	for (int32 Index = 0; Index < Tracks.Num(); ++Index)
	{
		const float Length = Tracks[Index] ? Tracks[Index]->Duration : 0.f;

		if (OutOffset < Length)
		{
			return Index;
		}

		OutOffset -= Length;
	}

	return INDEX_NONE;
}

void URecordMusicComponent::StartAt(const FRecordPlayback& Playback, float Seconds)
{
	float Offset = 0.f;
	PlayingRecord = Playback.Record;
	bPlayingBackSide = Playback.bBackSide;
	PlayingTrack = FindTrack(Playback, Seconds, Offset);
	StartSeconds = Seconds;
	ElapsedSeconds = 0.f;

	//재생 중에 곡을 바꾸면 엔진이 처음부터 한 번 더 재생하므로 먼저 멈춤
	Stop();

	if (PlayingTrack == INDEX_NONE)
	{
		return;
	}

	SetSound(Playback.Record->GetTracks(Playback.bBackSide)[PlayingTrack]);
	Play(Offset);
}
