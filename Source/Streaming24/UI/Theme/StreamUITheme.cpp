// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Theme/StreamUITheme.h"
#include "Data/StreamSettings.h"
#include "Engine/Texture2D.h"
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
	case EStreamUIColor::Custom:
		break;
	}

	return FLinearColor::White;
}
