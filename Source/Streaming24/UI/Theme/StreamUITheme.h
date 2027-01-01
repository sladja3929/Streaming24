// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "StreamUITheme.generated.h"

class UStreamHudWidget;
class UStreamScreenWidget;
class UTexture2D;

//색의 쓰임새. 위젯은 색 값 대신 쓰임새를 지정
UENUM(BlueprintType)
enum class EStreamUIColor : uint8
{
	//위젯에 직접 지정한 색을 그대로 둠. 코드가 상황에 따라 색을 바꾸는 위젯에 사용
	Custom,
	Background,
	Panel,
	Surface,
	SurfaceRaised,
	Text,
	TextMuted,
	TextDisabled,
	//어두운 글. 밝은 바탕(경고·선택됨) 위에 사용
	TextInverse,
	Brand,
	BrandHover,
	BrandPressed,
	//어두운 바탕 위의 빨간 글
	BrandText,
	Warning,
	Positive,
	//길게 누르는 동안 차는 막대
	Hold,
	//지금 임무에서 할 일. 임무 목록의 남은 줄과 그 조작을 같은 색으로 이어 줌
	Mission
};

UENUM(BlueprintType)
enum class EStreamTextStyle : uint8
{
	//위젯에 직접 지정한 글꼴을 그대로 둠
	Custom,
	Display,
	Title,
	Heading,
	Label,
	Body,
	Caption,
	Badge
};

UENUM(BlueprintType)
enum class EStreamButtonStyle : uint8
{
	//화면에서 가장 중요한 행동 하나
	Primary,
	Secondary,
	//바탕 없이 글이나 아이콘만 있는 버튼
	Ghost,
	//여러 선택지 중 고른 것
	Selected
};

//아이콘 하나. 그림은 흰색 단색이고 색은 틴트로 입힘
USTRUCT(BlueprintType)
struct STREAMING24_API FStreamUIIcon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
	TObjectPtr<UTexture2D> Texture;

	//색을 따로 정하지 않은 곳에서 쓰는 고유색 (해, 달, 비 등)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
	FLinearColor Tint = FLinearColor::White;
};

//UI의 색·글꼴·아이콘을 한곳에 모은 데이터. 스트리밍 사이트의 어두운 화면을 본뜸
UCLASS(BlueprintType)
class STREAMING24_API UStreamUITheme : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Background = FLinearColor(FColor(0x0F, 0x0F, 0x0F));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Panel = FLinearColor(FColor(0x1C, 0x1C, 0x1C));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Surface = FLinearColor(FColor(0x27, 0x27, 0x27));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor SurfaceRaised = FLinearColor(FColor(0x3A, 0x3A, 0x3A));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Text = FLinearColor(FColor(0xF1, 0xF1, 0xF1));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor TextMuted = FLinearColor(FColor(0xAA, 0xAA, 0xAA));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor TextDisabled = FLinearColor(FColor(0x8A, 0x8A, 0x8A));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor TextInverse = FLinearColor(FColor(0x0F, 0x0F, 0x0F));

	//유튜브 빨강(#FF0000)보다 채도를 낮춰 오래 봐도 눈이 편한 빨강
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Brand = FLinearColor(FColor(0xD6, 0x3A, 0x41));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor BrandHover = FLinearColor(FColor(0xE5, 0x52, 0x5A));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor BrandPressed = FLinearColor(FColor(0xB5, 0x2E, 0x35));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor BrandText = FLinearColor(FColor(0xF2, 0x68, 0x6E));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Warning = FLinearColor(FColor(0xF2, 0xB8, 0x4B));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Positive = FLinearColor(FColor(0x4C, 0xB7, 0x82));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Hold = FLinearColor(FColor(0xE0, 0xA1, 0x0C));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color")
	FLinearColor Mission = FLinearColor(FColor(0xFF, 0xD2, 0x3F));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Font")
	TMap<EStreamTextStyle, FSlateFontInfo> Fonts;

	//이름 규칙: Weather_<기후>, Channel_<ChannelId>, 그 밖은 쓰임새 이름
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
	TMap<FName, FStreamUIIcon> Icons;

	//테마를 읽는 위젯이 다시 테마를 부르지 않도록 화면 클래스는 약한 참조로 지정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen")
	TSoftClassPtr<UStreamHudWidget> HudClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen")
	TSoftClassPtr<UStreamScreenWidget> TitleScreenClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen")
	TSoftClassPtr<UStreamScreenWidget> PauseMenuClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen")
	TSoftClassPtr<UStreamScreenWidget> GameOverClass;

	//새 게임을 시작할 때 여는 편지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen")
	TSoftClassPtr<UStreamScreenWidget> LoanLetterClass;
#pragma endregion

#pragma region "Public Functions"
	//설정에 지정된 에셋. 없으면 클래스 기본값
	static const UStreamUITheme* Get();

	FLinearColor GetColor(EStreamUIColor Role) const;

	//아이콘 이름은 열거형의 영문 이름과 맞춤 (예: Weather_Rain)
	template <typename EnumType>
	static FName MakeIconName(const TCHAR* Prefix, EnumType Value)
	{
		return FName(Prefix + StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value)));
	}

	//지정되지 않은 이름이면 nullptr
	const FStreamUIIcon* FindIcon(FName IconName) const { return Icons.Find(IconName); }
#pragma endregion
};
