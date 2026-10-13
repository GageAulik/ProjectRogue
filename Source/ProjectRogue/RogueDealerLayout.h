#pragma once
#include "CoreMinimal.h"

/** Shared logical-pixel grid for the dealer and its pinned gear comparison. */
namespace RogueDealerLayout
{
    constexpr int32 Columns=3;
    constexpr float CardPadding=16.f;
    inline FBox2D OffersPanel() { return FBox2D(FVector2D(72,192),FVector2D(896,834)); }
    inline FBox2D ComparisonHeader() { return FBox2D(FVector2D(918,192),FVector2D(1368,282)); }
    inline FBox2D Comparison() { return FBox2D(FVector2D(918,294),FVector2D(1368,778)); }
    inline FBox2D Card(int32 Index,float ReadingScale)
    {
        const float Growth=FMath::Clamp((ReadingScale-1.f)/.35f,0.f,1.f);
        const float Height=212.f+12.f*Growth;
        const FVector2D P(96.f+(Index%Columns)*264.f,294.f+(Index/Columns)*(Height+16.f));
        return FBox2D(P,P+FVector2D(248,Height));
    }
    inline FBox2D Purchase(int32 Index,float ReadingScale)
    {
        const FBox2D B=Card(Index,ReadingScale);
        const float Height=36.f+6.f*FMath::Clamp((ReadingScale-1.f)/.35f,0.f,1.f);
        return FBox2D(FVector2D(B.Min.X+CardPadding,B.Max.Y-CardPadding-Height),B.Max-FVector2D(CardPadding,CardPadding));
    }
    inline FBox2D StockMessage() { return FBox2D(FVector2D(96,780),FVector2D(634,822)); }
    inline FBox2D Refresh() { return FBox2D(FVector2D(650,780),FVector2D(872,822)); }
    inline FBox2D Ring(int32 Index)
    {
        const FVector2D P(934.f+Index*217.f,792.f);
        return FBox2D(P,P+FVector2D(201,42));
    }
}
