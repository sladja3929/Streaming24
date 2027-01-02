// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Theme/ThemeWidgets.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/StackBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Misc/App.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogThemeWidgets, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogThemeWidgets, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//채널 아이콘의 지름에 대한 그림의 크기
	constexpr float ChannelPictureScale = 0.62f;

	FLinearColor GetThemeColor(EStreamUIColor Role, float Opacity = 1.f)
	{
		return UStreamUITheme::Get()->GetColor(Role).CopyWithNewOpacity(Opacity);
	}

	//Radius가 0보다 작으면 알약 모양
	FSlateBrush MakeRoundedBrush(const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f, FVector2f Size = FVector2f::ZeroVector)
	{
		if (Radius < 0.f)
		{
			//반지름을 넘기지 않는 생성자가 높이의 절반을 반지름으로 씀
			return FSlateRoundedBoxBrush(Fill, Outline, OutlineWidth, Size);
		}

		return FSlateRoundedBoxBrush(Fill, Radius, Outline, OutlineWidth, Size);
	}
}

void UThemeTextBlock::SetColorRole(EStreamUIColor InColorRole)
{
	ColorRole = InColorRole;

	if (ColorRole != EStreamUIColor::Custom)
	{
		SetColorAndOpacity(GetThemeColor(ColorRole));
	}
}

void UThemeTextBlock::SynchronizeProperties()
{
	const FSlateFontInfo* ThemeFont = UStreamUITheme::Get()->Fonts.Find(TextStyle);

	if (ThemeFont && TextStyle != EStreamTextStyle::Custom)
	{
		FSlateFontInfo NewFont = *ThemeFont;

		if (SizeOverride > 0.f)
		{
			NewFont.Size = SizeOverride;
		}

		SetFont(NewFont);
	}

	SetColorRole(ColorRole);
	Super::SynchronizeProperties();
}

void UThemeBorder::SetFill(EStreamUIColor InFillRole, float InOpacity)
{
	if (FillRole != InFillRole || FillOpacity != InOpacity)
	{
		FillRole = InFillRole;
		FillOpacity = InOpacity;
		ApplyTheme();
	}
}

void UThemeBorder::SetOutline(EStreamUIColor InOutlineRole, float InWidth)
{
	if (OutlineRole != InOutlineRole || OutlineWidth != InWidth)
	{
		OutlineRole = InOutlineRole;
		OutlineWidth = InWidth;
		ApplyTheme();
	}
}

void UThemeBorder::SynchronizeProperties()
{
	ApplyTheme();
	Super::SynchronizeProperties();
}

void UThemeBorder::ApplyTheme()
{
	//Custom이면 코드가 SetBrushColor로 바꾸는 색을 그대로 보여 주도록 흰 바탕을 씀
	const FLinearColor Fill = GetThemeColor(FillRole, FillOpacity);
	//테두리가 없어도 모서리의 계단 지우기에 테두리색이 섞이므로 바탕색으로 둠
	SetBrush(MakeRoundedBrush(Fill, CornerRadius, OutlineWidth > 0.f ? GetThemeColor(OutlineRole, 1.f) : Fill, OutlineWidth));

	if (FillRole != EStreamUIColor::Custom)
	{
		SetBrushColor(FLinearColor::White);
	}
}

void UThemeIcon::SetIcon(FName InIconName)
{
	if (IconName != InIconName)
	{
		IconName = InIconName;
		ApplyTheme();
	}
}

void UThemeIcon::SetColorRole(EStreamUIColor InColorRole)
{
	if (ColorRole != InColorRole)
	{
		ColorRole = InColorRole;
		ApplyTheme();
	}
}

void UThemeIcon::SynchronizeProperties()
{
	ApplyTheme();
	Super::SynchronizeProperties();
}

void UThemeIcon::ApplyTheme()
{
	const FStreamUIIcon* Icon = UStreamUITheme::Get()->FindIcon(IconName);

	if (!Icon)
	{
		SetBrush(FSlateNoResource(FVector2f(IconSize)));
		return;
	}

	FSlateBrush NewBrush;
	NewBrush.SetResourceObject(Icon->Texture);
	NewBrush.ImageSize = FVector2f(IconSize);
	SetBrush(NewBrush);
	SetColorAndOpacity(ColorRole == EStreamUIColor::Custom ? Icon->Tint : GetThemeColor(ColorRole));
}

void UThemeChannelIcon::SetIcon(const FChannelIcon& InIcon)
{
	ShownChannelId = NAME_None;

	if (!Picture)
	{
		Picture = NewObject<UThemeIcon>(this);
		Picture->IconSize = Diameter * ChannelPictureScale;
		SetContent(Picture);
	}
	else if (Icon == InIcon)
	{
		return;
	}

	Icon = InIcon;
	Picture->SetIcon(Icon.Picture);
	ApplyTheme();
}

void UThemeChannelIcon::SetChannelIcon(FName ChannelId, const FChannelIcon& Chosen)
{
	if (ShownChannelId == ChannelId && ShownChoice == Chosen)
	{
		return;
	}

	SetIcon(UStreamUITheme::Get()->ResolveChannelIcon(ChannelId, Chosen));
	ShownChannelId = ChannelId;
	ShownChoice = Chosen;
}

void UThemeChannelIcon::SynchronizeProperties()
{
	ApplyTheme();
	Super::SynchronizeProperties();
}

void UThemeChannelIcon::ApplyTheme()
{
	const FLinearColor* Color = UStreamUITheme::Get()->ChannelIconColors.Find(Icon.Color);
	const FLinearColor Fill = Color ? *Color : GetThemeColor(EStreamUIColor::SurfaceRaised);
	SetBrush(MakeRoundedBrush(Fill, -1.f, Fill));
	SetPadding(FMargin(Diameter * (1.f - ChannelPictureScale) * 0.5f));
}

UThemeButton::UThemeButton()
{
	//눌러도 포커스가 화면에 남아 닫기 키(ESC)를 계속 화면이 받음
	InitIsFocusable(false);
}

void UThemeButton::SetButtonStyle(EStreamButtonStyle InButtonStyle)
{
	if (ButtonStyle != InButtonStyle)
	{
		ButtonStyle = InButtonStyle;
		ApplyTheme();
	}
}

void UThemeButton::SynchronizeProperties()
{
	ApplyTheme();
	Super::SynchronizeProperties();
}

void UThemeButton::ApplyTheme()
{
	FLinearColor Normal = GetThemeColor(EStreamUIColor::Surface);
	FLinearColor Hovered = GetThemeColor(EStreamUIColor::SurfaceRaised);
	FLinearColor Pressed = GetThemeColor(EStreamUIColor::Panel);
	FLinearColor Disabled = GetThemeColor(EStreamUIColor::SurfaceRaised, 0.6f);
	FLinearColor Outline = FLinearColor::Transparent;

	switch (ButtonStyle)
	{
	case EStreamButtonStyle::Primary:
		Normal = GetThemeColor(EStreamUIColor::Brand);
		Hovered = GetThemeColor(EStreamUIColor::BrandHover);
		Pressed = GetThemeColor(EStreamUIColor::BrandPressed);
		break;
	case EStreamButtonStyle::Ghost:
		Normal = FLinearColor::Transparent;
		Disabled = Normal;
		break;
	case EStreamButtonStyle::Selected:
		Normal = GetThemeColor(EStreamUIColor::Text);
		Hovered = Normal;
		Pressed = GetThemeColor(EStreamUIColor::TextMuted);
		//글이 어두운색이라 못 쓰는 동안에도 바탕을 밝게 둠
		Disabled = GetThemeColor(EStreamUIColor::TextMuted);
		break;
	case EStreamButtonStyle::ShopPrimary:
		Normal = GetThemeColor(EStreamUIColor::ShopAccent);
		Hovered = GetThemeColor(EStreamUIColor::ShopAccentHover);
		Pressed = GetThemeColor(EStreamUIColor::ShopAccentPressed);
		Disabled = GetThemeColor(EStreamUIColor::SiteLine);
		break;
	case EStreamButtonStyle::SiteSecondary:
		Normal = GetThemeColor(EStreamUIColor::SiteCard);
		Hovered = GetThemeColor(EStreamUIColor::SiteLine, 0.5f);
		Pressed = GetThemeColor(EStreamUIColor::SiteLine);
		Disabled = GetThemeColor(EStreamUIColor::SiteLine);
		Outline = Pressed;
		break;
	case EStreamButtonStyle::SiteGhost:
		Normal = FLinearColor::Transparent;
		Hovered = GetThemeColor(EStreamUIColor::SiteText, 0.08f);
		Pressed = GetThemeColor(EStreamUIColor::SiteText, 0.16f);
		Disabled = Normal;
		break;
	case EStreamButtonStyle::SiteSelected:
		Normal = GetThemeColor(EStreamUIColor::SiteText);
		Hovered = Normal;
		Pressed = Normal;
		Disabled = Normal;
		break;
	case EStreamButtonStyle::Danger:
		Normal = GetThemeColor(EStreamUIColor::Brand, 0.12f);
		Hovered = GetThemeColor(EStreamUIColor::Brand, 0.28f);
		Pressed = GetThemeColor(EStreamUIColor::Brand, 0.4f);
		Outline = GetThemeColor(EStreamUIColor::BrandText, 0.7f);
		break;
	case EStreamButtonStyle::Secondary:
		break;
	}

	//못 쓰는 동안에는 위험 표시가 아니라 다른 회색 버튼과 같은 모습
	const FLinearColor DisabledOutline = ButtonStyle == EStreamButtonStyle::Danger ? FLinearColor::Transparent : Outline;
	const float OutlineWidth = Outline.A > 0.f ? 1.5f : 0.f;

	FButtonStyle NewStyle;
	NewStyle.SetNormal(MakeRoundedBrush(Normal, CornerRadius, Outline, OutlineWidth));
	NewStyle.SetHovered(MakeRoundedBrush(Hovered, CornerRadius, Outline, OutlineWidth));
	NewStyle.SetPressed(MakeRoundedBrush(Pressed, CornerRadius, Outline, OutlineWidth));
	NewStyle.SetDisabled(MakeRoundedBrush(Disabled, CornerRadius, DisabledOutline, OutlineWidth));
	//글 색은 안에 든 위젯이 직접 정함
	NewStyle.SetNormalForeground(FSlateColor::UseForeground());
	NewStyle.SetHoveredForeground(FSlateColor::UseForeground());
	NewStyle.SetPressedForeground(FSlateColor::UseForeground());
	NewStyle.SetDisabledForeground(FSlateColor::UseForeground());
	NewStyle.SetNormalPadding(FMargin(0.f));
	NewStyle.SetPressedPadding(FMargin(0.f));
	SetStyle(NewStyle);
	SetBackgroundColor(FLinearColor::White);
	SetColorAndOpacity(FLinearColor::White);
}

void UThemeEditableTextBox::SynchronizeProperties()
{
	FEditableTextBoxStyle NewStyle = GetWidgetStyle();

	if (const FSlateFontInfo* ThemeFont = UStreamUITheme::Get()->Fonts.Find(EStreamTextStyle::Body))
	{
		FSlateFontInfo NewFont = *ThemeFont;

		if (SizeOverride > 0.f)
		{
			NewFont.Size = SizeOverride;
		}

		NewStyle.SetFont(NewFont);
	}

	const FLinearColor Fill = GetThemeColor(EStreamUIColor::Background);
	const FLinearColor TextColor = GetThemeColor(EStreamUIColor::Text);
	NewStyle.SetBackgroundImageNormal(MakeRoundedBrush(Fill, CornerRadius, GetThemeColor(EStreamUIColor::SurfaceRaised), 2.f));
	NewStyle.SetBackgroundImageHovered(MakeRoundedBrush(Fill, CornerRadius, GetThemeColor(EStreamUIColor::TextDisabled), 2.f));
	NewStyle.SetBackgroundImageFocused(MakeRoundedBrush(Fill, CornerRadius, TextColor, 2.f));
	NewStyle.SetBackgroundImageReadOnly(MakeRoundedBrush(Fill, CornerRadius));
	NewStyle.SetBackgroundColor(FLinearColor::White);
	NewStyle.SetForegroundColor(TextColor);
	NewStyle.SetFocusedForegroundColor(TextColor);
	NewStyle.SetPadding(FMargin(16.f, 12.f));
	SetWidgetStyle(NewStyle);
	Super::SynchronizeProperties();
}

void UThemeProgressBar::SetFillRole(EStreamUIColor InFillRole)
{
	//매 프레임 불리므로 바뀌었을 때만 적용
	if (FillRole != InFillRole)
	{
		FillRole = InFillRole;
		SynchronizeProperties();
	}
}

void UThemeProgressBar::SynchronizeProperties()
{
	FProgressBarStyle NewStyle;
	NewStyle.SetBackgroundImage(MakeRoundedBrush(GetThemeColor(TrackRole), -1.f));
	NewStyle.SetFillImage(MakeRoundedBrush(FLinearColor::White, -1.f));
	NewStyle.SetMarqueeImage(MakeRoundedBrush(FLinearColor::White, -1.f));
	NewStyle.SetEnableFillAnimation(false);
	SetWidgetStyle(NewStyle);

	if (FillRole != EStreamUIColor::Custom)
	{
		SetFillColorAndOpacity(GetThemeColor(FillRole));
	}

	Super::SynchronizeProperties();
}

void UThemeSlider::SynchronizeProperties()
{
	const FVector2f Size(ThumbSize);
	FSliderStyle NewStyle;
	NewStyle.SetNormalBarImage(FSlateNoResource());
	NewStyle.SetHoveredBarImage(FSlateNoResource());
	NewStyle.SetDisabledBarImage(FSlateNoResource());
	NewStyle.SetNormalThumbImage(MakeRoundedBrush(GetThemeColor(EStreamUIColor::Brand), -1.f, FLinearColor::Transparent, 0.f, Size));
	NewStyle.SetHoveredThumbImage(MakeRoundedBrush(GetThemeColor(EStreamUIColor::BrandHover), -1.f, FLinearColor::Transparent, 0.f, Size));
	NewStyle.SetDisabledThumbImage(MakeRoundedBrush(GetThemeColor(EStreamUIColor::TextDisabled), -1.f, FLinearColor::Transparent, 0.f, Size));
	NewStyle.SetBarThickness(0.f);
	SetWidgetStyle(NewStyle);
	SetSliderHandleColor(FLinearColor::White);
	Super::SynchronizeProperties();
}

float GetMissionBeat()
{
	constexpr double Period = 0.9;
	return static_cast<float>(0.5 + 0.5 * FMath::Cos(FMath::Fmod(FApp::GetCurrentTime(), Period) / Period * UE_DOUBLE_TWO_PI));
}

UKeyHintBox::UKeyHintBox()
{
	SetOrientation(Orient_Vertical);
}

void UKeyHintBox::SetHints(TConstArrayView<FKeyHintGroup> Groups, TConstArrayView<FName> MissionKeys)
{
	//매 프레임 불리므로 바뀌었을 때만 다시 만듦
	if (ShownGroups == Groups && ShownMissionKeys == MissionKeys)
	{
		AnimateMissionRows();
		return;
	}

	ShownGroups = Groups;
	ShownMissionKeys = MissionKeys;
	MissionRows.Reset();
	MissionGlows.Reset();
	MissionArrows.Reset();
	ClearChildren();

	for (const FKeyHintGroup& Group : ShownGroups)
	{
		if (Group.bNewSection && GetChildrenCount() > 0)
		{
			AddDivider();
		}

		AddRows(Group.Hint, Group.bEnabled);
	}

	if (!MissionRows.IsEmpty())
	{
		for (UWidget* Child : GetAllChildren())
		{
			Child->SetRenderOpacity(MissionRows.Contains(Child) ? 1.f : 0.45f);
		}
	}

	AnimateMissionRows();
}

void UKeyHintBox::AddRows(const FString& Source, bool bEnabled)
{
	FString Key;
	int32 Position = 0;

	while (Position < Source.Len())
	{
		const int32 Open = Source.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, Position);
		const int32 Close = Open == INDEX_NONE ? INDEX_NONE : Source.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Open);

		//짝이 맞는 대괄호가 더 없으면 나머지는 모두 마지막 키의 글
		if (Close == INDEX_NONE)
		{
			AddRow(Key, Source.Mid(Position), bEnabled);
			return;
		}

		AddRow(Key, Source.Mid(Position, Open - Position), bEnabled);
		Key = Source.Mid(Open + 1, Close - Open - 1);
		Position = Close + 1;
	}

	AddRow(Key, FString(), bEnabled);
}

void UKeyHintBox::AddRow(const FString& Key, const FString& Label, bool bEnabled)
{
	//첫 키보다 앞에 있는 글
	if (Key.IsEmpty())
	{
		return;
	}

	const bool bVertical = IsVertical();
	const bool bFirst = GetChildrenCount() == 0;
	UHorizontalBox* Row = NewObject<UHorizontalBox>(this);
	USizeBox* KeySpace = NewObject<USizeBox>(this);

	if (bVertical)
	{
		//키캡 폭이 달라도 행동 글의 시작 위치가 맞게 자리 폭을 고정
		KeySpace->SetMinDesiredWidth(34.f);
	}

	const bool bMission = bEnabled && ShownMissionKeys.Contains(FName(*Key));
	const EStreamUIColor Color = bEnabled ? EStreamUIColor::Text : EStreamUIColor::TextDisabled;
	CastChecked<USizeBoxSlot>(KeySpace->SetContent(MakeKeycap(Key, bEnabled)))->SetHorizontalAlignment(HAlign_Center);

	UHorizontalBoxSlot* KeySlot = Row->AddChildToHorizontalBox(KeySpace);
	KeySlot->SetPadding(FMargin(0.f, 0.f, bVertical ? 11.f : 6.f, 0.f));
	KeySlot->SetVerticalAlignment(VAlign_Center);

	UThemeTextBlock* TextBlock = NewObject<UThemeTextBlock>(this);
	TextBlock->TextStyle = TextStyle;
	TextBlock->ColorRole = Color;
	TextBlock->SetText(FText::FromString(Label.TrimStartAndEnd()));
	Row->AddChildToHorizontalBox(TextBlock)->SetVerticalAlignment(VAlign_Center);

	UStackBoxSlot* RowSlot = AddChildToStackBox(bMission ? MakeMissionRow(*Row) : Row);
	RowSlot->SetVerticalAlignment(VAlign_Center);
	RowSlot->SetPadding(bFirst ? FMargin(0.f) : bVertical ? FMargin(0.f, 9.f, 0.f, 0.f) : FMargin(18.f, 0.f, 0.f, 0.f));
}

UWidget* UKeyHintBox::MakeMissionRow(UWidget& Row)
{
	UOverlay* Stack = NewObject<UOverlay>(this);

	//다른 줄과 키·글의 위치가 어긋나지 않게 외곽선만 줄 밖으로 넓힘
	const auto AddFrame = [this, Stack](float FillOpacity, float OutlineWidth, float Spread)
	{
		UThemeBorder* Frame = NewObject<UThemeBorder>(this);
		Frame->FillRole = EStreamUIColor::Mission;
		Frame->FillOpacity = FillOpacity;
		Frame->CornerRadius = 9.f + Spread;
		Frame->OutlineRole = EStreamUIColor::Mission;
		Frame->OutlineWidth = OutlineWidth;

		UOverlaySlot* FrameSlot = Stack->AddChildToOverlay(Frame);
		FrameSlot->SetHorizontalAlignment(HAlign_Fill);
		FrameSlot->SetVerticalAlignment(VAlign_Fill);
		FrameSlot->SetPadding(FMargin(-10.f - Spread, -6.f - Spread, -12.f - Spread, -6.f - Spread));
		return Frame;
	};

	MissionGlows.Add(AddFrame(0.25f, 5.f, 5.f));
	AddFrame(0.12f, 3.f, 0.f);
	Stack->AddChildToOverlay(&Row)->SetVerticalAlignment(VAlign_Center);

	//가로 목록에서는 화살표가 옆 조작을 가리키는 것처럼 보여 외곽선만 씀
	if (!IsVertical())
	{
		MissionRows.Add(Stack);
		return Stack;
	}

	UThemeIcon* Arrow = NewObject<UThemeIcon>(this);
	Arrow->IconName = TEXT("Play");
	Arrow->ColorRole = EStreamUIColor::Mission;
	Arrow->IconSize = 46.f;
	//왼쪽의 줄을 가리킴
	Arrow->SetRenderTransformAngle(180.f);
	MissionArrows.Add(Arrow);

	UHorizontalBox* Line = NewObject<UHorizontalBox>(this);
	Line->AddChildToHorizontalBox(Stack)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* ArrowSlot = Line->AddChildToHorizontalBox(Arrow);
	//화살표가 줄보다 커서 줄 높이가 늘지 않게 위아래를 줄임
	ArrowSlot->SetPadding(FMargin(18.f, -10.f, 6.f, -10.f));
	ArrowSlot->SetVerticalAlignment(VAlign_Center);
	MissionRows.Add(Line);
	return Line;
}

void UKeyHintBox::AnimateMissionRows()
{
	const float Beat = GetMissionBeat();

	for (UWidget* Glow : MissionGlows)
	{
		Glow->SetRenderOpacity(Beat);
	}

	for (UWidget* Arrow : MissionArrows)
	{
		//밝아질 때 줄 쪽으로 다가감
		Arrow->SetRenderTranslation(FVector2D(FMath::Lerp(14.0, 0.0, static_cast<double>(Beat)), 0.0));
	}
}

void UKeyHintBox::AddDivider()
{
	UThemeBorder* Line = NewObject<UThemeBorder>(this);
	Line->FillRole = EStreamUIColor::SurfaceRaised;
	Line->CornerRadius = 0.f;

	const bool bVertical = IsVertical();
	USizeBox* LineSize = NewObject<USizeBox>(this);

	if (bVertical)
	{
		LineSize->SetHeightOverride(1.f);
	}
	else
	{
		LineSize->SetWidthOverride(1.f);
	}

	LineSize->SetContent(Line);
	AddChildToStackBox(LineSize)->SetPadding(bVertical ? FMargin(0.f, 10.f, 0.f, 1.f) : FMargin(18.f, 0.f, 0.f, 0.f));
}

UWidget* UKeyHintBox::MakeKeycap(const FString& Key, bool bEnabled)
{
	struct FMouseKey
	{
		const TCHAR* Key;
		const TCHAR* Body;
		const TCHAR* Part;
	};

	static constexpr FMouseKey MouseKeys[] =
	{
		{ TEXT("LMB"), TEXT("Mouse"), TEXT("MouseLeft") },
		{ TEXT("RMB"), TEXT("Mouse"), TEXT("MouseRight") },
		{ TEXT("MMB"), TEXT("MouseBody"), TEXT("MouseWheel") },
		{ TEXT("Scroll"), TEXT("MouseScroll"), TEXT("MouseScrollWheel") }
	};

	for (const FMouseKey& MouseKey : MouseKeys)
	{
		if (Key == MouseKey.Key)
		{
			return MakeMouseIcon(MouseKey.Body, MouseKey.Part, bEnabled);
		}
	}

	UThemeTextBlock* TextBlock = NewObject<UThemeTextBlock>(this);
	TextBlock->TextStyle = EStreamTextStyle::Badge;
	TextBlock->ColorRole = bEnabled ? EStreamUIColor::TextInverse : EStreamUIColor::TextDisabled;
	TextBlock->SetText(FText::FromString(Key));

	UThemeBorder* Keycap = NewObject<UThemeBorder>(this);
	Keycap->FillRole = bEnabled ? EStreamUIColor::Text : EStreamUIColor::SurfaceRaised;
	Keycap->CornerRadius = 7.f;
	Keycap->SetPadding(FMargin(10.f, 4.f));
	Keycap->SetHorizontalAlignment(HAlign_Center);
	Keycap->SetVerticalAlignment(VAlign_Center);
	Keycap->SetContent(TextBlock);
	return Keycap;
}

UWidget* UKeyHintBox::MakeMouseIcon(FName Body, FName Part, bool bEnabled)
{
	UOverlay* Stack = NewObject<UOverlay>(this);

	for (const FName Name : { Body, Part })
	{
		UThemeIcon* Icon = NewObject<UThemeIcon>(this);
		Icon->IconName = Name;
		Icon->ColorRole = !bEnabled ? EStreamUIColor::TextDisabled : Name == Part ? EStreamUIColor::Brand : EStreamUIColor::Text;
		Icon->IconSize = 26.f;
		Stack->AddChildToOverlay(Icon);
	}

	return Stack;
}
