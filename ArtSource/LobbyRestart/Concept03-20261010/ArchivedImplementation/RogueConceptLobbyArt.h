#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"
#include "RogueLobbyLayout.h"
#include "RogueWorldProjection.h"

/** All placement coordinates share one native master grid. Imported image
 * storage is independent of this grid; material sampling uses Canvas exactly. */
namespace RogueConceptLobbyArt
{
struct FLayer
{
    const TCHAR* Name;
    int32 Station;
    FIntPoint Origin;
    FIntPoint Canvas;
    FVector2D Foot;
    FVector2D UVMin=FVector2D::ZeroVector;
    FVector2D UVSize=FVector2D(1,1);
    FIntPoint ImportedCanvas=FIntPoint::ZeroValue;
};

// Generated alongside the source plates and cutouts; defines MasterCanvas()
// and Layers(). Keep it independent of the renderer and the asset importer.
#include "RogueConceptLobbyManifest.inl"

inline FVector2D NativeToPlan(const FVector2D& Pixel)
{return RogueLobbyLayout::NativeToPlan(Pixel);}
inline FVector NativeToWorld(const FVector2D& Pixel)
{return RogueLobbyLayout::ToWorld(NativeToPlan(Pixel));}
inline FVector2D Pivot(const FLayer& Layer)
{
    return {(Layer.Foot.X-Layer.Origin.X)/Layer.Canvas.X,
        (Layer.Foot.Y-Layer.Origin.Y)/Layer.Canvas.Y};
}
inline FVector2D WorldSize(const FIntPoint& Canvas)
{return FVector2D(Canvas.X,Canvas.Y)*RogueLobbyLayout::WorldUnitsPerNativePixel;}
inline FVector LayerWorldCenter(const FLayer& Layer)
{
    const FVector2D Size=WorldSize(Layer.Canvas);
    return NativeToWorld(Layer.Foot)+RogueWorldProjection::AnchorOffset(Size.X,Size.Y,Pivot(Layer));
}
inline FVector MasterWorldCenter()
{
    const auto Canvas=MasterCanvas();
    return NativeToWorld(FVector2D(Canvas.X*.5,Canvas.Y*.5))+FVector(0,0,2);
}
inline constexpr float BaseViewDepth=-3000.f;
inline FString TexturePath(const TCHAR* Name)
{return FString::Printf(TEXT("/Game/Art/LobbyRestart/Concept03/T_Concept03_%s.T_Concept03_%s"),Name,Name);}
inline const TCHAR* BaseMaterialPath()
{return TEXT("/Game/Art/LobbyRestart/Concept03/M_Concept03Base.M_Concept03Base");}
inline const TCHAR* SpriteMaterialPath()
{return TEXT("/Game/Art/LobbyRestart/Concept03/M_Concept03Sprite.M_Concept03Sprite");}
}
