// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//금액을 화면에 표시할 글로 변환. 진행 상태의 금액은 모두 달러이며, 나라별 통화 표시를 넣을 때는 여기만 바꿈
namespace MoneyFormat
{
	//센트까지 반올림한 값. 표시가 바뀌었는지 비교하는 용도
	inline int64 ToCents(double Amount)
	{
		return FMath::RoundToInt64(Amount * 100.0);
	}

	//센트가 없으면 정수로 표시. 예: $600, $8.50, -$13.40. bAlwaysSign이면 0보다 큰 금액에 +를 붙임
	inline FText Text(double Amount, bool bAlwaysSign = false)
	{
		const int64 Cents = ToCents(Amount);
		const int32 Digits = Cents % 100 == 0 ? 0 : 2;
		const FNumberFormattingOptions Options = FNumberFormattingOptions().SetMinimumFractionalDigits(Digits).SetMaximumFractionalDigits(Digits);
		const FText Number = FText::AsNumber(FMath::Abs(Cents) / 100.0, &Options);

		if (Cents < 0)
		{
			return FText::Format(INVTEXT("-${0}"), Number);
		}

		return FText::Format(bAlwaysSign && Cents > 0 ? INVTEXT("+${0}") : INVTEXT("${0}"), Number);
	}
}
