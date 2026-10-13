#pragma once

#include "CoreMinimal.h"

/** Approved concept's log-fed fire, shared by the saved lobby prop and its menu. */
namespace RogueCampfireArt
{
inline constexpr int32 FrameCount=8;
inline constexpr double FramesPerSecond=8.;
inline constexpr const TCHAR* FlameTexture=TEXT("/Game/Art/Campfire20261013/T_FlameLoop.T_FlameLoop");
inline constexpr const TCHAR* LoopTexture=FlameTexture;
inline constexpr const TCHAR* HearthTexture=TEXT("/Game/Art/Campfire20261013/T_LogBase.T_LogBase");

struct FImage
{
    const TCHAR* Texture;
    FIntPoint Canvas;
    FIntRect Rect;
    FVector2D NativeSize;
    FVector2D Pivot;
    FLinearColor Crop() const
    {
        return FLinearColor(float(Rect.Min.X)/Canvas.X,float(Rect.Min.Y)/Canvas.Y,
            float(Rect.Width())/Canvas.X,float(Rect.Height())/Canvas.Y);
    }
};

inline int32 FrameAt(double Clock)
{
    return FMath::FloorToInt(FMath::Fmod(FMath::Max(0.,Clock),FrameCount/FramesPerSecond)*FramesPerSecond)%FrameCount;
}

inline const FImage& Flame(int32 Frame)
{
    // Every pose uses the new fire, including pose zero. Source rectangles
    // register a common foot; the logs and actor transforms remain stationary.
    // The render pivot seats the flame five logical pixels into the log pile.
    static const FImage Images[]={
        {LoopTexture,{1774,887},{94,22,354,406},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{537,22,797,406},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{981,22,1241,406},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{1424,22,1684,406},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{94,440,354,824},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{537,440,797,824},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{981,440,1241,824},{44,50},{.5,.9}},
        {LoopTexture,{1774,887},{1424,440,1684,824},{44,50},{.5,.9}}
    };
    return Images[FMath::Clamp(Frame,0,FrameCount-1)];
}

inline const FImage& Hearth()
{
    static const FImage Image={HearthTexture,{2171,724},{374,202,1824,588},{59,17},{.5,.95}};
    return Image;
}

inline FVector2D FlameOffsetFromHearth(){return FVector2D(0,-15);}
}
