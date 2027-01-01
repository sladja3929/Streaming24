// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//플레이어가 하는 행동의 이름. 임무 조건과 조작 강조가 같은 이름을 씀
//횟수를 세는 행동은 저장에 남으므로 출시 후 변경 금지
namespace StreamAction
{
	//채널과 관계없이 세는 행동
	inline const FName OpenHandheld(TEXT("OpenHandheld"));
	inline const FName Sleep(TEXT("Sleep"));
	inline const FName DismissReport(TEXT("DismissReport"));
	inline const FName ViewForecast(TEXT("ViewForecast"));

	//채널마다 세는 행동
	inline const FName UseMaterial(TEXT("UseMaterial"));
	inline const FName Ignite(TEXT("Ignite"));
	inline const FName PlaceBlock(TEXT("PlaceBlock"));
	inline const FName SelectRecord(TEXT("SelectRecord"));
	inline const FName PlaceJacket(TEXT("PlaceJacket"));
	inline const FName CoverRecord(TEXT("CoverRecord"));
	inline const FName TakeOffRecord(TEXT("TakeOffRecord"));
	inline const FName FixSkip(TEXT("FixSkip"));
	inline const FName TakeDustyRecord(TEXT("TakeDustyRecord"));
	inline const FName CleanRecord(TEXT("CleanRecord"));

	//세지 않고 조작 강조에만 쓰는 행동
	inline const FName TakeOut(TEXT("TakeOut"));
	inline const FName TakeOutBlock(TEXT("TakeOutBlock"));
	inline const FName PutBack(TEXT("PutBack"));
	inline const FName PutOut(TEXT("PutOut"));
	inline const FName BroadcastOn(TEXT("BroadcastOn"));
	inline const FName BroadcastOff(TEXT("BroadcastOff"));
	inline const FName UseComputer(TEXT("UseComputer"));
}
