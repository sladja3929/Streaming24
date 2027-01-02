// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ChatLineWidget.generated.h"

class UTextBlock;
class UThemeBorder;
struct FChatMessage;

//채팅 한 줄. 이름의 첫 글자를 넣은 동그란 프로필, 이름, 말
UCLASS(Abstract)
class STREAMING24_API UChatLineWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetMessage(const FChatMessage& Message);
#pragma endregion

protected:
#pragma region "Protected Variables"
	//코드가 이름마다 다른 색을 넣으므로 FillRole은 Custom
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> Avatar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InitialText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AuthorText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	//프로필 바탕색. 같은 이름은 늘 같은 색
	UPROPERTY(EditDefaultsOnly, Category = "Chat")
	TArray<FLinearColor> AvatarColors;
#pragma endregion
};
