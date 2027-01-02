// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/Slider.h"
#include "Components/StackBox.h"
#include "Components/TextBlock.h"
#include "CoreMinimal.h"
#include "Progress/ChannelState.h"
#include "UI/Theme/StreamUITheme.h"
#include "ThemeWidgets.generated.h"

//색·글꼴을 UStreamUITheme에서 읽는 기본 위젯 모음. WBP에는 값 대신 쓰임새만 저장되어 테마를 고치면 모든 화면이 함께 바뀜

UCLASS(meta = (DisplayName = "Theme Text"))
class STREAMING24_API UThemeTextBlock : public UTextBlock
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamTextStyle TextStyle = EStreamTextStyle::Body;

	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor ColorRole = EStreamUIColor::Text;

	//0이면 테마의 크기 사용
	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "0"))
	float SizeOverride = 0.f;
#pragma endregion

#pragma region "Public Functions"
	void SetColorRole(EStreamUIColor InColorRole);

	virtual void SynchronizeProperties() override;
#pragma endregion
};

//모서리가 둥근 바탕
UCLASS(meta = (DisplayName = "Theme Border"))
class STREAMING24_API UThemeBorder : public UBorder
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor FillRole = EStreamUIColor::Panel;

	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "0", ClampMax = "1"))
	float FillOpacity = 1.f;

	//0보다 작으면 양 끝이 반원인 알약 모양
	UPROPERTY(EditAnywhere, Category = "Theme")
	float CornerRadius = 12.f;

	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor OutlineRole = EStreamUIColor::SurfaceRaised;

	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "0"))
	float OutlineWidth = 0.f;
#pragma endregion

#pragma region "Public Functions"
	void SetFill(EStreamUIColor InFillRole, float InOpacity = 1.f);

	void SetOutline(EStreamUIColor InOutlineRole, float InWidth);

	virtual void SynchronizeProperties() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void ApplyTheme();
#pragma endregion
};

UCLASS(meta = (DisplayName = "Theme Icon"))
class STREAMING24_API UThemeIcon : public UImage
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//UStreamUITheme::Icons의 이름
	UPROPERTY(EditAnywhere, Category = "Theme")
	FName IconName;

	//Custom이면 아이콘의 고유색 사용
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor ColorRole = EStreamUIColor::Text;

	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "1"))
	float IconSize = 28.f;
#pragma endregion

#pragma region "Public Functions"
	void SetIcon(FName InIconName);

	void SetColorRole(EStreamUIColor InColorRole);

	virtual void SynchronizeProperties() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void ApplyTheme();
#pragma endregion
};

//플레이어가 고른 배경색의 원 위에 흰 그림을 놓은 채널 아이콘
UCLASS(meta = (DisplayName = "Theme Channel Icon"))
class STREAMING24_API UThemeChannelIcon : public UBorder
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "1"))
	float Diameter = 44.f;
#pragma endregion

#pragma region "Public Functions"
	//색이 None이면 회색 원, 그림이 None이면 색만 있는 원
	void SetIcon(const FChannelIcon& InIcon);

	//고르지 않은 값을 채널의 기본 아이콘으로 채워 표시
	void SetChannelIcon(FName ChannelId, const FChannelIcon& Chosen);

	virtual void SynchronizeProperties() override;
#pragma endregion

private:
#pragma region "Private Variables"
	FChannelIcon Icon;

	//SetChannelIcon으로 마지막에 표시한 값. 매 프레임 불러도 바뀔 때만 계산
	FName ShownChannelId;

	FChannelIcon ShownChoice;

	UPROPERTY(Transient)
	TObjectPtr<UThemeIcon> Picture;
#pragma endregion

#pragma region "Private Functions"
	void ApplyTheme();
#pragma endregion
};

UCLASS(meta = (DisplayName = "Theme Button"))
class STREAMING24_API UThemeButton : public UButton
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamButtonStyle ButtonStyle = EStreamButtonStyle::Secondary;

	//0보다 작으면 양 끝이 반원인 알약 모양
	UPROPERTY(EditAnywhere, Category = "Theme")
	float CornerRadius = -1.f;
#pragma endregion

#pragma region "Public Functions"
	UThemeButton();

	void SetButtonStyle(EStreamButtonStyle InButtonStyle);

	virtual void SynchronizeProperties() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void ApplyTheme();
#pragma endregion
};

UCLASS(meta = (DisplayName = "Theme Progress Bar"))
class STREAMING24_API UThemeProgressBar : public UProgressBar
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//Custom이면 위젯에 지정한 채움 색 사용
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor FillRole = EStreamUIColor::Brand;

	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor TrackRole = EStreamUIColor::SurfaceRaised;
#pragma endregion

#pragma region "Public Functions"
	void SetFillRole(EStreamUIColor InFillRole);

	virtual void SynchronizeProperties() override;
#pragma endregion
};

//손잡이만 그리는 슬라이더. 채워진 막대는 뒤에 겹친 UThemeProgressBar가 표시
UCLASS(meta = (DisplayName = "Theme Slider"))
class STREAMING24_API UThemeSlider : public USlider
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "1"))
	float ThumbSize = 20.f;
#pragma endregion

#pragma region "Public Functions"
	virtual void SynchronizeProperties() override;
#pragma endregion
};

//글 한 줄을 쓰는 칸
UCLASS(meta = (DisplayName = "Theme Editable Text Box"))
class STREAMING24_API UThemeEditableTextBox : public UEditableTextBox
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//0이면 테마의 본문 크기 사용
	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "0"))
	float SizeOverride = 0.f;

	UPROPERTY(EditAnywhere, Category = "Theme")
	float CornerRadius = 10.f;
#pragma endregion

#pragma region "Public Functions"
	virtual void SynchronizeProperties() override;
#pragma endregion
};

//임무에 필요한 조작을 함께 깜빡이게 하는 박자. 0에서 1 사이를 부드럽게 오감
float GetMissionBeat();

struct FKeyHintGroup
{
	//"[키] 행동 [키] 행동" 형식
	FString Hint;

	//지금 할 수 없는 조작이면 false이고 회색으로 표시
	bool bEnabled = true;

	//앞 묶음과 다른 대상에 하는 조작이면 true이고 사이에 선을 그음
	bool bNewSection = false;

	bool operator==(const FKeyHintGroup& Other) const { return bEnabled == Other.bEnabled && bNewSection == Other.bNewSection && Hint.Equals(Other.Hint, ESearchCase::CaseSensitive); }
};

//"[R] 뒤집기 [F] 닦기" 같은 글을 조작 목록으로 표시. 세로면 조작마다 한 줄, 가로면 한 줄에 모두 놓음
//대괄호 안의 키는 키캡으로 그리고 [LMB] [RMB] [MMB](휠 누르기) [Scroll](휠 돌리기)은 그 부분을 칠한 마우스 아이콘으로 그림
UCLASS(meta = (DisplayName = "Key Hint"))
class STREAMING24_API UKeyHintBox : public UStackBox
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamTextStyle TextStyle = EStreamTextStyle::Body;
#pragma endregion

#pragma region "Public Functions"
	UKeyHintBox();

	//묶음 순서대로 표시. MissionKeys에 있는 키의 줄은 지금 임무에 필요한 조작으로 보고 임무 색 외곽선과 깜빡이는 빛으로 강조하고 나머지 줄은 어둡게 함. 세로일 때는 화살표로도 가리킴. 할 수 없는 조작은 강조하지 않음
	//강조가 깜빡이도록 매 프레임 호출
	void SetHints(TConstArrayView<FKeyHintGroup> Groups, TConstArrayView<FName> MissionKeys = {});
#pragma endregion

private:
#pragma region "Private Variables"
	TArray<FKeyHintGroup> ShownGroups;

	TArray<FName> ShownMissionKeys;

	//강조한 줄. 나머지 줄을 어둡게 할 때 제외
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> MissionRows;

	//강조한 줄의 외곽선 밖으로 번지는 빛
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> MissionGlows;

	//강조한 줄을 가리키는 화살표
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> MissionArrows;
#pragma endregion

#pragma region "Private Functions"
	void AddRows(const FString& Source, bool bEnabled);

	void AddRow(const FString& Key, const FString& Label, bool bEnabled);

	void AddDivider();

	UWidget* MakeMissionRow(UWidget& Row);

	void AnimateMissionRows();

	bool IsVertical() const { return GetOrientation() == Orient_Vertical; }

	UWidget* MakeKeycap(const FString& Key, bool bEnabled);

	//본체 위에 누르거나 돌리는 부분을 칠함
	UWidget* MakeMouseIcon(FName Body, FName Part, bool bEnabled);
#pragma endregion
};
