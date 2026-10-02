#if WITH_DEV_AUTOMATION_TESTS
#include "RogueCausewayArchitecture.h"
#include "Misc/AutomationTest.h"

namespace RogueCausewayArchitectureTests
{
using namespace RogueCausewayArchitecture;
bool OnEdge(FVector P,const FBoundaryEdge& E)
{
    return E.AlongX()?FMath::IsNearlyEqual(P.Y,E.A.Y,.001)&&P.X>=E.A.X&&P.X<=E.B.X:
        FMath::IsNearlyEqual(P.X,E.A.X,.001)&&P.Y>=E.A.Y&&P.Y<=E.B.Y;
}
int32 Coverage(FVector P)
{
    int32 Count=0;for(const FBoundaryEdge& E:Edges())Count+=OnEdge(P,E);return Count;
}
FRect ChunkRect(int32 X,int32 Y)
{
    const double Size=RogueCausewayWorld::ChunkSize;
    return {(X-.5)*Size,(X+.5)*Size,(Y-.5)*Size,(Y+.5)*Size};
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayArchitectureBoundaryTest,"ProjectRogue.Causeway.Architecture.ExactContinuousBothSidedBoundary",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayArchitectureBoundaryTest::RunTest(const FString& Parameters)
{
    using namespace RogueCausewayArchitecture;
    using namespace RogueCausewayArchitectureTests;
    TestTrue(TEXT("A finite bridge has an exterior outline"),Edges().Num()>4);
    for(const FBoundaryEdge& E:Edges())
    {
        TestTrue(TEXT("Every masonry run has positive length"),E.Length()>0.);
        for(double T:{.001,.25,.5,.75,.999})
        {
            const FVector P=FMath::Lerp(E.A,E.B,T);
            TestTrue(TEXT("Each wall's inner face touches real floor"),RogueCausewayWorld::IsWalkable(P-E.Outward*.1));
            TestFalse(TEXT("Each wall's outer face is over actual water"),RogueCausewayWorld::IsWalkable(P+E.Outward*.1));
            TestFalse(TEXT("Coping occupies no usable route"),RogueCausewayWorld::IsWalkable(P+E.Outward*(CopingWidth-.1)));
        }
        for(FVector P:{E.A,E.B})
        {
            int32 Joins=0;
            for(const FBoundaryEdge& Other:Edges())Joins+=Other.A.Equals(P,.001)||Other.B.Equals(P,.001);
            TestEqual(TEXT("Every boundary endpoint joins exactly one return with no hole"),Joins,2);
        }
    }
    // Independent route-facing probes include ordinary deck, court returns,
    // finite end caps, and all three faces of every broken outer coping.
    for(double Sign:{-1.,1.})
    {
        TestEqual(TEXT("Both core deck sides receive walls"),Coverage({-15360.,Sign*900.,0}),1);
        TestEqual(TEXT("Both courtyard sides receive walls"),Coverage({0.,Sign*1440.,0}),1);
        TestEqual(TEXT("Every court approach remains open"),Coverage({0.,Sign*900.,0}),0);
        TestEqual(TEXT("Courtyard width transitions receive returns"),Coverage({1024.,Sign*1200.,0}),1);
    }
    for(double End:{RogueCausewayWorld::Start,RogueCausewayWorld::End})
        TestEqual(TEXT("The finite bridge has a closed end wall"),Coverage({End,0,0}),1);
    for(const FRect& Gap:RogueCausewayWorld::Gaps())
    {
        const double Sign=Gap.MinY>0.?1.:-1.;
        TestEqual(TEXT("Each gap's remaining inner edge receives coping"),Coverage({(Gap.MinX+Gap.MaxX)*.5,Sign*760.,0}),1);
        TestEqual(TEXT("Each gap has a left return"),Coverage({Gap.MinX,Sign*830.,0}),1);
        TestEqual(TEXT("Each gap has a right return"),Coverage({Gap.MaxX,Sign*830.,0}),1);
    }
    for(const FCorner& Corner:ConvexCorners())
        TestFalse(TEXT("The convex corner filler remains outside floor"),RogueCausewayWorld::IsWalkable(Corner.Vertex+Corner.Outward*(CopingWidth*.5)));
    TestTrue(TEXT("Both camera-near sides use reduced height"),RailHeight({-1,0,0})==NearRailHeight&&RailHeight({0,1,0})==NearRailHeight);
    TestEqual(TEXT("The permanent foreground rail and its cap stop at thirty units"),NearRailHeight+12.,30.);
    TestTrue(TEXT("Foreground posts cannot rise above the cutaway coping"),PostHeight({-1,0,0})==NearRailHeight&&PostHeight({0,1,0})==NearRailHeight);
    TestTrue(TEXT("Both distant sides retain raised wall height"),RailHeight({1,0,0})==FarRailHeight&&RailHeight({0,-1,0})==FarRailHeight);
    TestTrue(TEXT("Distant posts retain their architectural crown"),PostHeight({1,0,0})==FarRailHeight+14.&&PostHeight({0,-1,0})==FarRailHeight+14.);
    TestTrue(TEXT("Water is visibly below the slab and arch supports"),WaterHeight<DeckBottom-400.&&PierBottom<WaterHeight);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayArchitectureSeamTest,"ProjectRogue.Causeway.Architecture.StreamingJoinsNeitherDuplicateNorBreakWalls",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayArchitectureSeamTest::RunTest(const FString& Parameters)
{
    using namespace RogueCausewayArchitecture;
    using namespace RogueCausewayArchitectureTests;
    for(const FBoundaryEdge& Whole:Edges())
    {
        TArray<FBoundaryEdge> Pieces;double Length=0.;
        for(int32 X=-17;X<=17;++X)for(int32 Y=-2;Y<=2;++Y)
        {
            FBoundaryEdge Part;if(!ClipEdge(Whole,ChunkRect(X,Y),Part))continue;
            Pieces.Add(Part);Length+=Part.Length();
            TestTrue(TEXT("Clipping never invents a transverse wall"),Part.Outward.Equals(Whole.Outward)&&OnEdge(Part.A,Whole)&&OnEdge(Part.B,Whole));
        }
        TestTrue(TEXT("Streamed lengths cover every global boundary exactly once"),FMath::IsNearlyEqual(Length,Whole.Length(),.001));
        Pieces.Sort([&](const FBoundaryEdge& A,const FBoundaryEdge& B){return Whole.AlongX()?A.A.X<B.A.X:A.A.Y<B.A.Y;});
        if(Pieces.IsEmpty()){AddError(TEXT("A complete logical wall disappeared during streaming"));continue;}
        TestTrue(TEXT("Streaming preserves a wall's first endpoint"),Pieces[0].A.Equals(Whole.A,.001));
        TestTrue(TEXT("Streaming preserves a wall's last endpoint"),Pieces.Last().B.Equals(Whole.B,.001));
        for(int32 I=1;I<Pieces.Num();++I)
            TestTrue(TEXT("Adjacent chunks meet at exactly the same stone boundary"),Pieces[I-1].B.Equals(Pieces[I].A,.001));
    }
    for(const FCorner& Corner:ConvexCorners())
    {
        int32 Owners=0;const FVector P=Corner.Vertex+Corner.Outward*(CopingWidth*.5);
        for(int32 X=-17;X<=17;++X)for(int32 Y=-2;Y<=2;++Y)Owners+=OwnsPoint(ChunkRect(X,Y),P);
        TestEqual(TEXT("Every corner stone belongs to exactly one streamed chunk"),Owners,1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayArchitectureFloorTest,"ProjectRogue.Causeway.Architecture.SlabsMatchPlayableFloorAndLeaveObjectiveRoutesOpen",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayArchitectureFloorTest::RunTest(const FString& Parameters)
{
    using namespace RogueCausewayArchitecture;
    using namespace RogueCausewayArchitectureTests;
    for(int32 X=-16;X<=16;++X)for(int32 Y=-1;Y<=1;++Y)
    {
        const FRect Clip=ChunkRect(X,Y);const TArray<FRect> Pieces=FloorPieces(Clip);
        TestTrue(TEXT("Floor decomposition leaves room for the four instanced architecture groups"),Pieces.Num()+8<=47);
        for(int32 I=0;I<Pieces.Num();++I)
        {
            const FRect& R=Pieces[I];
            TestTrue(TEXT("Each slab is on the actual finite floor"),RogueCausewayWorld::IsWalkable({(R.MinX+R.MaxX)*.5,(R.MinY+R.MaxY)*.5,0}));
            for(int32 J=I+1;J<Pieces.Num();++J)
                TestFalse(TEXT("Slabs have no overlaid duplicate floor"),FMath::Min(R.MaxX,Pieces[J].MaxX)>FMath::Max(R.MinX,Pieces[J].MinX)&&
                    FMath::Min(R.MaxY,Pieces[J].MaxY)>FMath::Max(R.MinY,Pieces[J].MinY));
        }
        for(double PX=Clip.MinX+37.5;PX<Clip.MaxX;PX+=113.)for(double PY=Clip.MinY+21.5;PY<Clip.MaxY;PY+=107.)
        {
            const FVector P(PX,PY,0);int32 Count=0;for(const FRect& R:Pieces)Count+=R.Contains(P);
            TestEqual(TEXT("Rendered slabs match all sampled playable and void regions"),Count,RogueCausewayWorld::IsWalkable(P)?1:0);
        }
    }
    for(double Y:{-500.,0.,500.})
        TestTrue(TEXT("All three movement lanes still connect both ends"),RogueCausewayWorld::IsSegmentClear({RogueCausewayWorld::Start+60,Y,0},{RogueCausewayWorld::End-60,Y,0},48));
    for(const auto& Site:RogueCausewayWorld::Sites())
    {
        TArray<FVector> Route;RogueCausewayWorld::Route(FVector::ZeroVector,Site.Position,Route,48);
        for(int32 I=1;I<Route.Num();++I)
            TestTrue(TEXT("Every discovery remains accessible through the original opening"),RogueCausewayWorld::IsSegmentClear(Route[I-1],Route[I],48));
    }
    return true;
}
#endif
