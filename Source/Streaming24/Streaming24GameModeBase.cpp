// Fill out your copyright notice in the Description page of Project Settings.

#include "Streaming24GameModeBase.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "UI/StreamInteractionHUD.h"

AStreaming24GameModeBase::AStreaming24GameModeBase()
{
	DefaultPawnClass = AStreamPlayerCharacter::StaticClass();
	PlayerControllerClass = AStreamPlayerController::StaticClass();
	HUDClass = AStreamInteractionHUD::StaticClass();
}
