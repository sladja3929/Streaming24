// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Theme/StreamUITheme.h"
#include "Data/StreamSettings.h"
#include "Engine/Texture2D.h"
#include "Progress/ChannelState.h"
#include "UI/StreamHudWidget.h"
#include "UI/StreamScreenWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamUITheme, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamUITheme, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

const UStreamUITheme* UStreamUITheme::Get()
{
	const TSoftObjectPtr<UStreamUITheme>& Asset = GetDefault<UStreamSettings>()->UITheme;

	if (const UStreamUITheme* Loaded = Asset.LoadSynchronous())
	{
		return Loaded;
	}

	static bool bWarned = false;

	if (!bWarned)
	{
		bWarned = true;
		DEBUG_LOG(TEXT("UI 테마 에셋을 찾지 못해 클래스 기본값 사용: %s"), *Asset.ToString());
	}

	return GetDefault<UStreamUITheme>();
}

FChannelIcon UStreamUITheme::ResolveChannelIcon(FName ChannelId, const FChannelIcon& Chosen) const
{
	FChannelIcon Icon = Chosen;

	if (!ChannelPictures.Contains(Icon.Picture))
	{
		//전용 아이콘이 없는 채널은 방송 아이콘으로 대신함
		const FName DefaultPicture(TEXT("Channel_") + ChannelId.ToString());
		Icon.Picture = FindIcon(DefaultPicture) ? DefaultPicture : FName(TEXT("Live"));
	}

	if (!ChannelIconColors.Contains(Icon.Color))
	{
		const FName* DefaultColor = DefaultChannelColors.Find(ChannelId);
		Icon.Color = DefaultColor ? *DefaultColor : FName(TEXT("Gray"));
	}

	return Icon;
}

FLinearColor UStreamUITheme::GetColor(EStreamUIColor Role) const
{
	switch (Role)
	{
	case EStreamUIColor::Background:
		return Background;
	case EStreamUIColor::Panel:
		return Panel;
	case EStreamUIColor::Surface:
		return Surface;
	case EStreamUIColor::SurfaceRaised:
		return SurfaceRaised;
	case EStreamUIColor::Text:
		return Text;
	case EStreamUIColor::TextMuted:
		return TextMuted;
	case EStreamUIColor::TextDisabled:
		return TextDisabled;
	case EStreamUIColor::TextInverse:
		return TextInverse;
	case EStreamUIColor::Brand:
		return Brand;
	case EStreamUIColor::BrandHover:
		return BrandHover;
	case EStreamUIColor::BrandPressed:
		return BrandPressed;
	case EStreamUIColor::BrandText:
		return BrandText;
	case EStreamUIColor::Warning:
		return Warning;
	case EStreamUIColor::Positive:
		return Positive;
	case EStreamUIColor::Hold:
		return Hold;
	case EStreamUIColor::Mission:
		return Mission;
	case EStreamUIColor::SiteText:
		return SiteText;
	case EStreamUIColor::SiteTextMuted:
		return SiteTextMuted;
	case EStreamUIColor::SiteCard:
		return SiteCard;
	case EStreamUIColor::SiteLine:
		return SiteLine;
	case EStreamUIColor::ShopBackground:
		return ShopBackground;
	case EStreamUIColor::ShopAccent:
		return ShopAccent;
	case EStreamUIColor::ShopAccentHover:
		return ShopAccentHover;
	case EStreamUIColor::ShopAccentPressed:
		return ShopAccentPressed;
	case EStreamUIColor::ForecastBackground:
		return ForecastBackground;
	case EStreamUIColor::ForecastAccent:
		return ForecastAccent;
	case EStreamUIColor::ForecastWet:
		return ForecastWet;
	case EStreamUIColor::ChartSubscribers:
		return ChartSubscribers;
	case EStreamUIColor::ChartRevenue:
		return ChartRevenue;
	case EStreamUIColor::Custom:
		break;
	}

	return FLinearColor::White;
}

EStreamUIColor UStreamUITheme::GetContentColor(EStreamButtonStyle Style)
{
	switch (Style)
	{
	case EStreamButtonStyle::Selected:
		return EStreamUIColor::TextInverse;
	case EStreamButtonStyle::ShopPrimary:
	case EStreamButtonStyle::SiteSelected:
		return EStreamUIColor::SiteCard;
	case EStreamButtonStyle::SiteSecondary:
	case EStreamButtonStyle::SiteGhost:
		return EStreamUIColor::SiteText;
	case EStreamButtonStyle::Danger:
		return EStreamUIColor::BrandText;
	case EStreamButtonStyle::Primary:
	case EStreamButtonStyle::Secondary:
	case EStreamButtonStyle::Ghost:
		break;
	}

	return EStreamUIColor::Text;
}
