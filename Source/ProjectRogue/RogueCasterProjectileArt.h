#pragma once
#include "CoreMinimal.h"

// Measured on the original, unchanged 1254-square EmberBolt.png. The artwork
// crosses equal atlas rows; each crop instead shares the bright core's anchor.
namespace RogueCasterProjectileArt
{
    constexpr int32 SourceSize=1254,FrameCount=4,CropX=400,CropWidth=448,CropHeight=224;
    constexpr int32 CoreX=749;
    constexpr int32 CoreY[FrameCount]={241,530,812,1081};
    constexpr float WorldPerPixel=32.f/192.f;
    constexpr float Width=CropWidth*WorldPerPixel,Height=CropHeight*WorldPerPixel,FramesPerSecond=10.f;
    inline FVector2D UVMin(int32 Frame)
    {return FVector2D(double(CropX)/SourceSize,double(CoreY[FMath::Clamp(Frame,0,FrameCount-1)]-CropHeight/2)/SourceSize);}
    inline FVector2D UVSize(){return FVector2D(double(CropWidth)/SourceSize,double(CropHeight)/SourceSize);}
    inline FVector CoreLocal(){return FVector((double(CoreX-CropX)/CropWidth-.5)*100.,0,0);}
}
