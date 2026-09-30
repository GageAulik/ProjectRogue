#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"

namespace RogueScarcityArt
{
inline UTexture2D* SpringTexture()
{
    static TWeakObjectPtr<UTexture2D> Cached;
    if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Scarcity/T_AmbrosialSpring.T_AmbrosialSpring"));
    return Cached.Get();
}
// The unchanged 1254px source has meaningful alpha in (282,321)-(973,1079).
// Sixteen pixels of transparent crop padding protect all leaves and the bowl.
inline FVector2D SpringUVMin(){return FVector2D(266./1254.,305./1254.);}
inline FVector2D SpringUVSize(){return FVector2D(724./1254.,790./1254.);}
inline FVector2D SpringAnchor(){return FVector2D(.495,.965);}
inline float SpringAspect(){return 724.f/790.f;}
}
