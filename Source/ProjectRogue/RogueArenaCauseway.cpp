#include "RogueArena.h"
#include "RogueCausewayWorld.h"
#include "RogueEnvironmentLayout.h"

void ARogueArena::BuildCausewayChunk(FIntPoint Coordinate)
{
    if(Chunks.Contains(Coordinate))return;
    FChunk& Chunk=Chunks.Add(Coordinate);BuildingChunk=&Chunk;
    Chunk.Signature=ChunkSeed(Coordinate,DecorationSeed^0x3ca05);
    const FVector LogicalCenter(double(Coordinate.X)*ChunkSize,double(Coordinate.Y)*ChunkSize,0);
    const FVector Center=ToLocalPosition(LogicalCenter);
    using FRect=RogueCausewayWorld::FRect;
    const FRect Clip={LogicalCenter.X-ChunkSize*.5,LogicalCenter.X+ChunkSize*.5,LogicalCenter.Y-ChunkSize*.5,LogicalCenter.Y+ChunkSize*.5};
    // A sunken spectral river remains visibly below the dry marble deck. Its
    // presentation cannot turn the void into a usable route.
    Ground(Center+FVector(0,0,-140),{ChunkSize+2.f,ChunkSize+2.f},FLinearColor(.055f,.10f,.13f),true,1.f,TEXT("Water"))->ComponentTags.Add(TEXT("CausewayDepths"));
    TArray<FRect> Visible;
    for(const FRect& Floor:RogueCausewayWorld::Floors())
    {
        FRect R={FMath::Max(Floor.MinX,Clip.MinX),FMath::Min(Floor.MaxX,Clip.MaxX),FMath::Max(Floor.MinY,Clip.MinY),FMath::Min(Floor.MaxY,Clip.MaxY)};
        if(R.MaxX-R.MinX<.1||R.MaxY-R.MinY<.1)continue;
        // Render a union with no overlaid duplicate tiles: subtract rectangles
        // already drawn and all actual gaps before creating floor components.
        TArray<FRect> PiecesToAdd={R};TArray<FRect> Cuts=Visible;Cuts.Append(RogueCausewayWorld::Gaps());
        for(const FRect& Cut:Cuts)
        {
            TArray<FRect> Next;
            for(const FRect& P:PiecesToAdd)
            {
                const double X0=FMath::Max(P.MinX,Cut.MinX),X1=FMath::Min(P.MaxX,Cut.MaxX);
                const double Y0=FMath::Max(P.MinY,Cut.MinY),Y1=FMath::Min(P.MaxY,Cut.MaxY);
                if(X0>=X1||Y0>=Y1){Next.Add(P);continue;}
                if(P.MinX<X0)Next.Add({P.MinX,X0,P.MinY,P.MaxY});if(X1<P.MaxX)Next.Add({X1,P.MaxX,P.MinY,P.MaxY});
                if(P.MinY<Y0)Next.Add({X0,X1,P.MinY,Y0});if(Y1<P.MaxY)Next.Add({X0,X1,Y1,P.MaxY});
            }PiecesToAdd=MoveTemp(Next);
        }
        Visible.Append(PiecesToAdd);
    }
    for(const FRect& R:Visible)
    {
        const FVector P=ToLocalPosition(FVector((R.MinX+R.MaxX)*.5,(R.MinY+R.MaxY)*.5,-3));
        Ground(P,{R.MaxX-R.MinX,R.MaxY-R.MinY},FLinearColor(.80f,.86f,.88f),true,1.f,TEXT("Court"))->ComponentTags.Add(TEXT("CausewayDeck"));
        Chunk.Signature=HashCombineFast(Chunk.Signature,GetTypeHash(FVector2D(R.MinX,R.MinY)));
    }
    // Bronze lane seams are shallow material accents, never collision walls.
    for(double Y:{-600.,600.})
    {
        const double X0=FMath::Max(Clip.MinX,RogueCausewayWorld::Start),X1=FMath::Min(Clip.MaxX,RogueCausewayWorld::End);
        if(X1>X0&&Y>=Clip.MinY&&Y<Clip.MaxY)
            Ground(ToLocalPosition(FVector((X0+X1)*.5,Y,-2.9)),{X1-X0,7},FLinearColor(.31f,.24f,.13f))->ComponentTags.Add(TEXT("CausewayLaneSeam"));
    }
    // Measured old Greek marble and bronze art supplies low edge silhouettes;
    // keep every piece outside the three traversable lanes and discovery roots.
    const int32 First=FMath::CeilToInt(Clip.MinX/384.),Last=FMath::FloorToInt((Clip.MaxX-.01)/384.);
    for(int32 I=First;I<=Last;++I)
    {
        const double X=I*384.;if(X<RogueCausewayWorld::Start+80||X>RogueCausewayWorld::End-80)continue;
        const double W=RogueCausewayWorld::HalfWidthAt(X);
        for(double Sign:{-1.,1.})
        {
            const FVector Logical(X,Sign*(W-32.),0);
            if(Logical.Y<Clip.MinY||Logical.Y>=Clip.MaxY||!RogueCausewayWorld::IsWalkable(Logical,0))continue;
            bool NearSite=false;
            for(const auto& Site:RogueCausewayWorld::Sites())if(FVector::DistSquared2D(Logical,Site.Position)<FMath::Square(260.)){NearSite=true;break;}
            if(NearSite)continue;
            const bool Pier=I%4==0;
            auto* Mesh=Prop(Pier?TEXT("BrokenColumn"):TEXT("LowWall"),ToLocalPosition(Logical),Pier?78.f:142.f,Pier?106.f:67.f,FLinearColor(.69f,.73f,.76f));
            if(Mesh)Mesh->ComponentTags.Add(TEXT("MourningCauseway"));
        }
    }
    // Deep supporting columns belong to scenery only, not invisible blockers.
    if(Coordinate.Y==0&&FMath::Abs(LogicalCenter.X)<RogueCausewayWorld::End)
        for(double Sign:{-1.,1.})Prop(TEXT("Column"),Center+FVector(0,Sign*(RogueCausewayWorld::HalfWidthAt(LogicalCenter.X)+120),-140),86,190,FLinearColor(.25f,.33f,.39f));
    ensureMsgf(Chunk.Components.Num()<=RogueEnvironmentLayout::MaximumRenderedPieces,
        TEXT("Causeway chunk exceeded scenery budget: %d"),Chunk.Components.Num());
    BuildingChunk=nullptr;
}
