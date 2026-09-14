#pragma once
#include "CoreMinimal.h"

/** Projection metadata for the isolated arch painting; collision stays in world XY. */
namespace RogueArtPreviewProjection
{
constexpr float SourcePitch=50.f,Width=480.f,Height=480.f,GroundDepth=-10.f;
inline FVector Right() { return FVector(.70710678,.70710678,0); }
inline FVector Back() { return FVector(.70710678,-.70710678,0); }
inline FVector GroundAnchor() { return Back()*GroundDepth; }
inline FVector2D LeftFoot() { return FVector2D(353./1254.,750./1254.); }
inline FVector2D RightFoot() { return FVector2D(904./1254.,1111./1254.); }
inline FVector2D FootUV() { return (LeftFoot()+RightFoot())*.5; }
inline FVector2D SourceOffset(FVector2D UV)
{ return FVector2D((UV.X-.5)*Width,(UV.Y-.5)*Height); }
inline FVector2D Coefficients(float Pitch)
{
    const float Radians=FMath::DegreesToRadians(FMath::Abs(Pitch));
    const float Source=FMath::DegreesToRadians(SourcePitch);
    const float Vertical=FMath::Cos(Radians)/FMath::Cos(Source);
    const float Depth=FMath::Sin(Radians)/FMath::Sin(Source);
    const FVector2D FootSpan=SourceOffset(RightFoot())-SourceOffset(LeftFoot());
    return FVector2D(Vertical,(Depth-Vertical)*FootSpan.Y/FootSpan.X);
}
inline FVector Center(const FRotator& Camera)
{
    const FRotationMatrix Basis(Camera);const FVector2D AB=Coefficients(Camera.Pitch),Anchor=SourceOffset(FootUV());
    const FVector Down=-Basis.GetUnitAxis(EAxis::Z);
    return GroundAnchor()-Basis.GetUnitAxis(EAxis::Y)*Anchor.X-Down*(AB.X*Anchor.Y+AB.Y*Anchor.X);
}
inline FVector PaintedPoint(FVector2D UV,const FRotator& Camera)
{
    const FRotationMatrix Basis(Camera);const FVector2D AB=Coefficients(Camera.Pitch),P=SourceOffset(UV);
    return Center(Camera)+Basis.GetUnitAxis(EAxis::Y)*P.X-Basis.GetUnitAxis(EAxis::Z)*(AB.X*P.Y+AB.Y*P.X);
}
inline FVector GroundFoot(FVector2D UV)
{
    const FRotator SourceCamera(-SourcePitch,-45.f,0.f);
    const FVector Painted=PaintedPoint(UV,SourceCamera),Forward=SourceCamera.Vector();
    return Painted-Forward*(Painted.Z/Forward.Z);
}
}
