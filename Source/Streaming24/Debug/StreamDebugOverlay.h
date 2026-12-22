// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class UCanvas;

//개발용 상태 표시. 콘솔 변수 Stream.DebugOverlay로 켜고 끔
namespace StreamDebugOverlay
{
	void Draw(UCanvas& Canvas, const UWorld& World);
}
#endif
