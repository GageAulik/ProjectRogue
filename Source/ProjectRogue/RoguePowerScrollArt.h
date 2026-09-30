#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"

namespace RoguePowerScrollArt
{
inline UTexture2D* Texture()
{
    static TWeakObjectPtr<UTexture2D> Cached;
    if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/PowerScroll/T_PowerScroll.T_PowerScroll"));
    return Cached.Get();
}
// Measured padded bounds of the unchanged generated 1254-square RGBA source.
inline FVector2D UVMin(){return FVector2D(285./1254.,192./1254.);}
inline FVector2D UVSize(){return FVector2D(722./1254.,906./1254.);}
inline float Aspect(){return 722.f/906.f;}
// Whole screen pixels keep the silhouette stroke crisp at either UI scale.
inline float MarkerStroke(float UIScale){return FMath::Max(1.f,FMath::RoundToFloat(1.75f*UIScale))/UIScale;}
}
