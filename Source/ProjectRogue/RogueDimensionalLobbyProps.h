#pragma once

// Included after the ApprovedLobby mesh helpers in RogueLobbyRestartScenery.cpp.
// Core bounds come from the approved code-native construction guides. These
// are actual world-XYZ volumes, not paintings of structural edges.
namespace ApprovedDimensionalProps
{
using FGeometry = ApprovedLobby::FGeometry;
// Mirrored-cavern hierarchy: enlarge real geometry and recapture at the same
// native pixel density. Never enlarge an already rendered sprite texture.
constexpr float EquipmentFit = .9140171719693412f*1.55f;
constexpr float ChestFit = .9005348229416337f*2.f;
constexpr float PortalFit = .9676159806609516f*1.65f;

inline FLinearColor SRGB(uint8 R,uint8 G,uint8 B)
{
    return FLinearColor::FromSRGBColor(FColor(R,G,B,255));
}

// Texture colors are already authored in sRGB; white preserves their palette.
// White-texture objects receive an explicitly converted sRGB palette instead.
struct FParts
{
    struct FGuideBox { const TCHAR* Name; FGeometry* Geometry; int32 FirstVertex; };
    FGeometry Wood,Stone,Cloth,Metal,Color;
    TArray<FGuideBox> GuideBoxes;
    FVector Foot;
    float Fit;
    FParts(FVector InFoot,float InFit=1.f):Foot(InFoot),Fit(InFit){}
    FVector P(FVector Local) const { return Foot+Local*Fit; }
    void Box(FGeometry& G,FVector Center,FVector Size,FLinearColor Tint=FLinearColor::White)
    { G.Box(P(Center),Size*Fit,Tint); }
    void CoreBox(FGeometry& G,const TCHAR* Name,FVector Center,FVector Size,FLinearColor Tint=FLinearColor::White)
    {
        GuideBoxes.Add({Name,&G,G.V.Num()});
        Box(G,Center,Size,Tint);
    }
    void Quad(FGeometry& G,FVector A,FVector B,FVector C,FVector D,FLinearColor Tint,
        FVector2D UA={0,0},FVector2D UB={1,0},FVector2D UC={1,1},FVector2D UD={0,1})
    {
        G.Quad(P(A),P(B),P(C),P(D),FVector::CrossProduct(B-A,D-A).GetSafeNormal(),Tint,UA,UB,UC,UD);
    }
};

// Convex silhouette in the YZ plane with genuine X thickness. Used for blades,
// curved shields and armor; its decorative edges are not ground-axis claims.
inline void ExtrudeX(FParts& S,FGeometry& G,float X,float Thickness,
    const TArray<FVector2D>& YZ,FLinearColor Tint)
{
    if(YZ.Num()<3)return;
    FVector2D Center=FVector2D::ZeroVector;
    for(const FVector2D& V:YZ)Center+=V;
    Center/=YZ.Num();
    for(int32 I=0;I<YZ.Num();++I)
    {
        const FVector2D A=YZ[I],B=YZ[(I+1)%YZ.Num()];
        const float Front=X-Thickness*.5f,Back=X+Thickness*.5f;
        // A degenerate final quad gives a triangle in the existing mesh format.
        S.Quad(G,{Front,Center.X,Center.Y},{Front,A.X,A.Y},{Front,B.X,B.Y},
            {Front,B.X,B.Y},Tint);
        S.Quad(G,{Back,Center.X,Center.Y},{Back,B.X,B.Y},{Back,A.X,A.Y},
            {Back,A.X,A.Y},Tint*.55f);
        S.Quad(G,{Front,A.X,A.Y},{Back,A.X,A.Y},{Back,B.X,B.Y},{Front,B.X,B.Y},Tint*.68f);
    }
}

inline void Shield(FParts& S,float X,float Y,float Z,float Radius,FLinearColor Enamel)
{
    TArray<FVector2D> Rim,Face,Boss;
    for(int32 I=0;I<12;++I)
    {
        const float A=2.f*PI*I/12.f;
        const FVector2D Unit(FMath::Cos(A),FMath::Sin(A));
        Rim.Add(FVector2D(Y,Z)+Unit*Radius);
        Face.Add(FVector2D(Y,Z)+Unit*(Radius-3.f));
        Boss.Add(FVector2D(Y,Z)+Unit*(Radius*.22f));
    }
    ExtrudeX(S,S.Metal,X,5,Rim,SRGB(100,88,64));
    ExtrudeX(S,S.Color,X-3.4f,2.5f,Face,Enamel);
    ExtrudeX(S,S.Metal,X-5.7f,4.5f,Boss,SRGB(109,94,65));
    // Restrained raised Greek cross/radial bands; not a flat shield picture.
    S.Box(S.Metal,{X-5,Y,Z},{2,Radius*1.32f,2.5f},SRGB(82,75,58));
    S.Box(S.Metal,{X-5,Y,Z},{2,2.5f,Radius*1.32f},SRGB(82,75,58));
}

inline void Sword(FParts& S,float X,float Y,float Z,float Length,float Width)
{
    TArray<FVector2D> Blade={{Y,Z-Length*.5f},{Y-Width*.5f,Z-Length*.26f},
        {Y-Width*.42f,Z+Length*.35f},{Y+Width*.42f,Z+Length*.35f},
        {Y+Width*.5f,Z-Length*.26f}};
    ExtrudeX(S,S.Metal,X,4.f,Blade,SRGB(88,98,100));
    S.Box(S.Metal,{X-2.4f,Y,Z+Length*.06f},{1.7f,2.3f,Length*.53f},SRGB(111,118,115));
    S.Box(S.Metal,{X,Y,Z+Length*.38f},{7,Width*1.5f,4.7f},SRGB(102,84,52));
    S.Box(S.Color,{X,Y,Z+Length*.50f},{5,5,Length*.20f},SRGB(50,39,33));
    S.Box(S.Metal,{X,Y,Z+Length*.61f},{7,7,5},SRGB(95,79,52));
}

inline void Beam(FParts& S,FGeometry& G,FVector A,FVector B,float Width,float Depth,FLinearColor Tint)
{
    const FVector Axis=(B-A).GetSafeNormal();
    const FVector Across=FVector::CrossProduct(Axis,FVector(1,0,0)).GetSafeNormal()*Depth*.5f;
    const FVector Side=FVector(Width*.5f,0,0);
    const FVector V[]={A-Side-Across,A+Side-Across,A+Side+Across,A-Side+Across,
        B-Side-Across,B+Side-Across,B+Side+Across,B-Side+Across};
    const float L=(B-A).Size()/150.f,U=Width/150.f,D=Depth/150.f;
    S.Quad(G,V[0],V[1],V[2],V[3],Tint*.68f,{0,0},{U,0},{U,D},{0,D});
    S.Quad(G,V[4],V[7],V[6],V[5],Tint*.76f,{0,0},{0,D},{U,D},{U,0});
    S.Quad(G,V[0],V[4],V[5],V[1],Tint*.62f,{0,0},{L,0},{L,U},{0,U});
    S.Quad(G,V[1],V[5],V[6],V[2],Tint*.72f,{0,0},{L,0},{L,D},{0,D});
    S.Quad(G,V[2],V[6],V[7],V[3],Tint,{0,0},{L,0},{L,U},{0,U});
    S.Quad(G,V[3],V[7],V[4],V[0],Tint*.88f,{0,0},{L,0},{L,D},{0,D});
}

// Eight-sided ring loft: rounded amphorae, bottles and bowls keep their own
// natural silhouettes rather than inheriting the cabinet's cuboid scaffold.
inline void Vessel(FParts& S,FVector Base,float Radius,float Height,FLinearColor Tint,bool Bottle=false)
{
    const float Zs[]={0.f,.12f,.38f,.65f,.83f,1.f};
    const float AmphoraR[]={.45f,.74f,1.f,.85f,.43f,.48f};
    const float BottleR[]={.70f,.88f,.92f,.90f,.27f,.30f};
    const float* Rs=Bottle?BottleR:AmphoraR;
    for(int32 K=0;K<5;++K)for(int32 I=0;I<8;++I)
    {
        const float A=2.f*PI*I/8.f,B=2.f*PI*(I+1)/8.f;
        auto Ring=[&](float Angle,int32 J)
        {return Base+FVector(FMath::Cos(Angle)*Radius*Rs[J],FMath::Sin(Angle)*Radius*Rs[J],Height*Zs[J]);};
        const float Shade=.70f+.20f*(FMath::Cos(A+PI*.25f)+1.f)*.5f;
        S.Quad(S.Color,Ring(A,K),Ring(B,K),Ring(B,K+1),Ring(A,K+1),Tint*Shade);
    }
    // Visible dark mouth with substantial lip, not a bright solid top plug.
    for(int32 I=0;I<8;++I)
    {
        const float A=2.f*PI*I/8.f,B=2.f*PI*(I+1)/8.f;
        const FVector OuterA=Base+FVector(FMath::Cos(A)*Radius*Rs[5],FMath::Sin(A)*Radius*Rs[5],Height);
        const FVector OuterB=Base+FVector(FMath::Cos(B)*Radius*Rs[5],FMath::Sin(B)*Radius*Rs[5],Height);
        S.Quad(S.Color,OuterA,OuterB,Base+FVector((OuterB.X-Base.X)*.57f,(OuterB.Y-Base.Y)*.57f,Height),
            Base+FVector((OuterA.X-Base.X)*.57f,(OuterA.Y-Base.Y)*.57f,Height),Tint*.96f);
    }
    S.Box(S.Color,Base+FVector(0,0,Height-2),{Radius*.40f,Radius*.40f,1},SRGB(21,23,23));
}

inline void CounterPanels(FParts& S,float X,float YMin,float YMax,float Z,float Height,int32 Count)
{
    const float Span=(YMax-YMin)/Count;
    for(int32 I=0;I<Count;++I)
    {
        const float Y=YMin+(I+.5f)*Span;
        S.Box(S.Wood,{X,Y,Z},{1.8f,Span-9.f,Height},FLinearColor::White*.62f);
        for(float Sign:{-1.f,1.f})
            S.Box(S.Wood,{X-1.f,Y+Sign*(Span-9)*.5f,Z},{3,4.7f,Height+7},FLinearColor::White*.88f);
        S.Box(S.Wood,{X-1.f,Y,Z+Height*.5f},{3,Span-5,4.7f});
        S.Box(S.Wood,{X-1.f,Y,Z-Height*.5f},{3,Span-5,4.7f},FLinearColor::White*.78f);
    }
}

// The key is carved relief assembled on the real front face. Its turns are
// ornament; the uninterrupted rail still supplies the long structural edge.
inline void KeyOnX(FParts& S,float X,float YMin,float YMax,float Z)
{
    const FLinearColor Bronze=SRGB(87,76,54);
    for(float Y=YMin;Y+18.f<=YMax;Y+=24.f)
    {
        S.Box(S.Metal,{X,Y+9,Z+5},{1.8f,18,2.5f},Bronze);
        S.Box(S.Metal,{X,Y+17,Z},{1.8f,2.5f,10},Bronze);
        S.Box(S.Metal,{X,Y+10,Z-4},{1.8f,14,2.5f},Bronze);
        S.Box(S.Metal,{X,Y+4,Z-1},{1.8f,2.5f,7},Bronze);
    }
}

// Original code-native surface clusters. All lie on existing faces; they do
// not change the construction silhouettes or use a painted prop photograph.
// Tangential marks are deliberately broad enough to survive the native bake.
inline void TimberWearX(FParts& S,float X,float YMin,float YMax,float ZMin,float ZMax,int32 Seed)
{
    for(int32 I=0;I<13;++I)
    {
        const int32 K=(I*37+Seed*19)%97;
        const float W=FMath::Min(7+(K%4)*3.f,(YMax-YMin)*.70f),H=2.7f+(K%3)*2.3f;
        const float Y=FMath::Lerp(YMin+W*.5f,YMax-W*.5f,(K%29)/28.f);
        const float Z=FMath::Lerp(ZMin+7,ZMax-7,((K*7)%31)/30.f);
        const FLinearColor Tint=I%4==0?SRGB(94,74,48):I%3==0?SRGB(35,28,23):SRGB(63,47,32);
        S.Quad(S.Color,{X,Y-W*.5f,Z},{X,Y+W*.28f,Z},{X,Y+W*.5f,Z+H*.46f},
            {X,Y-W*.24f,Z+H},Tint);
        if(I%4==0)
            S.Quad(S.Color,{X-.08f,Y-W*.26f,Z-2.4f},{X-.08f,Y+W*.15f,Z-2.4f},
                {X-.08f,Y+W*.28f,Z},{X-.08f,Y-W*.26f,Z},SRGB(45,35,26));
    }
}

inline void TimberWearY(FParts& S,float Y,float XMin,float XMax,float ZMin,float ZMax,int32 Seed)
{
    for(int32 I=0;I<8;++I)
    {
        const int32 K=(I*23+Seed*13)%71;
        const float X=FMath::Lerp(XMin+8,XMax-8,(K%17)/16.f);
        const float Z=FMath::Lerp(ZMin+6,ZMax-6,((K*3)%19)/18.f);
        const float W=6+(K%3)*3.f,H=3.2f+(K%2)*3.f;
        S.Quad(S.Color,{X-W*.5f,Y,Z},{X+W*.5f,Y,Z},{X+W*.28f,Y,Z+H},
            {X-W*.36f,Y,Z+H*.7f},I%3?SRGB(60,46,32):SRGB(85,65,43));
    }
}

inline void RailWear(FParts& S,float X,float YMin,float YMax,float Z)
{
    for(int32 I=0;I<7;++I)
    {
        const float Y=FMath::Lerp(YMin,YMax,I/6.f);
        const float W=I%3==0?14.f:7.f;
        S.Quad(S.Color,{X,Y-W*.5f,Z},{X+3.5f,Y-W*.24f,Z+.18f},
            {X+4.7f,Y+W*.5f,Z+.18f},{X,Y+W*.32f,Z},
            I%3==0?SRGB(102,81,52):SRGB(75,56,36));
        if(I%2==0)S.Box(S.Color,{X-.2f,Y,Z-2.3f},{1.8f,W*.70f,3.5f},SRGB(44,32,24));
    }
}

inline void RingYZ(FParts& S,float X,float Y,float Z,float RY,float RZ,float Band,FLinearColor Tint)
{
    for(int32 I=0;I<12;++I)
    {
        const float A=2.f*PI*I/12.f,B=2.f*PI*(I+1)/12.f;
        auto P=[&](float Angle,float Depth,bool Inner)
        {return FVector(X+Depth,Y+FMath::Cos(Angle)*(RY-(Inner?Band:0)),Z+FMath::Sin(Angle)*(RZ-(Inner?Band:0)));};
        S.Quad(S.Metal,P(A,-1.3f,false),P(B,-1.3f,false),P(B,-1.3f,true),P(A,-1.3f,true),Tint);
        S.Quad(S.Metal,P(A,1.3f,false),P(B,1.3f,false),P(B,-1.3f,false),P(A,-1.3f,false),Tint*.63f);
    }
}

inline void HangingLantern(FParts& S,FVector Position)
{
    const FLinearColor Bronze=SRGB(83,70,47),DarkIron=SRGB(46,46,39);
    // A real bracket and three connected ring links meet the canopy support.
    S.Box(S.Metal,Position+FVector(-11,-11.5f,35),{5,27,5},DarkIron);
    S.Box(S.Metal,Position+FVector(-5.5f,0,35),{16,5,5},DarkIron);
    S.Box(S.Metal,Position+FVector(-11,-23,35),{5,5,12},DarkIron);
    for(float Z:{23.f,29.f,35.f})RingYZ(S,Position.X,Position.Y,Position.Z+Z,3.2f,4.3f,2.3f,DarkIron);
    Vessel(S,Position,8,19,SRGB(77,65,42),true);
    // A muted warm pane sits behind a substantial cage, without bloom/light.
    S.Quad(S.Color,Position+FVector(-7.2f,-4.2f,5),Position+FVector(-7.2f,4.2f,5),
        Position+FVector(-7.2f,4.2f,14),Position+FVector(-7.2f,-4.2f,14),SRGB(135,94,49));
    for(float Y:{-5.f,5.f})S.Box(S.Metal,Position+FVector(-7.8f,Y,10),{2.5f,2.5f,17},Bronze);
    S.Box(S.Metal,Position+FVector(-7.8f,0,4),{2.5f,12,3},Bronze);
    S.Box(S.Metal,Position+FVector(-7.8f,0,16),{2.5f,12,3},Bronze);
}

inline void PortalInterior(FParts& S)
{
    constexpr int32 Segments=24;
    auto Rim=[](float A,float Radius,float Depth)
    {
        const float Uneven=1.f+.028f*FMath::Sin(A*5.f)+.018f*FMath::Cos(A*9.f);
        return FVector(FMath::Cos(A)*46.f*Radius*Uneven,Depth,
            183+FMath::Sin(A)*146.f*Radius*Uneven);
    };
    // Nested concave depth layers. Green energy remains localized inside a
    // charcoal recess; the surrounding blue stone retains the scene's grade.
    for(int32 I=0;I<Segments;++I)
    {
        const float A=2.f*PI*I/Segments,B=2.f*PI*(I+1)/Segments;
        S.Quad(S.Color,{0,-22,183},Rim(A,.69f,-17),Rim(B,.69f,-17),Rim(B,.69f,-17),SRGB(10,27,23));
        S.Quad(S.Color,Rim(A,.69f,-17),Rim(B,.69f,-17),Rim(B,.93f,-9),Rim(A,.93f,-9),SRGB(12,48,40));
        const FLinearColor Edge=I%7==1||I%7==2?SRGB(39,132,104):SRGB(22,80,68);
        S.Quad(S.Color,Rim(A,.93f,-9),Rim(B,.93f,-9),Rim(B,1.f,-3),Rim(A,1.f,-3),Edge);
        if(I%5==1)
            S.Quad(S.Color,Rim(A,.85f,-10),Rim(B,.85f,-10),Rim(B,.91f,-6),Rim(A,.91f,-6),SRGB(31,108,87));
    }
    // Uneven suspended mist islands are independent curved silhouettes at
    // different depths, not contour-checked rectangles or uniform scan lines.
    const FVector Islands[]={{-19,-11,91},{14,-8,146},{-11,-12,209},{16,-5,265},{-4,-9,302}};
    for(int32 K=0;K<5;++K)
    {
        const float RX=K%2?15.f:20.f,RZ=K%2?9.f:7.f;
        const FVector Center=Islands[K];
        for(int32 I=0;I<10;++I)
        {
            const float A=2.f*PI*I/10.f,B=2.f*PI*(I+1)/10.f;
            auto P=[&](float Angle)
            {return Center+FVector(FMath::Cos(Angle)*RX*(1+.12f*FMath::Sin(3*Angle)),
                1.8f*FMath::Cos(Angle),FMath::Sin(Angle)*RZ);};
            S.Quad(S.Color,Center,P(A),P(B),P(B),K%2?SRGB(16,62,51):SRGB(22,81,66));
        }
    }
    // A pair of broad curved wisps connects mist to the interior perimeter.
    for(float Sign:{-1.f,1.f})for(int32 I=0;I<8;++I)
    {
        const float Z0=48+I*34.f,Z1=Z0+34;
        const float X0=Sign*(31+6*FMath::Sin(I*1.4f)),X1=Sign*(31+6*FMath::Sin((I+1)*1.4f));
        const float W0=2.6f+(I%3),W1=2.6f+((I+1)%3);
        S.Quad(S.Color,{X0-W0,-6,Z0},{X0+W0,-6,Z0},{X1+W1,-2,Z1},{X1-W1,-2,Z1},
            I%3==0?SRGB(40,154,116):SRGB(24,97,77));
    }
    // Thin, broken branches have real depth and irregular organic silhouettes.
    // Their limited bright pixels read as energy without a room-wide green wash.
    for(int32 Branch=0;Branch<3;++Branch)for(int32 I=0;I<9;++I)
    {
        if((I+Branch*2)%7==0)continue;
        const float Z0=65+I*25.f+Branch*5.f,Z1=Z0+24.f;
        const float X0=(Branch-1)*15.f+7.f*FMath::Sin(I*1.7f+Branch);
        const float X1=(Branch-1)*15.f+7.f*FMath::Sin((I+1)*1.7f+Branch);
        const float Width=I%3==0?2.34375f:4.6875f;
        S.Quad(S.Color,{X0-Width,-.6f,Z0},{X0+Width,-.6f,Z0},
            {X1+Width,-.2f,Z1},{X1-Width,-.2f,Z1},I%4==1?SRGB(61,208,153):SRGB(34,139,102));
    }
}

inline UProceduralMeshComponent* Emit(ARogueArena* Arena,const TCHAR* Name,FGeometry& G,
    const TCHAR* Texture,const TCHAR* Service)
{
    if(G.V.IsEmpty())return nullptr;
    auto* Parent=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Art/LobbyRestart/DimensionalPass/M_DimensionalFurniture.M_DimensionalFurniture"));
    auto* Atlas=LoadObject<UTexture2D>(nullptr,Texture);
    if(!Parent||!Atlas)
    {
        UE_LOG(LogTemp,Error,TEXT("Dimensional furniture material/texture missing: %s texture=%s"),Name,Texture);
        return nullptr;
    }
    auto* Body=ApprovedLobby::Mesh(Arena,Name,G,TEXT("M_ApprovedStructure"),false,true);
    auto* MID=UMaterialInstanceDynamic::Create(Parent,Body);
    MID->SetTextureParameterValue(TEXT("AtlasTexture"),Atlas);
    MID->SetVectorParameterValue(TEXT("Tint"),FLinearColor::White);
    MID->SetScalarParameterValue(TEXT("EmissiveScale"),1.f);
    MID->SetScalarParameterValue(TEXT("ForegroundVisibility"),1.f);
    Body->SetMaterial(0,MID);
    Body->ComponentTags.AddUnique(TEXT("LobbyDimensionalGeometry"));
    Body->ComponentTags.AddUnique(FName(Service));
    return Body;
}

inline void EmitParts(ARogueArena* Arena,const TCHAR* Prefix,const TCHAR* Service,FParts& S)
{
    const FString Stem(Prefix);
    Emit(Arena,*(Stem+TEXT("Wood")),S.Wood,
        TEXT("/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMerchantWood64.T_ApprovedMerchantWood64"),Service);
    Emit(Arena,*(Stem+TEXT("Stone")),S.Stone,
        TEXT("/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedStoneFaces64.T_ApprovedStoneFaces64"),Service);
    Emit(Arena,*(Stem+TEXT("Cloth")),S.Cloth,
        TEXT("/Game/Art/LobbyRestart/ApprovedConcept/T_ApprovedMerchantCloth64.T_ApprovedMerchantCloth64"),Service);
    Emit(Arena,*(Stem+TEXT("Metal")),S.Metal,TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"),Service);
    Emit(Arena,*(Stem+TEXT("Contents")),S.Color,TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"),Service);
    for(const FParts::FGuideBox& Core:S.GuideBoxes)
    {
        FVector Lo=Core.Geometry->V[Core.FirstVertex],Hi=Lo;
        for(int32 I=Core.FirstVertex;I<Core.FirstVertex+24;++I)
        {
            const FVector V=Core.Geometry->V[I];
            Lo.X=FMath::Min(Lo.X,V.X);Lo.Y=FMath::Min(Lo.Y,V.Y);Lo.Z=FMath::Min(Lo.Z,V.Z);
            Hi.X=FMath::Max(Hi.X,V.X);Hi.Y=FMath::Max(Hi.Y,V.Y);Hi.Z=FMath::Max(Hi.Z,V.Z);
        }
        const TCHAR* Group=Core.Geometry==&S.Wood?TEXT("Wood"):Core.Geometry==&S.Stone?TEXT("Stone"):
            Core.Geometry==&S.Metal?TEXT("Metal"):Core.Geometry==&S.Cloth?TEXT("Cloth"):TEXT("Contents");
        UE_LOG(LogTemp,Display,TEXT("DimensionalGuideCore family=%s component=%s mesh_group=%s first_vertex=%d vertex_count=24 bounds_min=%s bounds_max=%s actual_center=%s actual_size=%s"),
            Prefix,Core.Name,Group,Core.FirstVertex,*Lo.ToString(),*Hi.ToString(),*((Lo+Hi)*.5f).ToString(),*(Hi-Lo).ToString());
    }
    UE_LOG(LogTemp,Display,TEXT("DimensionalLobbyGeometry family=%s service=%s foot=%s guide_scale=%.9f vertices=%d camera_axes=+/-37.45371956 material=M_DimensionalFurniture native_density=2.34375"),
        Prefix,Service,*S.Foot.ToString(),S.Fit,S.Wood.V.Num()+S.Stone.V.Num()+S.Cloth.V.Num()+S.Metal.V.Num()+S.Color.V.Num());
}
}

namespace ApprovedLobby
{
inline void BuildEquipment(ARogueArena* Arena)
{
    using namespace ApprovedDimensionalProps;
    FParts S(RogueLobbyLayout::StationFoot(2),EquipmentFit);
    S.CoreBox(S.Stone,TEXT("GroundPlinth"),{0,0,6},{84,242,12});
    S.CoreBox(S.Wood,TEXT("DeepCounter"),{0,0,50},{76,224,76},FLinearColor::White*.86f);
    S.CoreBox(S.Wood,TEXT("CounterTop"),{-4,0,91},{86,238,10});
    S.CoreBox(S.Wood,TEXT("RackUpright-107"),{25,-107,116},{12,12,208});
    S.CoreBox(S.Wood,TEXT("RackUpright107"),{25,107,116},{12,12,208});
    S.CoreBox(S.Wood,TEXT("RackCrossRail"),{25,0,213},{14,224,14});
    CounterPanels(S,-39,-109,109,48,44,4);
    KeyOnX(S,-42,-104,104,77);
    for(float Y:{-107.f,107.f})
    {
        S.Box(S.Metal,{25,Y,38},{13,13,9},SRGB(65,64,57));
        S.Box(S.Metal,{25,Y,195},{13,13,7},SRGB(80,70,49));
    }
    Sword(S,17,-74,158,65,13);
    Sword(S,17,18,154,60,12);
    // A hammered cuirass and a short spear occupy the other guide volumes.
    TArray<FVector2D> Armor={{-41,125},{-44,169},{-35,186},{-24,186},{-17,169},{-19,125}};
    ExtrudeX(S,S.Metal,17,10,Armor,SRGB(76,80,77));
    S.Box(S.Metal,{11,-30,154},{2,3,48},SRGB(98,91,68));
    S.Box(S.Wood,{17,63,153},{5,5,65},FLinearColor::White*.78f);
    TArray<FVector2D> Spear={{57,174},{63,193},{69,174},{63,168}};
    ExtrudeX(S,S.Metal,17,4,Spear,SRGB(95,106,105));
    for(float Y:{-74.f,-30.f,18.f,63.f})
        S.Box(S.Metal,{15,Y,205},{7,4.7f,13},SRGB(71,64,48));
    Shield(S,-31,-72,112,21,SRGB(47,61,59));
    Shield(S,-31,13,112,20,SRGB(66,47,44));
    Shield(S,-31,66,112,19,SRGB(52,56,66));
    // Raised rim wear and sparse laurel-like chevrons add Greek character at
    // the native scale, while the shield bodies retain their curved outlines.
    for(float Y:{-72.f,13.f,66.f})
    {
        RingYZ(S,-37,Y,112,14,14,2.6f,SRGB(87,77,54));
        for(float Sign:{-1.f,1.f})
        {
            const TArray<FVector2D> Leaf={{Y+Sign*8,104},{Y+Sign*14,108},
                {Y+Sign*9,115},{Y+Sign*7,111}};
            ExtrudeX(S,S.Metal,-37.7f,2.6f,Leaf,SRGB(96,82,54));
        }
    }
    TimberWearX(S,-41.7f,-103,103,30,68,7);
    TimberWearY(S,112.3f,-31,29,20,81,2);
    RailWear(S,-47,-99,99,96.3f);
    for(float Y:{-107.f,107.f})
    {
        TimberWearX(S,18.7f,Y-4,Y+4,44,187,Y<0?1:4);
        S.Box(S.Metal,{18.6f,Y,192},{2.7f,7,4.7f},SRGB(100,84,54));
    }
    // A few substantial worn nicks, not a uniform miniature brick pattern.
    S.Box(S.Wood,{-43,94,91},{2,9,3},FLinearColor::White*.48f);
    S.Box(S.Wood,{25,-107,129},{12.4f,1.5f,8},FLinearColor::White*.48f);
    EmitParts(Arena,TEXT("DimensionalEquipment"),TEXT("TalentShrine"),S);
}

inline void BuildMerchant(ARogueArena* Arena)
{
    using namespace ApprovedDimensionalProps;
    FParts S(RogueLobbyLayout::StationFoot(4),1.85f);
    S.CoreBox(S.Stone,TEXT("GroundPlinth"),{0,0,5},{178,206,10},FLinearColor::White*.86f);
    S.CoreBox(S.Wood,TEXT("CounterBody"),{-59,0,51},{48,190,82},FLinearColor::White*.85f);
    S.CoreBox(S.Wood,TEXT("CounterTop"),{-61,0,96},{56,206,8});
    for(float X:{-74.f,74.f})for(float Y:{-89.f,89.f})
    {
        const TCHAR* Name=X<0?(Y<0?TEXT("CornerPost(-74, -89)"):TEXT("CornerPost(-74, 89)")):
            (Y<0?TEXT("CornerPost(74, -89)"):TEXT("CornerPost(74, 89)"));
        S.CoreBox(S.Wood,Name,{X,Y,89},{10,10,158});
        S.Box(S.Metal,{X,Y,17},{11,11,10},SRGB(59,58,51));
        S.Box(S.Metal,{X,Y,151},{11,11,6},SRGB(75,65,46));
    }
    S.CoreBox(S.Wood,TEXT("FrontEaveBar"),{-78,0,168},{12,198,10});
    S.CoreBox(S.Wood,TEXT("RearEaveBar"),{78,0,168},{12,198,10});
    S.CoreBox(S.Wood,TEXT("RoofRidge"),{0,0,210},{174,10,10});
    CounterPanels(S,-84,-93,93,49,52,3);
    KeyOnX(S,-86,-87,87,84);
    // True pitched rafters connect the eaves to the ridge. Cloth folds may sag
    // between them, but every straight ridge/eave length remains world-X.
    for(float X:{-74.f,74.f})for(float Sign:{-1.f,1.f})
    {
        Beam(S,S.Wood,{X,0,209},{X,Sign*94,166},6,5,FLinearColor::White*.88f);
    }
    for(float Sign:{-1.f,1.f})for(int32 I=0;I<6;++I)
    {
        const float X0=-84+28.f*I,X1=X0+28;
        const float Fold0=I%2?3.f:0.f,Fold1=(I+1)%2?3.f:0.f;
        const FVector A(X0,0,214),B(X1,0,214),C(X1,Sign*50,190.5f-Fold1),D(X0,Sign*50,190.5f-Fold0);
        const FVector E(X1,Sign*100,167),F(X0,Sign*100,167);
        const float U0=(X0+84)/150.f,U1=(X1+84)/150.f;
        const float FoldShade=I%3==0?.91f:I%3==1?.79f:.85f;
        S.Quad(S.Color,A,B,C,D,SRGB(79,29,39)*FoldShade,{U0,0},{U1,0},{U1,.37f},{U0,.37f});
        S.Quad(S.Color,D,C,E,F,SRGB(67,23,35)*(FoldShade*.93f),{U0,.37f},{U1,.37f},{U1,.73f},{U0,.73f});
        S.Quad(S.Color,F,E,E-FVector(0,-Sign*2,10+(I%2)*3),F-FVector(0,-Sign*2,10+((I+1)%2)*3),
            SRGB(51,19,29)*.86f,{U0,.73f},{U1,.73f},{U1,.84f},{U0,.84f});
        // Coarse shaded fold fragments follow the cloth's real sagged planes.
        // They are native-sized grouped color, not high-frequency grain.
        auto FoldPoint=[&](float X,float Y)
        {
            const float T=(X-X0)/28.f;
            const float Sag=FMath::Lerp(Fold0,Fold1,T)*(1-FMath::Abs(FMath::Abs(Y)-50)/50.f);
            return FVector(X,Sign*Y,214-Y*.47f-Sag+.45f);
        };
        if(I!=1&&I!=4)
        {
            S.Quad(S.Color,FoldPoint(X0+5,17),FoldPoint(X0+12,21),FoldPoint(X0+13,61),FoldPoint(X0+8,74),
                I%2?SRGB(82,30,41):SRGB(97,37,48));
            S.Quad(S.Color,FoldPoint(X0+18,62),FoldPoint(X0+25,66),FoldPoint(X0+23,91),FoldPoint(X0+16,87),
                SRGB(73,26,37));
        }
    }
    // Loose burgundy apron over one counter panel, with real folded depth.
    for(int32 I=0;I<4;++I)
    {
        const float Y=-45+15.f*I;
        S.Quad(S.Color,{-88,Y,92},{-88,Y+15,92},{-87-(I%2)*2.f,Y+15,44+(I%2)*3.f},
            {-87-((I+1)%2)*2.f,Y,44+((I+1)%2)*3.f},SRGB(67,41,42)*(I%2?.88f:1.f));
    }
    S.CoreBox(S.Wood,TEXT("SideCrateVolume"),{43,62,32},{48,58,44},FLinearColor::White*.81f);
    for(float Y:{41.f,83.f})S.Box(S.Metal,{43,Y,33},{49,4.7f,44},SRGB(61,61,53));
    for(float X:{25.f,61.f})S.Box(S.Wood,{X,62,55},{4.7f,58,4.7f});
    Vessel(S,{-62,-68,100},10,28,SRGB(81,66,51));
    Vessel(S,{-58,19,100},8,31,SRGB(48,66,61),true);
    Vessel(S,{-62,50,100},10,22,SRGB(96,80,61));
    Vessel(S,{43,57,55},12,33,SRGB(87,68,53));
    // Stacked folded cloth and a small covered book are actual volumes.
    S.Box(S.Color,{-58,-23,104},{28,34,7},SRGB(41,57,58));
    S.Box(S.Color,{-59,-22,109},{25,31,4},SRGB(56,68,64));
    S.Box(S.Color,{-60,77,104},{24,18,6},SRGB(57,44,40));
    S.Box(S.Color,{-60,77,103},{21,16,3},SRGB(106,100,81));
    TimberWearX(S,-86.9f,-88,88,25,70,11);
    TimberWearY(S,95.3f,-79,-39,23,79,5);
    TimberWearY(S,91.5f,24,62,17,46,8);
    RailWear(S,-88.8f,-87,87,100.3f);
    HangingLantern(S,{-63,-66,127});
    for(float Y:{-89.f,89.f})
    {
        TimberWearX(S,-79.3f,Y-4,Y+4,32,133,Y<0?7:3);
        S.Box(S.Metal,{-79.4f,Y,150},{2.7f,6,4.7f},SRGB(103,84,53));
    }
    EmitParts(Arena,TEXT("DimensionalMerchant"),TEXT("Forge"),S);
}

inline void BuildChest(ARogueArena* Arena)
{
    using namespace ApprovedDimensionalProps;
    FParts S(RogueLobbyLayout::StationFoot(1),ChestFit);
    S.CoreBox(S.Wood,TEXT("Body"),{0,0,29},{76,104,58},FLinearColor::White*.9f);
    S.CoreBox(S.Wood,TEXT("ThickLid"),{0,0,64},{82,110,12});
    S.CoreBox(S.Metal,TEXT("FrontLatch"),{-40,0,39},{6,14,28},SRGB(90,78,52));
    S.CoreBox(S.Metal,TEXT("BackHinge-36"),{38,-36,59},{8,14,15},SRGB(72,68,54));
    S.CoreBox(S.Metal,TEXT("BackHinge36"),{38,36,59},{8,14,15},SRGB(72,68,54));
    for(float Y:{-34.f,34.f})
    {
        S.CoreBox(S.Metal,Y<0?TEXT("LidBand-34"):TEXT("LidBand34"),{0,Y,71},{82,8,3},SRGB(94,81,55));
        S.Box(S.Metal,{-39,Y,29},{3,8,57},SRGB(71,67,52));
        S.Box(S.Metal,{39,Y,29},{3,8,57},SRGB(61,61,51));
        for(float Z:{12.f,48.f})S.Box(S.Metal,{-41,Y,Z},{2.5f,4.7f,4.7f},SRGB(110,94,65));
    }
    CounterPanels(S,-38.8f,-30,30,31,34,1);
    // Thick lock housing and inset keyhole. It remains separate from the lid.
    S.Box(S.Metal,{-43.5f,0,35},{2,16,16},SRGB(99,85,55));
    S.Box(S.Color,{-45,0,34},{.7f,3,7},SRGB(24,27,25));
    for(float Y:{-50.f,50.f})
    {
        S.Box(S.Metal,{0,Y,6},{76,5,10},SRGB(67,64,51));
        S.Box(S.Metal,{0,Y,57},{77,5,6},SRGB(79,72,52));
    }
    // Native-sized chips and shallow joints retain broad wood surfaces.
    S.Box(S.Wood,{-41,43,65},{2,9,3},FLinearColor::White*.47f);
    S.Box(S.Wood,{18,0,70.7f},{12,2.5f,1.2f},FLinearColor::White*.53f);
    TimberWearX(S,-42.4f,-27,27,16,48,4);
    TimberWearY(S,52.3f,-30,30,15,48,6);
    RailWear(S,-40.8f,-46,46,70.4f);
    RingYZ(S,-43.8f,0,35,6,6,2.4f,SRGB(111,92,59));
    // Unequal lid patches are broad aged timber, rather than repeating fine
    // seams. Dark corners and selected bronze wear keep hardware subdued.
    const FVector LidMarks[]={{-18,-13,70.5f},{15,18,70.5f},{-7,43,70.5f}};
    for(int32 I=0;I<3;++I)
    {
        const FVector P=LidMarks[I];
        S.Quad(S.Color,P+FVector(-6,-4,0),P+FVector(8,-2,0),P+FVector(5,5,0),P+FVector(-4,3,0),
            I==1?SRGB(86,64,40):SRGB(56,40,27));
    }
    for(float Y:{-34.f,34.f})
    {
        S.Box(S.Metal,{-23,Y,72.7f},{9,5,1},SRGB(114,94,60));
        S.Box(S.Color,{17,Y,72.7f},{7,4,1},SRGB(45,45,35));
    }
    EmitParts(Arena,TEXT("DimensionalChest"),TEXT("Armory"),S);
}

inline void BuildPortal(ARogueArena* Arena)
{
    using namespace ApprovedDimensionalProps;
    FParts S(RogueLobbyLayout::StationFoot(0),PortalFit);
    S.CoreBox(S.Stone,TEXT("LowerBase"),{0,0,8},{170,86,16});
    S.CoreBox(S.Stone,TEXT("RaisedSill"),{0,0,22},{154,66,12});
    for(float X:{-62.f,62.f})
    {
        S.CoreBox(S.Stone,X<0?TEXT("StoneUpright-62"):TEXT("StoneUpright62"),{X,0,185},{25,48,314});
        // Shallow front fluting and capital relief keep the approved jamb core.
        for(float DX:{-6.f,0.f,6.f})
            S.Box(S.Color,{X+DX,24.8f,185},{2.5f,1.3f,267},SRGB(32,42,46));
        S.Box(S.Stone,{X,0,38},{25,49.5f,16},FLinearColor::White*.83f);
        S.Box(S.Stone,{X,0,330},{25,49.5f,16},FLinearColor::White*.9f);
        S.Box(S.Color,{X,24.9f,95},{19,1.4f,2.5f},SRGB(33,43,47));
        S.Box(S.Color,{X-4,24.9f,232},{2.5f,1.4f,15},SRGB(28,37,40));
        const float MarksZ[]={68,117,161,239,288,317};
        for(int32 I=0;I<6;++I)
        {
            const float DX=I%2?-5.f:4.f,Z=MarksZ[I];
            S.Quad(S.Color,{X+DX-4,25.5f,Z},{X+DX+5,25.5f,Z+1},
                {X+DX+3,25.5f,Z+7},{X+DX-2,25.5f,Z+5},
                I%3==0?SRGB(49,59,61):SRGB(28,40,43));
        }
    }
    S.CoreBox(S.Stone,TEXT("StoneHeader"),{0,0,350},{152,56,16});
    S.CoreBox(S.Stone,TEXT("HeaderCap"),{0,0,363},{164,66,10});
    // Quiet Greek key frieze on the lintel's actual +Y plane.
    for(float X=-62;X<62;X+=22)
    {
        S.Box(S.Metal,{X+8,28.8f,352},{16,1.4f,2.5f},SRGB(70,70,53));
        S.Box(S.Metal,{X+15,28.8f,348},{2.5f,1.4f,8},SRGB(70,70,53));
        S.Box(S.Metal,{X+9,28.8f,345},{12,1.4f,2.5f},SRGB(62,65,52));
    }
    PortalInterior(S);
    S.Box(S.Color,{0,9,29},{39,5,1.5f},SRGB(88,19,34));
    EmitParts(Arena,TEXT("DimensionalPortal"),TEXT("DescentGate"),S);
}
}
