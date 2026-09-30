#include "RogueArena.h"
#include "RogueDunesWorld.h"
#include "RogueDunesArt.h"
#include "RogueWorldProjection.h"
#include "RogueArtSpriteComponent.h"
#include "RogueEnvironmentLayout.h"

UStaticMeshComponent* ARogueArena::DunesProp(FName Name,FVector Position,float Width,float Height)
{
    const FVector Logical=Position+FVector(double(LogicalOrigin.X)*ChunkSize,double(LogicalOrigin.Y)*ChunkSize,0);
    if(Name==TEXT("DuneColumn")&&BrokenDunesColumns.Contains(FIntPoint(FMath::RoundToInt(Logical.X),FMath::RoundToInt(Logical.Y))))return nullptr;
    auto* Mesh=NewObject<URogueArtSpriteComponent>(this);Mesh->SetupAttachment(RootComponent);
    const FVector2D Size=RogueDunesArt::Configure(Mesh,Name,Width,Height);
    if(Size.IsNearlyZero()){Mesh->DestroyComponent();return nullptr;}
    const FRogueArtRegion Region=RogueDunesArt::Region(Name);
    Mesh->SetRelativeLocation(Position+URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Region.Anchor)+
        RogueWorldProjection::GroundClearanceOffset(Size.Y,Region.Anchor));
    Mesh->ComponentTags.Add(Name);Mesh->ComponentTags.Add(TEXT("EnvironmentArt"));Mesh->ComponentTags.Add(TEXT("AshenDunes"));
    AddInstanceComponent(Mesh);Mesh->RegisterComponent();Track(Mesh);
    // Registration can replace the dynamic material; reapply its common lighting inputs.
    RogueDunesArt::Configure(Mesh,Name,Width,Height);
    FScenery Scenery;Scenery.Component=Mesh;Scenery.Foot=Position;Scenery.BasePosition=Mesh->GetRelativeLocation();
    Scenery.Size=Size;Scenery.ShadowBaseSize={Size.X*.54f,FMath::Min(85.f,Size.X*.33f)};
    Scenery.Shadow=AddContactShadow(Position,Scenery.ShadowBaseSize.X,Scenery.ShadowBaseSize.Y);
    ConfigureSceneryShadow(Scenery,Region);BuildingChunk->Scenery.Add(Scenery);
    return Mesh;
}

int32 ARogueArena::BreakDunesColumnsAlongLine(const FVector& From,const FVector& To,float HalfWidth)
{
    if(bSanctuary||!IsAshenDunesMap())return 0;
    int32 Broken=0;
    for(auto& Pair:Chunks)
    {
        auto& Chunk=Pair.Value;
        for(int32 Index=Chunk.Scenery.Num()-1;Index>=0;--Index)
        {
            auto& S=Chunk.Scenery[Index];auto* Art=S.Component.Get();
            if(!Art||!Art->ComponentHasTag(TEXT("DuneColumn"))||FMath::PointDistToSegment(S.Foot,From,To)>HalfWidth+26.f)continue;
            const FVector Logical=S.Foot+FVector(double(LogicalOrigin.X)*ChunkSize,double(LogicalOrigin.Y)*ChunkSize,0);
            BrokenDunesColumns.Add(FIntPoint(FMath::RoundToInt(Logical.X),FMath::RoundToInt(Logical.Y)));
            const FVector2D Foot(S.Foot);
            Chunk.Blockers.RemoveAll([Foot](const FBlocker& B){return FVector2D::DistSquared(B.Center,Foot)<1.f;});
            for(UStaticMeshComponent* Part:{static_cast<UStaticMeshComponent*>(Art),S.Shadow.Get(),S.SecondFootShadow.Get()})
                if(IsValid(Part)){Chunk.Components.Remove(Part);RemoveInstanceComponent(Part);Part->DestroyComponent();}
            Chunk.Scenery.RemoveAt(Index);++Broken;
        }
    }
    return Broken;
}

void ARogueArena::BuildDunesChunk(FIntPoint Coordinate)
{
    if(Chunks.Contains(Coordinate))return;
    FChunk& Chunk=Chunks.Add(Coordinate);BuildingChunk=&Chunk;
    FRandomStream Random(ChunkSeed(Coordinate,DecorationSeed^0x5ad31));
    const FVector LogicalCenter(double(Coordinate.X)*ChunkSize,double(Coordinate.Y)*ChunkSize,0);
    const FVector Center(double(Coordinate.X-LogicalOrigin.X)*ChunkSize,double(Coordinate.Y-LogicalOrigin.Y)*ChunkSize,0);
    const auto Mix=[&](uint32 Value){Chunk.Signature=HashCombineFast(Chunk.Signature,Value);};
    Chunk.Signature=ChunkSeed(Coordinate,DecorationSeed^0x5ad31);
    Ground(Center+FVector(0,0,-3),{ChunkSize+2.f,ChunkSize+2.f},FLinearColor(.78f,.68f,.48f),true,1.f,TEXT("Desert"));
    // Broad sand basins are linked by a winding dry river and oblique branching
    // paths. Neither uses Shores' orthogonal paving/water collision grid.
    for(int32 Segment=0;Segment<8;++Segment)
    {
        const double X=LogicalCenter.X-672.0+Segment*192.0;
        const double Y=RogueDunesWorld::RiverY(X,DecorationSeed);
        if(FMath::Abs(Y-LogicalCenter.Y)>900.0)continue;
        auto* Bed=Ground(Center+FVector(X-LogicalCenter.X,Y-LogicalCenter.Y,-2.1),{300,470},
            FLinearColor(.47f,.39f,.27f),true,1.f,TEXT("Desert"));
        Bed->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(
            RogueDunesWorld::RiverY(X+96,DecorationSeed)-RogueDunesWorld::RiverY(X-96,DecorationSeed),192.0)),0));
        Bed->ComponentTags.Add(TEXT("DryRiverbed"));
    }
    const bool Court=(Chunk.Signature%4u)==0;
    ERogueWorldSite Kind;FVector SitePosition;
    const bool HasSite=RogueDunesWorld::DescribeSite(Coordinate,Kind,SitePosition);
    if(Court||HasSite)
    {
        Ground(Center+FVector(0,0,-1.8),{HasSite?1240.f:900.f,HasSite?1240.f:900.f},
            FLinearColor(.65f,.57f,.40f),true,1.f,TEXT("Court"))->ComponentTags.Add(TEXT("DuneCourt"));
    }
    // Authored spacing is independent of live collision. Destroyed columns
    // still reserve their original slot when a chunk is reconstructed, so
    // later candidates consume the same random sequence and keep their layout.
    TArray<FVector2D> AuthoredPositions;
    for(int32 Index=0;Index<14;++Index)
    {
        const FVector2D P(Random.FRandRange(-700.f,700.f),Random.FRandRange(-700.f,700.f));
        if(P.SizeSquared()<FMath::Square(HasSite?690.f:260.f))continue;
        // Clear, unpainted cross-chunk links preserve checked exploration paths;
        // the visible river and angled paths supply this map's different layout.
        if(FMath::Abs(P.X)<150.f||FMath::Abs(P.Y)<150.f)continue;
        if(RogueDunesWorld::IsOpenRoute(FVector2D(LogicalCenter)+P,DecorationSeed))continue;
        // A clear route connects every discovery basin to the surrounding world.
        if(HasSite&&(FMath::Abs(P.X)<220.f||FMath::Abs(P.Y)<220.f))continue;
        bool TooClose=false;
        for(const auto& Authored:AuthoredPositions)if(FVector2D::DistSquared(Authored,P)<FMath::Square(225.f)){TooClose=true;break;}
        if(TooClose)continue;
        AuthoredPositions.Add(P);
        const FVector Position=Center+FVector(P,0);
        const int32 Variant=Random.RandRange(0,6);
        const FName Name=Variant==0?TEXT("DuneStatue"):Variant==1?TEXT("DuneArch"):TEXT("DuneColumn");
        const float W=Variant==1?250.f:Variant==0?155.f:100.f;
        const float H=Variant==1?235.f:Variant==0?215.f:145.f+Random.FRandRange(0,45.f);
        if(DunesProp(Name,Position,W,H))Chunk.Blockers.Add({FVector2D(Position),Variant==1?40.f:Variant==0?38.f:26.f,true});
        Mix(GetTypeHash(Name));Mix(GetTypeHash(P));
    }
    // A recognizable landmark per courtyard, placed outside the usable center.
    if(Court&&!HasSite)DunesProp(TEXT("DuneStatue"),Center+FVector(-530,480,0),190,250);
    ensureMsgf(Chunk.Components.Num()<=RogueEnvironmentLayout::MaximumRenderedPieces,
        TEXT("Dunes chunk exceeded the scenery budget: %d"),Chunk.Components.Num());
    BuildingChunk=nullptr;
}
