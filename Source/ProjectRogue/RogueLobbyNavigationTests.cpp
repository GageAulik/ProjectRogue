#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueLobbyLayout.h"
#include "RogueLobbyProp.h"
#include "RogueLobbyTestFixture.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueLobbyNavigationTest,"ProjectRogue.Lobby.ActualCourtRoutesBoundariesAndLongMovement",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueLobbyNavigationTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated actual navigation world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    // The game instance is deliberately uninitialized: no persistent profile or
    // save subsystem is created. BeginPlay registers the real movement arena.
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    TArray<RogueLobbyTestFixture::FPlacedProp> SavedProps;FString LoadError;
    const bool Loaded=RogueLobbyTestFixture::CloneSavedProps(World,SavedProps,LoadError);
    if(!TestTrue(TEXT("Navigation includes contacts from saved authored actors: ")+LoadError,Loaded))return false;
    auto* Arena=World->SpawnActor<ARogueArena>();
    if(!TestNotNull(TEXT("Authored lobby arena"),Arena))return false;
    auto* Hero=World->SpawnActor<ARogueHero>();
    if(!TestNotNull(TEXT("Non-persistent hero for actual service focus transitions"),Hero))return false;
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    if(!TestNotNull(TEXT("Actual lobby mode for retained-focus regression"),Mode))return false;
    Mode->Hero=Hero;
    constexpr float HeroRadius=24.f;

    const auto Walk=[&](const FVector& Start,const FVector& Goal,const FString& Name)
    {
        if(!TestTrue(TEXT("Actual route starts on clear floor: ")+Name,ARogueArena::IsPositionClear(Start,HeroRadius,Arena))||
            !TestTrue(TEXT("Actual route destination is clear: ")+Name,ARogueArena::IsPositionClear(Goal,HeroRadius,Arena)))return false;
        FVector At=Start;
        for(int32 Frame=0;Frame<220&&FVector::Dist2D(At,Goal)>1.f;++Frame)
        {
            const FVector Wanted=At+(Goal-At).GetClampedToMaxSize(14.f);
            const FVector Safe=ARogueArena::ResolveMovement(At,Wanted,HeroRadius,Arena);
            if(!ARogueArena::IsPositionClear(Safe,HeroRadius,Arena))
            {AddError(TEXT("Actual movement produced an overlapping/out-of-floor route point: ")+Name);return false;}
            if(Safe.Equals(At,.01f))
            {AddError(TEXT("A clear preparation route stalls before its destination: ")+Name);return false;}
            At=Safe;
        }
        const bool Reached=FVector::Dist2D(At,Goal)<=1.f;
        TestTrue(TEXT("Actual movement reaches ")+Name,Reached);
        return Reached;
    };
    const FVector Arrival=RogueLobbyLayout::Arrival();
    TestTrue(TEXT("Arrival leaves the player on a clear constructed floor"),ARogueArena::IsPositionClear(Arrival,HeroRadius,Arena));
    // Assert the selected scene's registered proportions, without treating a
    // generated painting as a mathematically exact world-XY square.
    TestEqual(TEXT("All nine stable lobby service identities are retained"),RogueLobbyLayout::StationCount,9);
    const TCHAR* ExpectedServices[]={TEXT("DescentGate"),TEXT("Armory"),TEXT("TalentShrine"),TEXT("Memorial"),
        TEXT("Forge"),TEXT("DifficultyLight"),TEXT("BlessingAltar"),TEXT("Dealer"),TEXT("Quests")};
    for(int32 Index=0;Index<UE_ARRAY_COUNT(ExpectedServices);++Index)
        TestEqual(TEXT("Stable service ID and index"),FString(RogueLobbyLayout::Stations()[Index].Id),FString(ExpectedServices[Index]));
    TestTrue(TEXT("The native grid retains three world units per logical pixel"),
        FMath::IsNearlyEqual(RogueLobbyLayout::WorldUnitsPerNativePixel,3.f,.001f));
    TestTrue(TEXT("The selected background retains the approved 896 by 504 logical canvas"),
        RogueLobbyLayout::MasterWidth==896.f&&RogueLobbyLayout::MasterHeight==504.f);
    TestTrue(TEXT("The established gameplay zoom and aspect are unchanged"),
        FMath::IsNearlyEqual(RogueLobbyLayout::CameraWidth,1500.f,.001f)&&
        FMath::IsNearlyEqual(RogueLobbyLayout::CameraAspect,16.f/9.f,.001f));
    // Placement is authored in the editor. Validate real routes and service
    // focus below instead of preserving a superseded picture's relative order.
    const auto MosaicCorners=RogueLobbyLayout::MosaicCorners();
    TestEqual(TEXT("The painted mosaic has four traced navigable corners"),MosaicCorners.Num(),4);
    for(int32 Corner=0;Corner<MosaicCorners.Num();++Corner)
    {
        const FVector Edge=MosaicCorners[(Corner+1)%MosaicCorners.Num()]-MosaicCorners[Corner];
        TestTrue(TEXT("Each traced mosaic edge has nonzero world length"),Edge.Size2D()>1.);
        for(int32 Sample=0;Sample<=16;++Sample)
            TestTrue(TEXT("A full hero fits around the painted mosaic boundary"),
                ARogueArena::IsPositionClear(MosaicCorners[Corner]+Edge*(double(Sample)/16.),HeroRadius,Arena));
    }
    const auto Floor=RogueLobbyLayout::FloorOutline();
    TestTrue(TEXT("The registered floor has a closed polygon with nonzero edges"),Floor.Num()>=3);
    for(int32 Edge=0;Edge<Floor.Num();++Edge)
        TestTrue(TEXT("The traced floor has no duplicate adjacent points"),!Floor[Edge].Equals(Floor[(Edge+1)%Floor.Num()],.01));
    const auto WalkRoute=[&](TConstArrayView<FVector> Route,const FString& Name)
    {
        if(!TestTrue(TEXT("Shared route contains actual movement segments: ")+Name,Route.Num()>=2))return false;
        for(int32 Point=1;Point<Route.Num();++Point)
            if(!Walk(Route[Point-1],Route[Point],FString::Printf(TEXT("%s outbound segment %d"),*Name,Point)))return false;
        for(int32 Point=Route.Num()-2;Point>=0;--Point)
            if(!Walk(Route[Point+1],Route[Point],FString::Printf(TEXT("%s return segment %d"),*Name,Point)))return false;
        return true;
    };
    for(int32 Index=0;Index<RogueLobbyLayout::StationCount;++Index)
    {
        const FVector Approach=ARogueLobbyProp::ServiceApproach(Mode,Index);
        const FString Name=RogueLobbyLayout::Stations()[Index].Id;
        TestTrue(TEXT("A full hero footprint fits at ")+Name,ARogueArena::IsPositionClear(Approach,HeroRadius,Arena));
        // Existing focus retention intentionally keeps the previous service
        // while its approach remains within190 units. Each authored target must
        // escape every other focus zone, including the tour's18-unit tolerance.
        for(int32 Other=0;Other<RogueLobbyLayout::StationCount;++Other)
            if(Other!=Index)
            {
                TestTrue(FString::Printf(TEXT("Approaching %s releases the prior %s service focus"),*Name,RogueLobbyLayout::Stations()[Other].Id),
                    FVector::Dist2D(Approach,ARogueLobbyProp::ServiceApproach(Mode,Other))>
                    ARogueGameMode::SanctuaryInteractionRadius+18.f);
                Hero->SetActorLocation(Approach);Mode->SanctuaryFocus=Other;Mode->RefreshInteractionFocus();
                FRogueInteractionPrompt Prompt;
                TestTrue(FString::Printf(TEXT("The real focus policy reaches %s after %s"),*Name,RogueLobbyLayout::Stations()[Other].Id),
                    Mode->GetFocusedInteraction(Prompt)&&Prompt.TargetId==FName(RogueLobbyLayout::Stations()[Index].Id));
            }
        const auto Route=RogueLobbyLayout::ServiceRoute(Index);
        if(!TestTrue(TEXT("The sanctuary route starts at the actual arrival and ends at its live service: ")+Name,
            !Route.IsEmpty()&&Route[0].Equals(Arrival,.01f)&&Route.Last().Equals(Approach,.01f))||!WalkRoute(Route,Name))return false;

    }
    if(!WalkRoute(RogueLobbyLayout::EntranceRoute(),TEXT("the actual entrance and return"))||
        !WalkRoute(RogueLobbyLayout::MosaicCirculation(),TEXT("the flush square mosaic circulation"))||
        !WalkRoute(RogueLobbyLayout::FireApproachRoute(),TEXT("the connected bottom-center fire apron"))||
        !WalkRoute(RogueLobbyLayout::FireCirculation(),TEXT("all sides of the open fire apron")))return false;
    const auto InteriorPoint=[](const RogueLobbyLayout::FGroundFootprint& Footprint,FVector2D& Point)
    {
        const TConstArrayView<FVector2D> Polygon(Footprint.Points,Footprint.Count);
        Point=FVector2D::ZeroVector;for(const auto& P:Polygon)Point+=P;Point/=Polygon.Num();
        if(RogueLobbyLayout::ContainsPolygonPoint(Point,Polygon))return true;
        for(int32 Index=1;Index+1<Polygon.Num();++Index)
        {
            Point=(Polygon[0]+Polygon[Index]+Polygon[Index+1])/3.;
            if(RogueLobbyLayout::ContainsPolygonPoint(Point,Polygon))return true;
        }
        return false;
    };
    for(const auto& Footprint:RogueLobbyLayout::GroundFootprints())
    {
        FVector2D Interior;
        if(!TestTrue(TEXT("Traced ground polygon has a measurable interior: ")+FString(Footprint.Id),InteriorPoint(Footprint,Interior)))continue;
        TestFalse(TEXT("The actual registered ground footprint remains solid: ")+FString(Footprint.Id),
            ARogueArena::IsPositionClear(RogueLobbyLayout::ToWorld(Interior),1.f,Arena));
    }
    if(!Walk(Arrival,RogueLobbyLayout::MosaicCenter(),TEXT("the flush mosaic center"))||
        !Walk(RogueLobbyLayout::MosaicCenter(),RogueLobbyLayout::ToWorld(110,-65),TEXT("across the flush mosaic"))||
        !Walk(RogueLobbyLayout::ToWorld(110,-65),Arrival,TEXT("returning across the flush mosaic")))return false;
    const auto FireLoop=RogueLobbyLayout::FireCirculation();
    if(!Walk(RogueLobbyLayout::StationApproach(3),FireLoop[0],TEXT("connecting the real fire interaction to its circulation apron"))||
        !Walk(FireLoop.Last(),Arrival,TEXT("the fire apron returning to the central route")))return false;

    // Actual boundary requests in every direction must finish on usable floor.
    // Consult real movement/clearance APIs across the complete finite floor.
    for(int32 Degrees=0;Degrees<360;Degrees+=15)
    {
        const auto Describe=[&](const TCHAR* Check,const FVector& Position)
        {
            const FVector2D Plan=RogueLobbyLayout::ToPlan(Position);
            return FString::Printf(TEXT("%s [angle %d deg, world=(%.6f, %.6f, %.3f), plan=(%.6f, %.6f), hero radius %.3f]"),
                Check,Degrees,Position.X,Position.Y,Position.Z,Plan.X,Plan.Y,HeroRadius);
        };
        const float Angle=FMath::DegreesToRadians(float(Degrees));
        const FVector Far=RogueLobbyLayout::ToWorld(FMath::Cos(Angle)*8000.f,FMath::Sin(Angle)*8000.f);
        TestFalse(Describe(TEXT("The finite refuge rejects an outside endpoint"),Far),ARogueArena::IsPositionClear(Far,HeroRadius,Arena));
        const FVector Edge=ARogueArena::ResolveMovement(Arrival,Far,HeroRadius,Arena);
        TestTrue(Describe(TEXT("A long outward move stops on clear finite floor"),Edge),ARogueArena::IsPositionClear(Edge,HeroRadius,Arena));
        TestFalse(Describe(TEXT("A long outward move cannot reach the void"),Edge),Edge.Equals(Far,.1f));
        const FVector Continued=ARogueArena::ResolveMovement(Edge,Far,HeroRadius,Arena);
        TestTrue(Describe(TEXT("Continuing into the edge cannot push the player offstage"),Continued)+
            FString::Printf(TEXT(" [previous world=(%.6f, %.6f, %.3f)]"),Edge.X,Edge.Y,Edge.Z),
            ARogueArena::IsPositionClear(Continued,HeroRadius,Arena));
    }

    // Furniture belongs to movable actors, not baked layout polygons. Exercise
    // a real actor contact at a known clear court position after the route tour.
    auto* Contact=World->SpawnActor<ARogueLobbyProp>();
    if(!TestNotNull(TEXT("Movable furniture collision fixture"),Contact))return false;
    Contact->LayerId=TEXT("ContactFixture");Contact->bInteractionOwner=false;
    Contact->SetActorLocation(RogueLobbyLayout::MosaicCenter());
    FRogueLobbyContactPolygon Polygon;
    Polygon.Points={FVector2D(-35,-25),FVector2D(35,-25),FVector2D(35,25),FVector2D(-35,25)};
    Contact->ContactPolygons.Add(Polygon);
    const FVector Solid=Contact->GetActorLocation(),From=Solid-FVector(150,0,0),Goal=Solid+FVector(150,0,0);
    TestTrue(TEXT("Movable furniture crossing begins on clear floor"),ARogueArena::IsPositionClear(From,HeroRadius,Arena));
    TestTrue(TEXT("Movable furniture crossing ends on clear floor"),ARogueArena::IsPositionClear(Goal,HeroRadius,Arena));
    TestFalse(TEXT("Actual movement consults the independently placed actor contact"),ARogueArena::IsPositionClear(Solid,HeroRadius,Arena));
    const FVector Stopped=ARogueArena::ResolveMovement(From,Goal,HeroRadius,Arena);
    TestTrue(TEXT("Long movement toward placed furniture remains clear"),ARogueArena::IsPositionClear(Stopped,HeroRadius,Arena));
    TestTrue(TEXT("Long movement stops before the placed solid interior"),Stopped.X<Solid.X);
    TestFalse(TEXT("Long movement cannot tunnel through placed furniture"),Stopped.Equals(Goal,.1));
    const FTransform Moved(FRotator(0,37,0),Solid+FVector(210,70,0),FVector(1.2,.8,1));
    Contact->SetActorTransform(Moved);Contact->RefreshArt();
    TestTrue(TEXT("Moving the actor clears its former contact footprint"),Contact->IsContactClear(Solid,HeroRadius));
    TestFalse(TEXT("Moving the actor moves its solid contact footprint"),Contact->IsContactClear(Moved.GetLocation(),HeroRadius));
    const FVector Edge=Moved.TransformPosition(FVector(35,0,0));
    TestTrue(TEXT("Exact transformed polygon edge resolves outward to a clear point"),
        Contact->IsContactClear(Contact->ResolveContact(Edge,HeroRadius),HeroRadius));
    TestTrue(TEXT("Refreshing artwork preserves the moved contact actor transform"),Contact->GetActorTransform().Equals(Moved,.001));
    return true;
}
#endif
