#pragma once

#include "CoreMinimal.h"

/** Pure chunk-local composition. Streaming order and world-origin offsets never enter generation. */
namespace RogueEnvironmentLayout
{
    constexpr float HalfChunk=768.f;
    constexpr float LaneHalfWidth=125.f;
    // The existing 25-chunk streaming window stays below its 1200-mesh ceiling.
    constexpr int32 MaximumRenderedPieces=47;
    struct FReservation { FVector2D Center; float Radius=0; };
    struct FProp
    {
        FName Kind;
        FVector2D Position;
        FVector2D Size;
        float BlockerRadius=0;
    };
    struct FLayout
    {
        int32 Theme=0;
        FVector2D Clearing=FVector2D::ZeroVector;
        bool bRiver=false;
        float RiverX=360.f;
        TArray<FProp> Props;
        uint32 Signature=0;
    };
    bool CanPlace(FVector2D Position,float Radius,const TArray<FReservation>& Reserved,const TArray<FProp>& Existing);
    bool HasContactShadow(FName Kind);
    int32 SceneryComponentCost(FName Kind);
    int32 SiteComponentReservation(bool bHasSite,bool bTrial);
    int32 RenderedPieceEstimate(const FLayout& Layout,int32 SiteComponents);
    FLayout Generate(FIntPoint Coordinate,int32 RunSeed,const TArray<FReservation>& Reserved,int32 SiteComponents=0);
    /** Screen-space overlap uses the closest point on the full sprite rectangle, not its center. */
    float RevealOpacity(const FBox2D& SpriteBounds,FVector2D Focus,FVector2D RevealRadii,float MinimumOpacity=.12f);
    float EaseOpacity(float Current,float Target,float DeltaSeconds);
}
