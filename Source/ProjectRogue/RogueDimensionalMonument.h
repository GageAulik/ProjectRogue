#pragma once

// Included after RogueDimensionalLobbyProps.h and the ApprovedLobby mesh API.
// CoreBox values are the exact Monument-Projection160x200.json scaffold.
// Ornament is real shallow relief; no whole-object artwork is used.
namespace ApprovedDimensionalMonument
{
using namespace ApprovedDimensionalProps;
using FGeometry = ApprovedDimensionalProps::FGeometry;

// Convex relief in local XZ with real Y thickness. Its decorative silhouettes
// are not claimed to be orthogonal architectural edges.
inline void ExtrudeY(FParts& S,FGeometry& G,float Back,float Front,
    const TArray<FVector2D>& XZ,FLinearColor Tint)
{
    if(XZ.Num()<3)return;
    FVector2D C=FVector2D::ZeroVector;
    for(const FVector2D& P:XZ)C+=P;
    C/=XZ.Num();
    for(int32 I=0;I<XZ.Num();++I)
    {
        const FVector2D A=XZ[I],B=XZ[(I+1)%XZ.Num()];
        S.Quad(G,{C.X,Front,C.Y},{A.X,Front,A.Y},{B.X,Front,B.Y},
            {B.X,Front,B.Y},Tint);
        S.Quad(G,{C.X,Back,C.Y},{B.X,Back,B.Y},{A.X,Back,A.Y},
            {A.X,Back,A.Y},Tint*.48f);
        S.Quad(G,{A.X,Back,A.Y},{B.X,Back,B.Y},{B.X,Front,B.Y},
            {A.X,Front,A.Y},Tint*.64f);
    }
}

inline void Ring(FParts& S,float X,float Z,float RX,float RZ,float Band,
    float Back,float Front,FLinearColor Tint)
{
    constexpr int32 Segments=24;
    for(int32 I=0;I<Segments;++I)
    {
        const float A=2.f*PI*I/Segments,B=2.f*PI*(I+1)/Segments;
        auto P=[&](float Angle,float Y,bool Inner)
        {return FVector(X+FMath::Cos(Angle)*(RX-(Inner?Band:0.f)),Y,
            Z+FMath::Sin(Angle)*(RZ-(Inner?Band:0.f)));};
        const float Shade=.78f+.20f*(FMath::Sin(A)+1.f)*.5f;
        S.Quad(S.Metal,P(A,Front,false),P(B,Front,false),P(B,Front,true),P(A,Front,true),Tint*Shade);
        S.Quad(S.Metal,P(A,Back,false),P(B,Back,false),P(B,Front,false),P(A,Front,false),Tint*.62f);
        S.Quad(S.Metal,P(A,Front,true),P(B,Front,true),P(B,Back,true),P(A,Back,true),Tint*.46f);
    }
}

inline void Leaf(FParts& S,float X,float Z,float Angle,FLinearColor Tint)
{
    const float A=FMath::DegreesToRadians(Angle);
    const FVector2D Along(FMath::Cos(A),FMath::Sin(A));
    const FVector2D Across(-Along.Y,Along.X),C(X,Z);
    const TArray<FVector2D> Outline={C-Along*8.f,C-Across*3.4f,
        C+Along*9.f,C+Across*3.4f};
    ExtrudeY(S,S.Metal,3.f,7.f,Outline,Tint);
}

inline void Meander(FParts& S,float Y,float XMin,float XMax,float Z,FLinearColor Tint)
{
    for(float X=XMin;X+18.f<=XMax;X+=25.f)
    {
        S.Box(S.Metal,{X+9,Y,Z+4},{18,2.8f,2.8f},Tint);
        S.Box(S.Metal,{X+17,Y,Z},{2.8f,2.8f,10},Tint);
        S.Box(S.Metal,{X+10,Y,Z-4},{14,2.8f,2.8f},Tint);
        S.Box(S.Metal,{X+4,Y,Z-1},{2.8f,2.8f,7},Tint);
    }
}

inline void WornSlab(FParts& S,FVector Center,FVector Size,int32 Tier)
{
    constexpr float Pixel=2.34375f;
    const FVector A=Center-Size*.5f,B=Center+Size*.5f;
    const FLinearColor Edge=SRGB(35,45,61),Seam=SRGB(7,13,24);
    // Broad connected edging on the actual front/side faces. The tiny offset
    // avoids coplanar fighting; every visible patch spans several native units.
    const float Y=B.Y+.06f,X=A.X-.06f,Z=B.Z-2.f*Pixel;
    S.Quad(S.Color,{A.X+6,Y,Z},{B.X-6,Y,Z},{B.X-6,Y,B.Z-Pixel*.25f},
        {A.X+6,Y,B.Z-Pixel*.25f},Edge);
    S.Quad(S.Color,{X,A.Y+6,Z},{X,B.Y-6,Z},{X,B.Y-6,B.Z-Pixel*.25f},
        {X,A.Y+6,B.Z-Pixel*.25f},Edge*.8f);
    S.Quad(S.Color,{A.X+4,Y,A.Z+.15f},{B.X-4,Y,A.Z+.15f},
        {B.X-4,Y,A.Z+Pixel},{A.X+4,Y,A.Z+Pixel},Seam);
    S.Quad(S.Color,{X,A.Y+4,A.Z+.15f},{X,B.Y-4,A.Z+.15f},
        {X,B.Y-4,A.Z+Pixel},{X,A.Y+4,A.Z+Pixel},Seam);
    for(int32 I=0;I<6;++I)
    {
        const float PX=A.X+20+(Size.X-40)*I/5.f;
        const float PY=B.Y-2*Pixel-(I%2)*3*Pixel;
        const float W=(3+I%3)*Pixel,D=(2+(I+Tier)%2)*Pixel;
        const FLinearColor C=I%3==0?SRGB(46,54,68):I%3==1?SRGB(23,33,48):SRGB(32,43,59);
        S.Quad(S.Color,{PX-W*.5f,PY-D*.5f,B.Z+.08f},
            {PX+W*.5f,PY-D*.5f,B.Z+.08f},{PX+W*.5f-Pixel,PY+D*.5f,B.Z+.08f},
            {PX-W*.5f,PY+D*.5f-Pixel,B.Z+.08f},C);
        // Larger grouped nicks interrupt the edging, instead of speckle noise.
        const float K=(2+I%2)*Pixel;
        S.Quad(S.Color,{PX-K*.5f,Y,B.Z-Pixel*2},{PX+K*.5f,Y,B.Z-Pixel*2},
            {PX+K*.5f,Y,B.Z-Pixel*.25f},{PX-K*.5f+Pixel,Y,B.Z-Pixel*.25f},C*.76f);
    }
}

inline void CastPatch(FParts& S,float X,float Z,float W,float H,FLinearColor Tint)
{
    constexpr float Pixel=2.34375f;
    const TArray<FVector2D> P={{X-W*.5f,Z-H*.36f},{X-W*.27f,Z-H*.5f},
        {X+W*.5f-Pixel,Z-H*.5f},{X+W*.5f,Z-H*.22f},
        {X+W*.36f,Z+H*.5f},{X-W*.21f,Z+H*.5f},
        {X-W*.5f,Z+H*.18f}};
    ExtrudeY(S,S.Metal,1.05f,1.05f+Pixel,P,Tint);
}

inline void Sconce(FParts& S,float X)
{
    const FLinearColor Bronze=SRGB(72,62,43);
    S.Box(S.Metal,{X,29,148},{13,5,24},Bronze*.72f);
    S.Box(S.Metal,{X,36,141},{5,16,5},Bronze);
    Vessel(S,{X,40,143},7.f,8.f,Bronze);
    S.Box(S.Color,{X,40,153},{5.5f,5.5f,10},SRGB(113,103,76));
    // A restrained asymmetric candle silhouette, not a squared flame block.
    const TArray<FVector2D> Flame={{X-3,157},{X-4,162},{X-1,167},
        {X+1,175},{X+4,167},{X+3,161}};
    ExtrudeY(S,S.Color,38.7f,41.5f,Flame,SRGB(154,103,45));
    const TArray<FVector2D> Core={{X-1.7f,158},{X-.5f,166},
        {X+1.4f,162},{X+1.8f,158}};
    ExtrudeY(S,S.Color,41.6f,42.2f,Core,SRGB(190,145,76));
}
}

namespace ApprovedLobby
{
inline void BuildMonument(ARogueArena* Arena)
{
    using namespace ApprovedDimensionalProps;
    namespace Detail=ApprovedDimensionalMonument;
    FParts S(RogueLobbyLayout::StationFoot(8),1.55f);

    // Retain the measured seven-volume camera/collision contract. The old
    // oval Greek memorial is replaced by a tall shadowed scrivener slab with
    // attached candle brackets, a crimson seal and curved iron adornment.
    S.CoreBox(S.Stone,TEXT("LowerPlinth"),{0,0,6},{260,180,12});
    S.CoreBox(S.Stone,TEXT("MiddleStep"),{0,0,18.5f},{235,145,13});
    S.CoreBox(S.Stone,TEXT("UpperPedestal"),{0,0,30},{212,105,10});
    S.CoreBox(S.Stone,TEXT("InsetMonument"),{0,-14,181},{186,18,264},FLinearColor::White*.52f);
    S.CoreBox(S.Stone,TEXT("LeftFrame"),{-105,0,189},{24,54,302},FLinearColor::White*.76f);
    S.CoreBox(S.Stone,TEXT("RightFrame"),{105,0,189},{24,54,302},FLinearColor::White*.76f);
    S.CoreBox(S.Stone,TEXT("TopLintel"),{0,0,349},{230,68,18},FLinearColor::White*.70f);

    const FLinearColor Iron=SRGB(17,18,27),Bronze=SRGB(71,54,34),AmberStone=SRGB(95,69,39);
    const TArray<FVector2D> Slab={{-67,47},{-72,71},{-68,298},{-54,319},
        {58,317},{72,300},{70,65},{55,46}};
    Detail::ExtrudeY(S,S.Color,-3.5f,1.f,Slab,AmberStone);
    // Broad chipped slabs and recessed seams keep the center weathered and
    // darker than its small warm lights, with no bright full-panel emission.
    for(int32 I=0;I<9;++I)
    {
        const float Z=62.f+I*27.f,X=I%2?-51.f:45.f;
        Detail::CastPatch(S,X,Z,25+(I%3)*8.f,18+(I%2)*12.f,
            I%3==0?SRGB(49,42,32):SRGB(74,55,34));
        if(I%2==0)S.Box(S.Color,{0,1.1f,Z},{126,1.2f,2.34f},SRGB(53,42,31));
    }
    for(float X:{-75.f,75.f})
    {
        S.Box(S.Metal,{X,3,184},{7,6,270},Bronze*.77f);
        S.Box(S.Metal,{X,7,315},{15,7,9},Bronze);
        S.Box(S.Metal,{X,7,53},{13,7,11},Bronze);
    }
    // Original angular seal, engraved crimson rather than a Greek trident.
    const FLinearColor Seal=SRGB(93,26,32),SealDark=SRGB(55,24,31);
    S.Box(S.Color,{0,4,211},{4.7f,3,115},Seal);
    for(int32 I=0;I<4;++I)
    {
        const float Z=163+I*29.f,W=I==1||I==2?30.f:20.f;
        const TArray<FVector2D> Diamond={{0,Z+24},{W,Z},{0,Z-24},{-W,Z}};
        Detail::ExtrudeY(S,S.Color,2.f,5.5f,Diamond,SealDark);
        const TArray<FVector2D> Inner={{0,Z+17},{W-7,Z},{0,Z-17},{-W+7,Z}};
        Detail::ExtrudeY(S,S.Color,5.6f,6.f,Inner,AmberStone*.73f);
    }
    S.Box(S.Color,{0,7,211},{3.5f,2.4f,106},Seal);
    for(float Sign:{-1.f,1.f})
    {
        const TArray<FVector2D> Tip={{Sign*5,273},{Sign*18,282},{Sign*12,258}};
        Detail::ExtrudeY(S,S.Color,3,7,Tip,Seal);
    }
    // Curved dark iron coils are connected to the sides of the slab. They
    // intentionally retain organic curves, independently of structural axes.
    for(float Sign:{-1.f,1.f})for(int32 K=0;K<3;++K)
    {
        FVector Previous;
        for(int32 I=0;I<=14;++I)
        {
            const float A=PI*(.1f+1.7f*I/14.f);
            const float Radius=20.f*(1.f-I/22.f);
            const FVector At(Sign*(84.f+FMath::Cos(A)*Radius),18.f+FMath::Sin(A)*5.f,
                97.f+K*85.f+FMath::Sin(A)*Radius);
            if(I>0)
            {
                const FVector Axis=(At-Previous).GetSafeNormal();
                const FVector Across=FVector::CrossProduct(Axis,FVector(0,1,0)).GetSafeNormal()*3.5f;
                S.Quad(S.Color,Previous-Across,At-Across,At+Across,Previous+Across,Iron);
                S.Quad(S.Color,Previous+Across,At+Across,At+Across-FVector(0,4,0),Previous+Across-FVector(0,4,0),Iron*.62f);
            }
            Previous=At;
        }
    }
    // All candles have physical brackets attached to the frame; no floating
    // lights or unrelated freestanding supports are introduced.
    for(float X:{-105.f,105.f})for(int32 I=0;I<3;++I)
    {
        const float Z=91.f+I*97.f+(X<0?13.f:0.f);
        S.Box(S.Metal,{X,31,Z-3},{13,8,15},Bronze*.60f);
        S.Box(S.Metal,{X,39,Z-5},{7,20,5},Bronze*.82f);
        Vessel(S,{X,46,Z-4},7,8,Bronze);
        S.Box(S.Color,{X,46,Z+7},{5,5,13},SRGB(130,112,77));
        const TArray<FVector2D> Flame={{X-3,Z+14},{X-3.7f,Z+19},{X+.5f,Z+30},{X+3.8f,Z+21},{X+2.5f,Z+15}};
        Detail::ExtrudeY(S,S.Color,44.f,48.f,Flame,SRGB(202,125,43));
        const TArray<FVector2D> Core={{X-1.5f,Z+15},{X,Z+22},{X+1.5f,Z+15}};
        Detail::ExtrudeY(S,S.Color,48.1f,48.6f,Core,SRGB(222,174,88));
    }
    Detail::WornSlab(S,{0,0,6},{260,180,12},0);
    Detail::WornSlab(S,{0,0,18.5f},{235,145,13},1);
    Detail::WornSlab(S,{0,0,30},{212,105,10},2);
    Detail::WornSlab(S,{0,0,349},{230,68,18},3);
    EmitParts(Arena,TEXT("DimensionalMonument"),TEXT("Quests"),S);
}
}
