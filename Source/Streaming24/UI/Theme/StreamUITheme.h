// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "StreamUITheme.generated.h"

class UStreamHudWidget;
class UStreamScreenWidget;
class UTexture2D;
struct FChannelIcon;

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
	Mission,
	//아래는 PC의 상점·일기예보 사이트 색
	SiteText,
	SiteTextMuted,
	SiteCard,
	SiteLine,
	ShopBackground,
	ShopAccent,
	ShopAccentHover,
	ShopAccentPressed,
	ForecastBackground,
	ForecastAccent,
	ForecastWet,
	//아래는 분석 그래프의 선과 막대. 같은 값은 어느 화면에서나 같은 색
	ChartSubscribers,
	ChartRevenue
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
	Selected,
	//아래는 밝은 사이트 위의 버튼
	ShopPrimary,
	SiteSecondary,
	SiteGhost,
	SiteSelected,
	//잃는 것이 있어 되돌리기 어려운 행동. 저장된 WBP의 값이 밀리지 않게 맨 뒤에 둠
	Danger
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

	//PC의 상점·일기예보 사이트. 게임 UI와 달리 밝은 바탕
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor SiteText = FLinearColor(FColor(0x1B, 0x20, 0x26));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor SiteTextMuted = FLinearColor(FColor(0x5B, 0x65, 0x70));

	//흰 카드, 그리고 강조색 위의 흰 글
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor SiteCard = FLinearColor(FColor(0xFF, 0xFF, 0xFF));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor SiteLine = FLinearColor(FColor(0xDD, 0xE2, 0xE7));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ShopBackground = FLinearColor(FColor(0xF4, 0xF2, 0xEF));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ShopAccent = FLinearColor(FColor(0xCF, 0x4A, 0x0C));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ShopAccentHover = FLinearColor(FColor(0xE2, 0x5B, 0x19));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ShopAccentPressed = FLinearColor(FColor(0xA8, 0x3A, 0x06));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ForecastBackground = FLinearColor(FColor(0xE6, 0xF0, 0xF8));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ForecastAccent = FLinearColor(FColor(0x0B, 0x63, 0xB8));

	//비나 눈이 오는 칸
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Site")
	FLinearColor ForecastWet = FLinearColor(FColor(0xD3, 0xE6, 0xF8));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Chart")
	FLinearColor ChartSubscribers = FLinearColor(FColor(0x33, 0x8C, 0xED));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Color|Chart")
	FLinearColor ChartRevenue = FLinearColor(FColor(0x00, 0xA8, 0x88));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Font")
	TMap<EStreamTextStyle, FSlateFontInfo> Fonts;

	//이름 규칙: Weather_<기후>, Channel_<ChannelId>, 그 밖은 쓰임새 이름
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon")
	TMap<FName, FStreamUIIcon> Icons;

	//채널 아이콘으로 고를 수 있는 그림. Icons의 이름을 고르는 창에 놓이는 순서대로 적음. 저장에 이름이 남으므로 이름은 바꾸지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Channel Icon")
	TArray<FName> ChannelPictures = { TEXT("Channel_Campfire"), TEXT("Channel_Record"), TEXT("Channel_Aquarium"), TEXT("Channel_Bird"), TEXT("Channel_Stars"), TEXT("Picture_Cat"), TEXT("Picture_Flower"), TEXT("Picture_Leaf"),
		TEXT("Picture_Headphones"), TEXT("Picture_Note"), TEXT("Picture_Coffee"), TEXT("Picture_Heart"), TEXT("Picture_Star"), TEXT("Sky_Moon"), TEXT("Weather_Rain"), TEXT("Home") };

	//채널 아이콘의 배경색. 흰 그림이 작게도 보이도록 모두 그림 색과의 대비 3.5:1 이상(가장 낮은 Orange가 3.64). 저장에 이름이 남으므로 이름은 바꾸지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Channel Icon")
	TMap<FName, FLinearColor> ChannelIconColors = {
		{ TEXT("Red"), FLinearColor(FColor(0xC8, 0x41, 0x4B)) },
		{ TEXT("Orange"), FLinearColor(FColor(0xC4, 0x62, 0x1A)) },
		{ TEXT("Gold"), FLinearColor(FColor(0x9A, 0x74, 0x10)) },
		{ TEXT("Green"), FLinearColor(FColor(0x3C, 0x8A, 0x4E)) },
		{ TEXT("Teal"), FLinearColor(FColor(0x1F, 0x83, 0x83)) },
		{ TEXT("Blue"), FLinearColor(FColor(0x2F, 0x6F, 0xC4)) },
		{ TEXT("Purple"), FLinearColor(FColor(0x7B, 0x55, 0xC7)) },
		{ TEXT("Gray"), FLinearColor(FColor(0x5B, 0x66, 0x75)) }
	};

	//고르지 않은 채널의 배경색 (ChannelId → ChannelIconColors의 이름)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Channel Icon")
	TMap<FName, FName> DefaultChannelColors = { { TEXT("Campfire"), TEXT("Orange") }, { TEXT("Record"), TEXT("Purple") }, { TEXT("Aquarium"), TEXT("Teal") }, { TEXT("Bird"), TEXT("Green") }, { TEXT("Stars"), TEXT("Blue") } };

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

	//그 모양의 버튼 위에 놓는 글과 아이콘의 색
	static EStreamUIColor GetContentColor(EStreamButtonStyle Style);

	//아이콘 이름은 열거형의 영문 이름과 맞춤 (예: Weather_Rain)
	template <typename EnumType>
	static FName MakeIconName(const TCHAR* Prefix, EnumType Value)
	{
		return FName(Prefix + StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value)));
	}

	//지정되지 않은 이름이면 nullptr
	const FStreamUIIcon* FindIcon(FName IconName) const { return Icons.Find(IconName); }

	//고르지 않았거나 테마에 없는 그림·색을 채널의 기본값으로 채움
	FChannelIcon ResolveChannelIcon(FName ChannelId, const FChannelIcon& Chosen) const;
#pragma endregion
};
