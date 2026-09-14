#pragma once

#include "CoreMinimal.h"

/** Shared presentation basis. Gameplay, collision and seeds remain in world XY. */
namespace RogueWorldProjection
{
inline FRotator CameraRotation() { return FRotator(-50.f,-45.f,0.f); }
inline FVector Forward() { return CameraRotation().Vector(); }
inline FVector TowardCamera() { return -Forward(); }
inline FVector Right() { return FRotationMatrix(CameraRotation()).GetUnitAxis(EAxis::Y); }
inline FVector Up() { return FRotationMatrix(CameraRotation()).GetUnitAxis(EAxis::Z); }
inline FVector Down() { return -Up(); }
inline FVector CameraLocation(float Distance=2000.f) { return TowardCamera()*Distance; }
inline FRotator BillboardRotation() { return FRotationMatrix::MakeFromZX(TowardCamera(),Right()).Rotator(); }
inline FVector2D ScreenDirection(const FVector& World)
{ return FVector2D(FVector::DotProduct(World,Right()),FVector::DotProduct(World,Down())); }
inline FVector ScreenMoveToWorld(const FVector2D& Screen)
{ return Right()*Screen.X+Down().GetSafeNormal2D()*Screen.Y; }
inline FVector AnchorOffset(float Width,float Height,const FVector2D& Anchor)
{ return Right()*((.5-Anchor.X)*Width)+Up()*((Anchor.Y-.5)*Height)+FVector(0,0,2); }
// Environment paintings can have a ground anchor above their lowest visible
// base. Clear opaque floors along the view axis without moving a pixel on
// screen; gameplay feet, shadows and translucency sorting stay at the anchor.
inline FVector GroundClearanceOffset(float Height,const FVector2D& Anchor)
{ return TowardCamera()*(FMath::Max(0.f,float((1.-Anchor.Y)*Height*Up().Z))/TowardCamera().Z); }
inline FVector FootOffset(float Height) { return AnchorOffset(0,Height,FVector2D(.5,1)); }
inline FVector FrameCenterOffset(const FVector2D& Center,const FVector2D& Anchor,float Width,float Height,float Facing)
{ return Right()*((Center.X-Anchor.X)*Width*Facing)+Down()*((Center.Y-Anchor.Y)*Height)+FVector(0,0,2); }
// Preserve the existing saved preference and +/- step sizes. Its default now
// maps to the approved horizontal view without rewriting the player's file.
inline float CameraWidthFromPreference(float Value)
{ return (FMath::IsFinite(Value)?FMath::Clamp(Value,760.f,1500.f):1030.f)*(1500.f/1030.f); }
}
