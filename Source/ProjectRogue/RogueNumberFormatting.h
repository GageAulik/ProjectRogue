#pragma once

#include "CoreMinimal.h"

/** Display-only rounding; combat and saved values retain their full precision. */
namespace RogueNumberFormatting
{
    inline double RoundWhole(double Value)
    {
        const double Magnitude=FMath::FloorToDouble(FMath::Abs(Value)+.5);
        return Magnitude==0.?0.:Value<0.?-Magnitude:Magnitude;
    }
    inline FString Whole(double Value)
    {return FString::Printf(TEXT("%.0f"),RoundWhole(Value));}
    inline FString SignedWhole(double Value)
    {const double Rounded=RoundWhole(Value);return (Rounded<0.?TEXT(""):TEXT("+"))+Whole(Rounded);}
    inline FString Seconds(double Value,int32 Precision=3)
    {
        FString Result=FString::Printf(TEXT("%.*f"),Precision,Value);
        while(Result.Contains(TEXT("."))&&Result.EndsWith(TEXT("0")))Result.LeftChopInline(1);
        if(Result.EndsWith(TEXT(".")))Result.LeftChopInline(1);
        return Result+TEXT("s");
    }
    inline FString SecondsComparison(double Before,double After)
    {
        // Increase precision only when a real change would otherwise disappear.
        int32 Precision=3;
        while(Precision<6&&Before!=After&&Seconds(Before,Precision)==Seconds(After,Precision))++Precision;
        return Seconds(Before,Precision)+TEXT(" → ")+Seconds(After,Precision);
    }
    inline FString WholeComparison(double Before,double After,const TCHAR* Unit)
    {
        const double From=RoundWhole(Before),To=RoundWhole(After);
        return FString::Printf(TEXT("%s%s  (%s%s → %s%s)"),*SignedWhole(To-From),Unit,*Whole(From),Unit,*Whole(To),Unit);
    }
}
