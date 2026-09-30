#pragma once
#include "RogueAscensionArt.h"
#include "MaterialShaderPrecompileMode.h"

namespace RogueDivineSparkArt
{
inline UTexture2D* Texture()
{
    static TWeakObjectPtr<UTexture2D> Cached;
    if(!Cached.IsValid())Cached=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/PowerAscension/T_DivineSpark.T_DivineSpark"));
    return Cached.Get();
}
inline FVector2D UVMin(){return RogueAscensionArt::Region(RogueAscensionArt::EForm::DivineSpark,2).UVMin;}
inline FVector2D UVSize(){return RogueAscensionArt::Region(RogueAscensionArt::EForm::DivineSpark,2).UVSize;}
inline float Aspect(){return RogueAscensionArt::Aspect(RogueAscensionArt::EForm::DivineSpark);}
inline UMaterialInterface* MarkerMaterial()
{
    static TWeakObjectPtr<UMaterialInterface> Cached;
    if(!Cached.IsValid())
    {
        Cached=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/PowerAscension/M_DivineSparkMarker32.M_DivineSparkMarker32"));
        // Match the established Canvas material path. Editor-loaded assets may
        // need the game's feature-level shaders requested before IsComplete.
        if(Cached.IsValid())Cached->CacheShaders(EMaterialShaderPrecompileMode::Background);
    }
    return Cached.Get();
}
inline UMaterialInterface* IconMaterial()
{
    static TWeakObjectPtr<UMaterialInterface> Cached;
    if(!Cached.IsValid())
    {
        Cached=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/PowerAscension/M_DivineSparkIcon32.M_DivineSparkIcon32"));
        if(Cached.IsValid())Cached->CacheShaders(EMaterialShaderPrecompileMode::Background);
    }
    return Cached.Get();
}
}
