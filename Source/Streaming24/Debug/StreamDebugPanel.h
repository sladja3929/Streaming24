//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class APlayerController;

//개발용 조작 패널. F2로 열고 닫으며, 게임 화면을 눌러도 닫힘
//새 시스템에 디버그 조작이 필요해지면 StreamDebugPanel.cpp의 SStreamDebugPanel::Construct에 줄을 추가
namespace StreamDebugPanel
{
	//F2 입력 감시 시작. 로컬 플레이어의 HUD가 시작될 때 호출
	void Register(APlayerController& Owner);

	//패널을 닫고 입력 감시 해제
	void Unregister(const APlayerController& Owner);
}
#endif
