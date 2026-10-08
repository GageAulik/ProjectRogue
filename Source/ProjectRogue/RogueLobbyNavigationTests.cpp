#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueLobbyLayout.h"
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
    auto* Arena=World->SpawnActor<ARogueArena>();
    if(!TestNotNull(TEXT("Authored lobby arena"),Arena))return false;
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    constexpr float HeroRadius=24.f;
    if(!TestFalse(TEXT("The real registered arena blocks a service footprint"),ARogueArena::IsPositionClear(RogueLobbyLayout::StationFoot(5),HeroRadius,Arena)))return false;

    const auto Walk=[&](const FVector& Start,const FVector& Goal,const FString& Name)
    {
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
    for(int32 Index=0;Index<RogueLobbyLayout::StationCount;++Index)
    {
        const FVector Approach=RogueLobbyLayout::StationApproach(Index);
        const FString Name=RogueLobbyLayout::Stations()[Index].Id;
        TestTrue(TEXT("A full hero footprint fits at ")+Name,ARogueArena::IsPositionClear(Approach,HeroRadius,Arena));
        if(!Walk(Arrival,Approach,Name))return false;
        if(Index>0)TestFalse(TEXT("The physical service footprint remains solid: ")+Name,
            ARogueArena::IsPositionClear(RogueLobbyLayout::StationFoot(Index),HeroRadius,Arena));
    }
    const FVector Shore=RogueLobbyLayout::StationApproach(0),Pool=RogueLobbyLayout::ToWorld(170,930);
    if(!Walk(Shore,Pool,TEXT("the inner descent water"))||!Walk(Pool,Shore,TEXT("the landing after cancellation")))return false;

    // Actual boundary requests in every direction must finish on usable floor.
    // The lower landing is deliberately included, so the test consults the real
    // movement/clearance APIs instead of duplicating the authored circle math.
    for(int32 Degrees=0;Degrees<360;Degrees+=15)
    {
        const auto Describe=[&](const TCHAR* Check,const FVector& Position)
        {
            const FVector2D Plan=RogueLobbyLayout::ToPlan(Position);
            return FString::Printf(TEXT("%s [angle %d deg, world=(%.6f, %.6f, %.3f), plan=(%.6f, %.6f), hero radius %.3f]"),
                Check,Degrees,Position.X,Position.Y,Position.Z,Plan.X,Plan.Y,HeroRadius);
        };
        const float Angle=FMath::DegreesToRadians(float(Degrees));
        const FVector Far=RogueLobbyLayout::ToWorld(FMath::Cos(Angle)*1800.f,FMath::Sin(Angle)*1800.f);
        TestFalse(Describe(TEXT("The finite refuge rejects an outside endpoint"),Far),ARogueArena::IsPositionClear(Far,HeroRadius,Arena));
        const FVector Edge=ARogueArena::ResolveMovement(Arrival,Far,HeroRadius,Arena);
        TestTrue(Describe(TEXT("A long outward move stops on clear finite floor"),Edge),ARogueArena::IsPositionClear(Edge,HeroRadius,Arena));
        TestFalse(Describe(TEXT("A long outward move cannot reach the void"),Edge),Edge.Equals(Far,.1f));
        const FVector Continued=ARogueArena::ResolveMovement(Edge,Far,HeroRadius,Arena);
        TestTrue(Describe(TEXT("Continuing into the edge cannot push the player offstage"),Continued)+
            FString::Printf(TEXT(" [previous world=(%.6f, %.6f, %.3f)]"),Edge.X,Edge.Y,Edge.Z),
            ARogueArena::IsPositionClear(Continued,HeroRadius,Arena));
    }

    // This request is long enough to expose the former 128-step cap: without
    // clamping/subdivision it can step from the front to the back of the shrine.
    const FVector Difficulty=RogueLobbyLayout::StationFoot(5);
    const FVector TowardShrine=RogueLobbyLayout::ToWorld(0,-1);
    const FVector From=Difficulty-TowardShrine*160.f,FarThrough=Difficulty+TowardShrine*10000.f;
    const FVector Stopped=ARogueArena::ResolveMovement(From,FarThrough,HeroRadius,Arena);
    TestTrue(TEXT("A very long movement request remains clear"),ARogueArena::IsPositionClear(Stopped,HeroRadius,Arena));
    TestTrue(TEXT("A very long movement request cannot tunnel through the difficulty shrine"),
        FVector::DotProduct(Stopped-Difficulty,TowardShrine)<-55.f);
    return true;
}
#endif
