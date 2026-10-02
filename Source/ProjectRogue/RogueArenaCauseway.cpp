#include "RogueArena.h"
#include "RogueCausewayArchitecture.h"
#include "RogueEnvironmentLayout.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

void ARogueArena::BuildCausewayChunk(FIntPoint Coordinate)
{
    if(Chunks.Contains(Coordinate))return;
    FChunk& Chunk=Chunks.Add(Coordinate);BuildingChunk=&Chunk;
    Chunk.Signature=ChunkSeed(Coordinate,DecorationSeed^0x3ca05);
    const FVector LogicalCenter(double(Coordinate.X)*ChunkSize,double(Coordinate.Y)*ChunkSize,0);
    const FVector Center=ToLocalPosition(LogicalCenter);
    using namespace RogueCausewayArchitecture;
    const FRect Clip={LogicalCenter.X-ChunkSize*.5,LogicalCenter.X+ChunkSize*.5,LogicalCenter.Y-ChunkSize*.5,LogicalCenter.Y+ChunkSize*.5};

    Ground(Center+FVector(0,0,WaterHeight),{ChunkSize+2.f,ChunkSize+2.f},FLinearColor::White,true,1.f,TEXT("CausewayWater"))->ComponentTags.Add(TEXT("CausewayDepths"));
    Ground(Center+FVector(0,0,-380),{ChunkSize,ChunkSize},FLinearColor(.08f,.18f,.16f),true,1.f,TEXT("CausewayMist"))->ComponentTags.Add(TEXT("CausewayDepthMist"));
    const TArray<FRect> Visible=FloorPieces(Clip);
    for(const FRect& R:Visible)
    {
        const FVector P=ToLocalPosition(FVector((R.MinX+R.MaxX)*.5,(R.MinY+R.MaxY)*.5,-3));
        Ground(P,{R.MaxX-R.MinX,R.MaxY-R.MinY},FLinearColor(.80f,.86f,.88f),true,1.f,TEXT("CausewayStone"))->ComponentTags.Add(TEXT("CausewayDeck"));
        Chunk.Signature=HashCombineFast(Chunk.Signature,GetTypeHash(FVector2D(R.MinX,R.MinY)));
    }

    // One renderer per material treatment, even when a chunk contains many
    // connected stones. Instances are visual only and rebase with their tracked
    // component; movement continues to use the unchanged finite floor.
    UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Art/MourningCauseway/Environment/SM_CausewayBlock.SM_CausewayBlock"));
    UMaterialInterface* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/MourningCauseway/Environment/M_CausewayMasonry.M_CausewayMasonry"));
    const auto Renderer=[&](FName Tag,FLinearColor Tint)
    {
        auto* Mesh=NewObject<UInstancedStaticMeshComponent>(this);
        Mesh->SetupAttachment(RootComponent);Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetRelativeLocation(Center);Mesh->SetStaticMesh(Cube);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);Mesh->SetCastShadow(false);Mesh->bReceivesDecals=false;
        Mesh->ComponentTags.Add(Tag);Mesh->ComponentTags.Add(TEXT("CausewayArchitecture"));
        if(Parent)
        {
            auto* Material=UMaterialInstanceDynamic::Create(Parent,Mesh);
            Material->SetVectorParameterValue(TEXT("Tint"),Tint);
            Material->SetVectorParameterValue(TEXT("WorldOriginOffset"),FLinearColor(LogicalCenter-Center));
            Material->SetScalarParameterValue(TEXT("WorldUVScale"),1.f/384.f);
            Mesh->SetMaterial(0,Material);
        }
        AddInstanceComponent(Mesh);Mesh->RegisterComponent();Mesh->SetComponentTickEnabled(false);Track(Mesh);
        return Mesh;
    };
    UInstancedStaticMeshComponent *Foundation=nullptr,*Parapet=nullptr,*Coping=nullptr,*Supports=nullptr;
    const auto Box=[&](UInstancedStaticMeshComponent*& Mesh,FName Tag,FLinearColor Tint,FVector Position,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
    {
        if(!Mesh)Mesh=Renderer(Tag,Tint);
        Mesh->AddInstance(FTransform(Rotation,Position-LogicalCenter,Size/100.));
    };
    const FLinearColor FoundationTint(.42f,.49f,.52f),WallTint(.63f,.70f,.71f),CapTint(.86f,.88f,.83f),SupportTint(.33f,.42f,.46f);
    for(const FRect& R:Visible)
        Box(Foundation,TEXT("CausewayFoundation"),FoundationTint,{(R.MinX+R.MaxX)*.5,(R.MinY+R.MaxY)*.5,(DeckBottom-4.)*.5},
            {R.MaxX-R.MinX,R.MaxY-R.MinY,-4.-DeckBottom});

    for(const FBoundaryEdge& Whole:Edges())
    {
        FBoundaryEdge Edge;
        if(ClipEdge(Whole,Clip,Edge))
        {
            const FVector Mid=(Edge.A+Edge.B)*.5;
            const double Height=RailHeight(Edge.Outward);
            const FRotator Rotation(0,Edge.AlongX()?0.:90.,0);
            Box(Foundation,TEXT("CausewayFoundation"),FoundationTint,Mid+Edge.Outward*26.+FVector(0,0,(DeckBottom-4.)*.5),{Edge.Length(),52.,-4.-DeckBottom},Rotation);
            Box(Parapet,TEXT("CausewayParapet"),WallTint,Mid+Edge.Outward*(RailWidth*.5)+FVector(0,0,(Height-4.)*.5),{Edge.Length(),RailWidth,Height+4.},Rotation);
            Box(Coping,TEXT("CausewayCoping"),CapTint,Mid+Edge.Outward*(CopingWidth*.5)+FVector(0,0,Height+6.),{Edge.Length(),CopingWidth,12.},Rotation);
            Box(Foundation,TEXT("CausewayFoundation"),FoundationTint,Mid+Edge.Outward*36.+FVector(0,0,DeckBottom+8.),{Edge.Length(),72.,16.},Rotation);
        }

        // Arch spacing belongs to each complete boundary run, never to its
        // current streamed fragment. A stone is owned by one logical chunk.
        const FVector Along=Whole.Direction();
        const int32 Bays=FMath::Max(1,FMath::CeilToInt(Whole.Length()/768.));
        const double Span=Whole.Length()/Bays;
        const double PierWidth=FMath::Clamp(Span*.17,64.,130.);
        const double Spring=-500.,Rise=326.;
        const auto SupportBox=[&](FVector Position,FVector Size,FRotator Rotation)
        {
            if(OwnsPoint(Clip,Position))Box(Supports,TEXT("CausewaySupports"),SupportTint,Position,Size,Rotation);
        };
        const FRotator AlongRotation(0,Whole.AlongX()?0.:90.,0);
        for(int32 I=0;I<=Bays;++I)
        {
            // End piers sit inside the run, leaving the corner to its return.
            const double At=FMath::Clamp(I*Span,PierWidth*.5,Whole.Length()-PierWidth*.5);
            const FVector Foot=Whole.A+Along*At+Whole.Outward*28.;
            SupportBox(Foot+FVector(0,0,(PierBottom+DeckBottom)*.5),{PierWidth,140.,DeckBottom-PierBottom},AlongRotation);
            SupportBox(Foot+FVector(0,0,DeckBottom-24.),{PierWidth+28.,168.,48.},AlongRotation);
            SupportBox(Foot+FVector(0,0,PierBottom+28.),{PierWidth+40.,182.,56.},AlongRotation);
            if(Whole.Length()>=280.||I==0)
            {
                const double PostAt=Whole.Length()<280.?Whole.Length()*.5:FMath::Clamp(I*Span,46.,Whole.Length()-46.);
                const FVector Post=Whole.A+Along*PostAt;
                if(OwnsPoint(Clip,Post+Whole.Outward*42.))
                {
                    const double Height=PostHeight(Whole.Outward);
                    Box(Parapet,TEXT("CausewayParapet"),WallTint,Post+Whole.Outward*36.+FVector(0,0,(Height-4.)*.5),{84.,72.,Height+4.},AlongRotation);
                    Box(Coping,TEXT("CausewayCoping"),CapTint,Post+Whole.Outward*42.+FVector(0,0,Height+6.),{92.,84.,12.},AlongRotation);
                }
            }
        }
        if(Span<280.)continue;
        constexpr int32 ArchStones=12;
        for(int32 Bay=0;Bay<Bays;++Bay)for(int32 I=0;I<ArchStones;++I)
        {
            const double Angle0=PI*I/ArchStones,Angle1=PI*(I+1)/ArchStones;
            const double HalfSpan=(Span-PierWidth*.6)*.5;
            const FVector Base=Whole.A+Along*((Bay+.5)*Span)+Whole.Outward*29.;
            const FVector A=Base+Along*(FMath::Cos(Angle0)*HalfSpan)+FVector(0,0,Spring+FMath::Sin(Angle0)*Rise);
            const FVector B=Base+Along*(FMath::Cos(Angle1)*HalfSpan)+FVector(0,0,Spring+FMath::Sin(Angle1)*Rise);
            // Overlapping radial blocks make a solid arch ring with an open
            // water silhouette beneath; faces follow the actual ground axes.
            SupportBox((A+B)*.5,{FVector::Dist(A,B)+7.,100.,62.},(B-A).Rotation());
            // Spandrels carry the slab down to the arch's outer ring. Without
            // these shoulders the arch would float beneath a separate deck.
            const double Bottom=FMath::Min(A.Z,B.Z)+20.;
            const double Width=FMath::Abs(FVector::DotProduct(A-B,Along));
            if(Bottom<DeckBottom&&Width>1.)
            {
                FVector Shoulder=(A+B)*.5;Shoulder.Z=(Bottom+DeckBottom)*.5;
                SupportBox(Shoulder,{Width+1.,100.,DeckBottom-Bottom},AlongRotation);
            }
        }
    }

    for(const FCorner& Corner:ConvexCorners())
    {
        const FVector P=Corner.Vertex+Corner.Outward*(CopingWidth*.5);
        if(!OwnsPoint(Clip,P))continue;
        const double Height=FMath::Min(RailHeight({Corner.Outward.X,0,0}),RailHeight({0,Corner.Outward.Y,0}));
        Box(Foundation,TEXT("CausewayFoundation"),FoundationTint,Corner.Vertex+Corner.Outward*26.+FVector(0,0,(DeckBottom-4.)*.5),{52.,52.,-4.-DeckBottom});
        Box(Parapet,TEXT("CausewayParapet"),WallTint,Corner.Vertex+Corner.Outward*(RailWidth*.5)+FVector(0,0,(Height-4.)*.5),{RailWidth,RailWidth,Height+4.});
        Box(Coping,TEXT("CausewayCoping"),CapTint,P+FVector(0,0,Height+6.),{CopingWidth,CopingWidth,12.});
    }

    // Bronze lane seams remain shallow accents in the three open routes.
    for(double Y:{-600.,600.})
    {
        const double X0=FMath::Max(Clip.MinX,RogueCausewayWorld::Start),X1=FMath::Min(Clip.MaxX,RogueCausewayWorld::End);
        if(X1>X0&&Y>=Clip.MinY&&Y<Clip.MaxY)
            Ground(ToLocalPosition(FVector((X0+X1)*.5,Y,-2.9)),{X1-X0,7},FLinearColor(.31f,.24f,.13f))->ComponentTags.Add(TEXT("CausewayLaneSeam"));
    }

    // Water-level Greek remnants sit in the same side chunk as the deck edge,
    // close enough to read through the far arches at the normal fixed view.
    if((Coordinate.Y==-1||Coordinate.Y==1)&&
        LogicalCenter.X>RogueCausewayWorld::Start&&LogicalCenter.X<RogueCausewayWorld::End)
    {
        const double Side=Coordinate.Y<0?-1.:1.;
        if(Coordinate.X%2==0)
        {
            auto* Ruin=Prop(TEXT("BrokenColumn"),ToLocalPosition({LogicalCenter.X+220.,Side*1860.,WaterHeight+15.}),130,260,FLinearColor(.26f,.34f,.36f));
            if(Ruin)Ruin->ComponentTags.Add(TEXT("CausewayDistantRuins"));
        }
        if(Coordinate.X%3==0)
        {
            auto* Ruin=Prop(TEXT("Arch"),ToLocalPosition({LogicalCenter.X-120.,Side*1940.,WaterHeight+8.}),360,360,FLinearColor(.22f,.30f,.33f));
            if(Ruin)Ruin->ComponentTags.Add(TEXT("CausewayDistantRuins"));
        }
    }
    ensureMsgf(Chunk.Components.Num()<=RogueEnvironmentLayout::MaximumRenderedPieces,
        TEXT("Causeway chunk exceeded scenery budget: %d"),Chunk.Components.Num());
    BuildingChunk=nullptr;
}
