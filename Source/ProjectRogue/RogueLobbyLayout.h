#pragma once

#include "CoreMinimal.h"
#include "RogueWorldProjection.h"

/** One shared authored layout for scenery, service focus, arrival and departure.
 * Coordinates are horizontal screen-right / ground screen-down distances;
 * gameplay remains on world XY with the approved camera unchanged. */
namespace RogueLobbyLayout
{
inline constexpr float WorldUnitsPerNativePixel = 4.f;
inline constexpr float CourtRadius = 800.f;
inline FVector ToWorld(float Right, float Down, float Z=0.f)
{
    FVector Point=RogueWorldProjection::Right()*Right+RogueWorldProjection::Down().GetSafeNormal2D()*Down;
    Point.Z=Z;return Point;
}
inline FVector2D ToPlan(const FVector& World)
{
    return {FVector::DotProduct(World,RogueWorldProjection::Right()),
        FVector::DotProduct(World,RogueWorldProjection::Down().GetSafeNormal2D())};
}
struct FStation
{
    const TCHAR* Id;
    FVector2D Foot,Approach;
    float BlockerRadius;
};
inline const FStation* Stations()
{
    static const FStation Values[]={
        {TEXT("DescentGate"),{170,910},{170,780},0},
        {TEXT("Armory"),{-570,10},{-465,40},48},
        {TEXT("TalentShrine"),{450,-365},{385,-265},44},
        {TEXT("Memorial"),{-320,430},{-320,590},48},
        {TEXT("Forge"),{570,20},{465,60},52},
        {TEXT("DifficultyLight"),{0,-180},{0,-70},32},
        {TEXT("BlessingAltar"),{550,350},{445,345},40},
        {TEXT("Dealer"),{-570,-285},{-450,-245},54},
        {TEXT("Quests"),{-230,-430},{-220,-315},46}
    };
    return Values;
}
inline constexpr int32 StationCount=9;
inline FVector StationFoot(int32 Index)
{ const auto& S=Stations()[FMath::Clamp(Index,0,StationCount-1)];return ToWorld(S.Foot.X,S.Foot.Y); }
inline FVector StationApproach(int32 Index)
{ const auto& S=Stations()[FMath::Clamp(Index,0,StationCount-1)];return ToWorld(S.Approach.X,S.Approach.Y); }
inline FVector Arrival() { return ToWorld(0,80); }
inline bool ContainsPoolActivation(const FVector& Position,float Padding=0.f)
{
    const FVector2D P=ToPlan(Position);
    return P.X>=-30.f+Padding&&P.X<=370.f-Padding&&P.Y>=870.f+Padding&&P.Y<=1100.f-Padding;
}
inline bool IsWalkable(const FVector& Position,float Radius=0.f)
{
    const FVector2D P=ToPlan(Position);
    // Projection roundtrips on a clamped circle can exceed its exact radius by
    // floating-point noise. This sub-pixel margin never admits a visible escape.
    constexpr double EdgeTolerance=.01;
    if(P.SizeSquared()<=FMath::Square(double(FMath::Max(1.f,CourtRadius-Radius))+EdgeTolerance))return true;
    // A generous lower landing connects the court to the actual pool interior.
    return P.X>=-200.f+Radius-EdgeTolerance&&P.X<=540.f-Radius+EdgeTolerance&&P.Y>=500.f-EdgeTolerance&&P.Y<=1190.f-Radius+EdgeTolerance;
}
inline FVector ClampToFloor(const FVector& Position,float Radius)
{
    const FVector2D P=ToPlan(Position);
    const float Limit=FMath::Max(1.f,CourtRadius-Radius);
    const FVector2D Circle=P.GetClampedToMaxSize(Limit);
    const FVector2D Landing(FMath::Clamp(P.X,-200.f+Radius,540.f-Radius),FMath::Clamp(P.Y,500.f,1190.f-Radius));
    const FVector2D Q=IsWalkable(Position,Radius)?P:
        (FVector2D::DistSquared(P,Circle)<=FVector2D::DistSquared(P,Landing)?Circle:Landing);
    return ToWorld(Q.X,Q.Y);
}
}
