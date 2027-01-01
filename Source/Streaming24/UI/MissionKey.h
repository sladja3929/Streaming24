// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//임무에 필요한 조작을 강조할 때 쓰는 키 이름. 조작 안내 글의 대괄호 안과 같음
namespace MissionKey
{
	inline const FName Interact(TEXT("LMB"));
	inline const FName Clip(TEXT("RMB"));
	inline const FName Handheld(TEXT("Tab"));
}
