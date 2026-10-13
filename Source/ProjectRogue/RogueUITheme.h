#pragma once

#include "CoreMinimal.h"

/** Drawing roles are explicit so ordinary controls never borrow a power painting. */
enum class ERogueUIFrameRole : uint8
{
    Menu,
    Panel,
    Button,
    Slot,
    TraitDiamond,
    ProtectedPowerCard
};

namespace RogueUITheme
{
    struct FRegion
    {
        FIntPoint Canvas;
        FIntRect Pixels;
        FVector2D UV() const { return FVector2D(double(Pixels.Min.X)/Canvas.X,double(Pixels.Min.Y)/Canvas.Y); }
        FVector2D Span() const { return FVector2D(double(Pixels.Width())/Canvas.X,double(Pixels.Height())/Canvas.Y); }
    };

    // Frozen visible source regions from UIOverhaul-20261013/Implementation.
    // These omit transparent margins only; fixed ornaments are never nine-sliced.
    inline const FRegion Menu{{1670,941},{72,18,1597,922}};
    inline const FRegion Banner{{2172,724},{22,161,2139,562}};
    inline const FRegion Button{{2001,786},{217,274,1783,505}};
    inline const FRegion Slot{{1254,1254},{114,116,1140,1137}};
    inline const FRegion Trait{{1254,1254},{94,92,1160,1163}};

    inline FBox2D Fit(const FRegion& Region,float X,float Y,float W,float H)
    {
        const double Scale=FMath::Min(FMath::Max(0.f,W)/Region.Pixels.Width(),FMath::Max(0.f,H)/Region.Pixels.Height());
        const FVector2D Size(Region.Pixels.Width()*Scale,Region.Pixels.Height()*Scale);
        const FVector2D At=FVector2D(X,Y)+(FVector2D(W,H)-Size)*.5;
        return FBox2D(At,At+Size);
    }

    inline bool IsProtectedPowerCard(float W,float H)
    {
        return H>400.f&&FMath::IsNearlyEqual(W/H,4.f/7.f,.012f);
    }

    inline constexpr float SlotRimInset=.075f;
}
