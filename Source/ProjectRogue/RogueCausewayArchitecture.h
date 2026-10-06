#pragma once

#include "CoreMinimal.h"
#include "RogueCausewayWorld.h"

/** Render-only architecture derived from the complete logical floor before streaming clips it. */
namespace RogueCausewayArchitecture
{
using FRect=RogueCausewayWorld::FRect;
inline constexpr double RailWidth=52.,CopingWidth=64.,NearRailHeight=18.,FarRailHeight=84.;
inline constexpr double DeckBottom=-147.,WaterHeight=-650.,PierBottom=-690.;

struct FBoundaryEdge
{
    FVector A,B,Outward;
    bool AlongX() const { return A.Y==B.Y; }
    double Length() const { return FVector::Dist2D(A,B); }
    FVector Direction() const { return (B-A).GetSafeNormal2D(); }
};
struct FCorner { FVector Vertex,Outward; };

inline double RailHeight(FVector Outward)
{
    // The approved fixed camera sits on the -X/+Y side. Its two foreground
    // faces have permanent low coping; no actor-dependent wall popping.
    return Outward.X<0.||Outward.Y>0.?NearRailHeight:FarRailHeight;
}

inline double PostHeight(FVector Outward)
{
    // Foreground posts share the same permanent cutaway as their coping so a
    // nearby body's feet and the interior warning footprint remain visible.
    const double Height=RailHeight(Outward);
    return Height==NearRailHeight?Height:Height+14.;
}

inline void Subtract(const FRect& P,const FRect& Cut,TArray<FRect>& Out)
{
    const double X0=FMath::Max(P.MinX,Cut.MinX),X1=FMath::Min(P.MaxX,Cut.MaxX);
    const double Y0=FMath::Max(P.MinY,Cut.MinY),Y1=FMath::Min(P.MaxY,Cut.MaxY);
    if(X0>=X1||Y0>=Y1){Out.Add(P);return;}
    if(P.MinX<X0)Out.Add({P.MinX,X0,P.MinY,P.MaxY});
    if(X1<P.MaxX)Out.Add({X1,P.MaxX,P.MinY,P.MaxY});
    if(P.MinY<Y0)Out.Add({X0,X1,P.MinY,Y0});
    if(Y1<P.MaxY)Out.Add({X0,X1,Y1,P.MaxY});
}

inline TArray<FRect> FloorPieces(const FRect& Clip)
{
    TArray<FRect> Visible;
    for(const FRect& Floor:RogueCausewayWorld::Floors(Clip))
    {
        const FRect R={FMath::Max(Floor.MinX,Clip.MinX),FMath::Min(Floor.MaxX,Clip.MaxX),
            FMath::Max(Floor.MinY,Clip.MinY),FMath::Min(Floor.MaxY,Clip.MaxY)};
        if(R.MaxX<=R.MinX||R.MaxY<=R.MinY)continue;
        TArray<FRect> Pieces={R},Cuts=Visible;Cuts.Append(RogueCausewayWorld::Gaps());
        for(const FRect& Cut:Cuts)
        {
            TArray<FRect> Next;
            for(const FRect& Piece:Pieces)Subtract(Piece,Cut,Next);
            Pieces=MoveTemp(Next);
        }
        Visible.Append(Pieces);
    }
    return Visible;
}

inline TArray<FBoundaryEdge> Edges(const FRect& Clip)
{
        // Whole natural runs surrounding this chunk determine arch spacing.
        // Two module halos include their real court endpoints even near the
        // authored center. The query limits are never treated as floor edges.
        const double Halo=2.*RogueCausewayWorld::ModuleLength;
        const FRect Query={Clip.MinX-Halo,Clip.MaxX+Halo,-1600.,1600.};
        // A side belongs to architecture exactly when one adjacent cell is
        // floor and the other water. Overlapping courts create no inner walls.
        TArray<double> X,Y;
        const auto AddCoordinates=[&](const FRect& R)
        {X.AddUnique(R.MinX);X.AddUnique(R.MaxX);Y.AddUnique(R.MinY);Y.AddUnique(R.MaxY);};
        for(const FRect& R:RogueCausewayWorld::Floors(Query))AddCoordinates(R);
        for(const FRect& R:RogueCausewayWorld::Gaps())if(R.MaxX>=Query.MinX&&R.MinX<=Query.MaxX)AddCoordinates(R);
        X.Sort();Y.Sort();TArray<FBoundaryEdge> Out;
        const auto Add=[&](FVector A,FVector B,FVector Normal)
        {
            if(!Out.IsEmpty()&&Out.Last().B.Equals(A,.001)&&Out.Last().Outward.Equals(Normal,.001))Out.Last().B=B;
            else Out.Add({A,B,Normal});
        };
        for(double At:Y)for(int32 I=1;I<X.Num();++I)
        {
            const double Mid=(X[I-1]+X[I])*.5;
            const bool Below=RogueCausewayWorld::IsWalkable({Mid,At-.01,0});
            const bool Above=RogueCausewayWorld::IsWalkable({Mid,At+.01,0});
            if(Below!=Above)Add({X[I-1],At,0},{X[I],At,0},{0,Below?1.:-1.,0});
        }
        for(double At:X)for(int32 I=1;I<Y.Num();++I)
        {
            const double Mid=(Y[I-1]+Y[I])*.5;
            const bool Left=RogueCausewayWorld::IsWalkable({At-.01,Mid,0});
            const bool Right=RogueCausewayWorld::IsWalkable({At+.01,Mid,0});
            if(Left!=Right)Add({At,Y[I-1],0},{At,Y[I],0},{Left?1.:-1.,0,0});
        }
        // Keep complete runs near the chunk, including the outboard pieces
        // owned by adjacent side chunks. Work stays bounded after any travel.
        Out.RemoveAll([&](const FBoundaryEdge& E)
        {return E.B.X<Clip.MinX-256.||E.A.X>Clip.MaxX+256.||E.B.Y<Clip.MinY-256.||E.A.Y>Clip.MaxY+256.;});
        return Out;
}

inline TArray<FCorner> ConvexCorners(const TArray<FBoundaryEdge>& Boundary)
{
        TArray<FVector> Vertices;
        for(const FBoundaryEdge& E:Boundary){Vertices.AddUnique(E.A);Vertices.AddUnique(E.B);}
        TArray<FCorner> Out;
        for(FVector Vertex:Vertices)
        {
            int32 Inside=0;FVector FloorDirection=FVector::ZeroVector;
            for(double X:{-1.,1.})for(double Y:{-1.,1.})
                if(RogueCausewayWorld::IsWalkable(Vertex+FVector(X,Y,0)))
                {++Inside;FloorDirection={X,Y,0};}
            // Parallel strips overlap at concave turns. A convex turn needs
            // an outboard square to seal the exterior corner.
            if(Inside==1)Out.Add({Vertex,-FloorDirection});
        }
        return Out;
}

inline bool ClipEdge(const FBoundaryEdge& Edge,const FRect& Clip,FBoundaryEdge& Out)
{
    Out=Edge;
    if(Edge.AlongX())
    {
        if(Edge.A.Y<Clip.MinY||Edge.A.Y>=Clip.MaxY)return false;
        Out.A.X=FMath::Max(Edge.A.X,Clip.MinX);Out.B.X=FMath::Min(Edge.B.X,Clip.MaxX);
        return Out.B.X>Out.A.X;
    }
    if(Edge.A.X<Clip.MinX||Edge.A.X>=Clip.MaxX)return false;
    Out.A.Y=FMath::Max(Edge.A.Y,Clip.MinY);Out.B.Y=FMath::Min(Edge.B.Y,Clip.MaxY);
    return Out.B.Y>Out.A.Y;
}

inline bool OwnsPoint(const FRect& Clip,FVector Point)
{return Point.X>=Clip.MinX&&Point.X<Clip.MaxX&&Point.Y>=Clip.MinY&&Point.Y<Clip.MaxY;}
}
