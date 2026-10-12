#pragma once

// Included after RogueDimensionalLobbyProps.h and the ApprovedLobby mesh API.
// The sixteen rigid cores and cloth boundary vertices are the selected Guide03
// Canopy-Projection168x192.json construction contract. Ornament is actual
// geometry and is not claimed to have orthogonal organic contours.
namespace ApprovedDimensionalCanopy
{
using FParts = ApprovedDimensionalProps::FParts;
using FGeometry = ApprovedDimensionalProps::FGeometry;
using ApprovedDimensionalProps::SRGB;
inline constexpr float Pixel=2.34375f;
inline const FVector Left(-110,-60,16);
inline const FVector Right(110,-60,16);

// A thick curved stem can follow a hanging vine without becoming a cuboid.
inline void Stem(FParts& S,FVector A,FVector B,float Radius,FLinearColor Tint)
{
    const FVector Axis=(B-A).GetSafeNormal();
    FVector U=FVector::CrossProduct(Axis,FVector::UpVector).GetSafeNormal();
    if(U.IsNearlyZero())U=FVector::CrossProduct(Axis,FVector(1,0,0)).GetSafeNormal();
    const FVector V=FVector::CrossProduct(Axis,U).GetSafeNormal();
    for(int32 I=0;I<6;++I)
    {
        const float T0=2.f*PI*I/6.f,T1=2.f*PI*(I+1)/6.f;
        const FVector R0=(U*FMath::Cos(T0)+V*FMath::Sin(T0))*Radius;
        const FVector R1=(U*FMath::Cos(T1)+V*FMath::Sin(T1))*Radius;
        S.Quad(S.Color,A+R0,A+R1,B+R1,B+R0,Tint*(I%3==0?.82f:1.f));
    }
}

inline void Leaf(FParts& S,FVector C,bool OnY,float Angle,float Length,FLinearColor Tint)
{
    const float A=FMath::DegreesToRadians(Angle);
    const FVector Along=OnY?FVector(FMath::Cos(A),0,FMath::Sin(A)):
        FVector(0,FMath::Cos(A),FMath::Sin(A));
    const FVector Across=OnY?FVector(-FMath::Sin(A),0,FMath::Cos(A)):
        FVector(0,-FMath::Sin(A),FMath::Cos(A));
    const FVector Out=OnY?FVector(0,1,0):FVector(-1,0,0);
    const FVector P[]={C-Along*Length*.50f,C-Along*Length*.19f-Across*Length*.28f,
        C+Along*Length*.29f-Across*Length*.21f,C+Along*Length*.52f,
        C+Along*Length*.18f+Across*Length*.28f,C-Along*Length*.31f+Across*Length*.20f};
    for(int32 I=0;I<6;++I)
    {
        const int32 J=(I+1)%6;
        // Two broad leaf facets and a real rolled edge. No pale leaf speckle.
        S.Quad(S.Color,C+Out*Pixel*.55f,P[I],P[J],P[J],Tint*(I<3?.86f:1.f));
        S.Quad(S.Color,P[I]-Out*Pixel*.45f,P[J]-Out*Pixel*.45f,P[J],P[I],Tint*.62f);
    }
}

inline void Ivy(FParts& S,FVector C,float Width,float Height)
{
    const float H=Width*.5f;
    const FLinearColor Vine=SRGB(31,43,31);
    // Clusters sit inside the cap's projected outline, rather than scattering
    // isolated bright leaves beyond the deterministic three-pixel gutter.
    for(bool OnY:{true,false})
    {
        FVector Previous=FVector::ZeroVector;
        for(int32 I=0;I<8;++I)
        {
            const float Z=Height-30-I*(Height-60)/7.f;
            const float Tangent=FMath::Sin(I*1.1f)*6.f;
            const FVector At=C+(OnY?FVector(Tangent,H+Pixel*.65f,Z):
                FVector(-H-Pixel*.65f,Tangent,Z));
            if(I>0)Stem(S,Previous,At,Pixel*.57f,Vine);
            Previous=At;
            if(I==1||I==2||I==5||I==7)
            {
                const FLinearColor Green=I%3==0?SRGB(48,58,37):SRGB(38,51,34);
                Leaf(S,At,OnY,I%2?63.f:118.f,14+I%3*2.f,Green);
                const FVector Side=OnY?FVector(-6,0,-7):FVector(0,6,-7);
                Leaf(S,At+Side,OnY,I%2?137.f:39.f,12.f,Green*.88f);
            }
        }
    }
}

inline void ColumnDetails(FParts& S,FVector C,float Width,float Height,float CapWidth)
{
    const float H=Width*.5f,CH=CapWidth*.5f;
    const FLinearColor Groove=SRGB(9,17,29),Edge=SRGB(32,43,59);
    // The measured48-square bases already meet the ground. Shallow shaft
    // collars remain inside them, preserving the coordinated physical foot.
    S.Box(S.Stone,C+FVector(0,0,2.5f),{Width+4,Width+4,5},FLinearColor::White*.90f);
    S.Box(S.Stone,C+FVector(0,0,Height-5),{Width+2,Width+2,8},FLinearColor::White*.84f);
    for(float Shift:{-10.f,0.f,10.f})
    {
        S.Box(S.Color,C+FVector(Shift,H+.12f,Height*.5f),{Pixel*2,Pixel*.65f,Height-53},Groove);
        S.Box(S.Color,C+FVector(-H-.12f,Shift,Height*.5f),{Pixel*.65f,Pixel*2,Height-53},Groove*.84f);
    }
    for(float Z:{19.f,Height-24.f})
    {
        S.Box(S.Color,C+FVector(0,H+.8f,Z),{Width-7,Pixel,Pixel*2},Edge);
        S.Box(S.Color,C+FVector(-H-.8f,0,Z),{Pixel,Width-7,Pixel*2},Edge*.82f);
    }
    // A quiet carved key in the projecting cap, with native-sized turns.
    const float Y=C.Y+CH+.04f,Z=C.Z+Height+4;
    for(float X:{C.X-14.f,C.X+8.f})
    {
        S.Box(S.Color,{X,Y,Z+1.2f},{12,Pixel*.65f,Pixel},Edge);
        S.Box(S.Color,{X+4.7f,Y,Z-.6f},{Pixel,Pixel*.65f,5.5f},Edge);
        S.Box(S.Color,{X+1.2f,Y,Z-2.3f},{7,Pixel*.65f,Pixel},Edge);
    }
    // Large irregular wear islands, grouped on the actual face. The primary
    // long top rail is retained for independent native raster measurements.
    for(int32 I=0;I<3;++I)
    {
        const float X=C.X-14+I*12.f,Z0=Height-49-I*58.f;
        S.Quad(S.Color,{X-4,C.Y+H+.2f,Z0},{X+5,C.Y+H+.2f,Z0},
            {X+3,C.Y+H+.2f,Z0+7},{X-5,C.Y+H+.2f,Z0+5},I%2?Edge*.80f:SRGB(22,32,47));
    }
    Ivy(S,C,Width,Height);
}

inline void ClothSurface(FParts& S,const FVector* P,const int32 (*Faces)[4],
    int32 FaceCount,FLinearColor Base,bool Curtain=false,bool Fold=true)
{
    const FLinearColor Ridge=SRGB(88,34,47);
    for(int32 F=0;F<FaceCount;++F)
    {
        const auto Point=[&](float U,float V)
        {
            FVector Q=FMath::Lerp(FMath::Lerp(P[Faces[F][0]],P[Faces[F][1]],U),
                FMath::Lerp(P[Faces[F][3]],P[Faces[F][2]],U),V);
            // Boundary/tie vertices stay exact. Roof folds only lift: the
            // measured rail/cloth clearances are as small as0.095WU, so a
            // negative ripple or thick underside must not pierce the rail.
            const float Envelope=FMath::Sin(U*PI)*FMath::Sin(V*PI);
            if(Fold&&Curtain)Q.Y+=Envelope*FMath::Sin(U*PI*2.f+F*.55f)*5.f;
            else if(Fold)Q.Z+=Envelope*FMath::Max(0.f,FMath::Sin(U*PI*2.f+F*.55f))*2.6f;
            return Q;
        };
        // Native-sized grouped folds follow the drape instead of four broad
        // flat color stripes. Keep the selected tied boundary vertices exact.
        constexpr int32 Columns=16,Rows=12;
        for(int32 Y=0;Y<Rows;++Y)for(int32 X=0;X<Columns;++X)
        {
            const float U0=float(X)/Columns,U1=float(X+1)/Columns;
            const float V0=float(Y)/Rows,V1=float(Y+1)/Rows;
            const FVector A=Point(U0,V0),B=Point(U1,V0),C=Point(U1,V1),D=Point(U0,V1);
            const float U=(U0+U1)*.5f,V=(V0+V1)*.5f;
            const float Wave=FMath::Sin(U*PI*5.f+V*1.9f+F*.37f)
                *.63f+FMath::Sin(U*PI*11.f-V*3.1f)*.19f;
            const float FoldLight=FMath::Clamp(FMath::FloorToFloat((Wave+1.f)*2.f)/4.f,0.f,1.f);
            FLinearColor Tint=FMath::Lerp(Base*.63f,Ridge,FoldLight*(Curtain?.49f:.73f));
            if((X+F*3)%7==2&&(Y+X/3)%5<2)Tint*=.84f;
            // Explicit sRGB pigment over white: do not multiply red cloth by
            // the previous brown surface atlas or another global grade.
            S.Quad(S.Color,A,B,C,D,Tint);
        }
    }
}

inline void Cloth(FParts& S)
{
    // Exact selected loft: broad rear rise, tapered inner-cap ties and short
    // overhang. The caps remain external; no symmetric timber barn ridge.
    const FVector Loft[]={
        {-130,-150,310},{0,-152,306},{130,-150,310},
        {-130,-110,328},{0,-112,326},{130,-110,328},
        {-84,-60,258},{0,-60,256},{84,-60,258},
        {-84,-20,246},{0,-18,240},{84,-20,246}};
    const int32 LoftFaces[][4]={{0,1,4,3},{1,2,5,4},{3,4,7,6},
        {4,5,8,7},{6,7,10,9},{7,8,11,10}};
    ClothSurface(S,Loft,LoftFaces,6,SRGB(58,23,33));
    const FVector Rear[]={{-130,-150,310},{0,-152,306},{130,-150,310},
        {-130,-150,100},{0,-156,90},{130,-150,100}};
    const int32 Faces[][4]={{0,1,4,3},{1,2,5,4}};
    ClothSurface(S,Rear,Faces,2,SRGB(35,17,26),true);
    const FVector Valance[]={{-84,-20,246},{0,-18,240},{84,-20,246},
        {-84,-20,239},{0,-18,235},{84,-20,239}};
    ClothSurface(S,Valance,Faces,2,SRGB(47,20,30),false,false);
    for(int32 I=9;I<11;++I)Stem(S,Loft[I],Loft[I+1],Pixel*.52f,SRGB(81,40,43));
    for(int32 I=3;I<5;++I)Stem(S,Valance[I],Valance[I+1],Pixel*.42f,SRGB(30,15,24));
    const FLinearColor Cord=SRGB(65,60,43);
    for(float Sign:{-1.f,1.f})
    {
        S.Quad(S.Metal,{Sign*86,-60,265},{Sign*84,-60,258},
            {Sign*84,-58,258},{Sign*86,-58,265},Cord);
        // Actual interpolation on the high rear loft edge atX+/-110;
        // the diagnostic strip's approximateY-110 endpoint is corrected.
        const FVector RoofPoint(Sign*110,-110.3076923077,327.6923076923);
        Stem(S,{Sign*110,-110,315},RoofPoint,Pixel*.53f,Cord*.74f);
    }
}

inline void Scroll(FParts& S,FVector Center,float Length)
{
    const FLinearColor Paper=SRGB(98,90,69);
    for(int32 I=0;I<8;++I)
    {
        const float A=2.f*PI*I/8.f,B=2.f*PI*(I+1)/8.f;
        const FVector RA(0,FMath::Cos(A)*4.f,FMath::Sin(A)*4.f);
        const FVector RB(0,FMath::Cos(B)*4.f,FMath::Sin(B)*4.f);
        S.Quad(S.Color,Center+FVector(-Length*.5f,0,0)+RA,Center+FVector(Length*.5f,0,0)+RA,
            Center+FVector(Length*.5f,0,0)+RB,Center+FVector(-Length*.5f,0,0)+RB,Paper*(I<4?.82f:1.f));
    }
    S.Box(S.Metal,Center,{4.7f,8.2f,8.2f},SRGB(59,49,35));
}

inline void HangingOffering(FParts& S,FVector Tie)
{
    const FLinearColor Bronze=SRGB(68,60,43);
    Stem(S,Tie,Tie-FVector(0,0,29),Pixel*.53f,SRGB(41,43,37));
    ApprovedDimensionalProps::Vessel(S,Tie-FVector(0,0,45),7,16,Bronze,true);
    // A restrained warm opening, without a pale halo or bright gilded panel.
    S.Quad(S.Color,Tie+FVector(-4,4,-34),Tie+FVector(4,4,-34),
        Tie+FVector(4,4,-39),Tie+FVector(-4,4,-39),SRGB(116,82,43));
}
}

namespace ApprovedLobby
{
inline void BuildCanopy(ARogueArena* Arena)
{
    using namespace ApprovedDimensionalProps;
    namespace Detail=ApprovedDimensionalCanopy;
    FParts S(RogueLobbyLayout::StationFoot(7),2.f);
    S.CoreBox(S.Stone,TEXT("FrontLeftStoneBase"),{-110,-60,8},{48,48,16});
    S.CoreBox(S.Stone,TEXT("FrontLeftStoneShaft"),{-110,-60,139},{42,42,246});
    S.CoreBox(S.Stone,TEXT("FrontLeftStoneCap"),{-110,-60,266},{48,48,8});
    S.CoreBox(S.Wood,TEXT("RearLeftWoodPost"),{-110,-110,157.5f},{12,12,315},FLinearColor::White*.86f);
    S.CoreBox(S.Stone,TEXT("FrontRightStoneBase"),{110,-60,8},{48,48,16});
    S.CoreBox(S.Stone,TEXT("FrontRightStoneShaft"),{110,-60,139},{42,42,246});
    S.CoreBox(S.Stone,TEXT("FrontRightStoneCap"),{110,-60,266},{48,48,8});
    S.CoreBox(S.Wood,TEXT("RearRightWoodPost"),{110,-110,157.5f},{12,12,315},FLinearColor::White*.86f);
    S.CoreBox(S.Wood,TEXT("FrontSupportRail"),{0,-60,250},{184,10,8},FLinearColor::White*.74f);
    S.CoreBox(S.Wood,TEXT("RearSupportRail"),{0,-110,309},{232,12,12},FLinearColor::White*.82f);
    S.CoreBox(S.Wood,TEXT("TableLeg--"),{-75,-115,45},{10,10,90},FLinearColor::White*.78f);
    S.CoreBox(S.Wood,TEXT("TableLeg-+"),{-75,-45,45},{10,10,90},FLinearColor::White*.78f);
    S.CoreBox(S.Wood,TEXT("TableLeg+-"),{75,-115,45},{10,10,90},FLinearColor::White*.78f);
    S.CoreBox(S.Wood,TEXT("TableLeg++"),{75,-45,45},{10,10,90},FLinearColor::White*.78f);
    S.CoreBox(S.Wood,TEXT("TableBody"),{0,-80,62},{164,80,56},FLinearColor::White*.84f);
    S.CoreBox(S.Wood,TEXT("TableTop"),{0,-80,96},{190,96,12},FLinearColor::White*.90f);
    Detail::ColumnDetails(S,Detail::Left,42,246,48);
    Detail::ColumnDetails(S,Detail::Right,42,246,48);
    Detail::Cloth(S);

    // Substantial joined counter, inside the coordinated190x96 footprint.
    S.Box(S.Wood,{0,-80,26},{148,7,8},FLinearColor::White*.68f);
    for(float X:{-75.f,75.f})S.Box(S.Wood,{X,-80,24},{7,75,7},FLinearColor::White*.64f);
    for(float X:{-52.f,0.f,52.f})
    {
        S.Box(S.Wood,{X,-39.25f,62},{45,2.34375f,42},FLinearColor::White*.68f);
        S.Box(S.Wood,{X,-37.5f,82},{49,4.7f,4.7f},FLinearColor::White*.84f);
        S.Box(S.Metal,{X,-36.6f,67},{16,4.7f,4.7f},SRGB(67,59,42));
    }
    TimberWearY(S,-37.3f,-74,74,42,83,7);
    S.Box(S.Metal,{0,-31.7f,96},{179,1.4f,2.34375f},SRGB(57,52,39));
    // Broad page blocks, rolled documents and real Greek vessel mouths.
    Detail::Scroll(S,{-38,-62,107},30);
    Detail::Scroll(S,{-7,-66,107},26);
    S.Box(S.Color,{20,-78,104.8f},{30,26,5.5f},SRGB(77,70,53));
    S.Box(S.Color,{20,-78,108.1f},{26,23,1.2f},SRGB(99,91,70));
    Vessel(S,{54,-88,102},8.5f,29,SRGB(61,64,48));
    Vessel(S,{-59,-105,102},6.5f,22,SRGB(68,57,42),true);
    Vessel(S,{66,-56,102},7,13,SRGB(55,61,52));
    // Few suspended bronze weights connect to actual boundary interpolation.
    Detail::HangingOffering(S,{-109.3f,-87.5f,296.5f});
    Detail::HangingOffering(S,{55,-111.15384615f,326.84615385f});
    EmitParts(Arena,TEXT("DimensionalCanopy"),TEXT("Dealer"),S);
}
}
