#pragma once
#include "CoreMinimal.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"

namespace RogueCrossroadsArt
{
inline FRogueArtRegion Region(int32 Cell)
{
    // Measured on the unchanged 2172x724 revision-two painting. The tree crosses
    // nominal thirds; square cells would clip it and leak foliage into the stalls.
    static const int32 Rects[3][6]={
        {108,44,620,706,363,505},
        {710,0,1460,724,1077,641},
        {1564,8,2112,724,1836,518}};
    const int32* P=Rects[FMath::Clamp(Cell,0,2)];
    FRogueArtRegion R;R.UVMin={P[0]/2172.,P[1]/724.};
    R.UVSize={(P[2]-P[0])/2172.,(P[3]-P[1])/724.};
    R.Anchor={double(P[4]-P[0])/(P[2]-P[0]),double(P[5]-P[1])/(P[3]-P[1])};return R;
}
inline FVector2D Dimensions(int32 Cell,float Size)
{
    const auto R=Region(Cell);
    return FVector2D(R.UVSize.X*3.*Size,R.UVSize.Y*Size);
}
inline FRogueArtRegion Configure(URogueArtSpriteComponent* Art,int32 Cell,float Size,const FVector& Foot)
{
    const auto R=Region(Cell);const auto D=Dimensions(Cell,Size);
    Art->SetMaterialParent(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Crossroads/M_WorldAtlas.M_WorldAtlas")));
    Art->SetArt(LoadObject<UTexture2D>(nullptr,TEXT("/Game/Art/Crossroads/T_WorldAtlas.T_WorldAtlas")),R.UVMin,R.UVSize,D.X,D.Y);
    Art->SetRelativeRotation(URogueArtSpriteComponent::BillboardRotation());
    Art->SetRelativeLocation(Foot+URogueArtSpriteComponent::AnchorOffset(D.X,D.Y,R.Anchor)+RogueWorldProjection::GroundClearanceOffset(D.Y,R.Anchor));
    return R;
}
}
