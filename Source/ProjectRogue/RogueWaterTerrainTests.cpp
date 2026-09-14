#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWaterTerrain.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "RogueEnemy.h"
#include "RogueSummon.h"
#include "RogueSummonNavigation.h"
#include "RogueProjectile.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueWaterTests
{
constexpr double Period=ARogueArena::ChunkSize;
int32 RiverColumn(int32 Seed,int32 Start)
{
    for(int32 X=Start;X<Start+7;++X)if(RogueWaterTerrain::HasRiver(X,Seed))return X;
    return Start;
}
int32 OpenBridgeRow(int32 Column)
{
    for(int32 Y=-12;Y<=12;++Y)
    {
        ERogueWorldSite Kind;FVector P;
        if(!URogueExpedition::DescribeSite(FIntPoint(Column,Y),Kind,P))return Y;
    }
    return 0;
}
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->StartRun();
        Mode->MaximumEnemies=0;Mode->RunDuration=100000.f;Mode->RunSeed=714;Arena->SetSanctuary(false);
        return true;
    }
    ~FWorld()
    {
        if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWaterBanksTest,"ProjectRogue.World.Water.BanksBridgesAndLongSweeps",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWaterBanksTest::RunTest(const FString& Parameters)
{
    using namespace RogueWaterTerrain;
    int32 Rivers=0;bool Positive=false,Negative=false,Stable=true,Shore=true,Bridges=true,LongSweep=true,Seams=true;
    for(int32 Seed:{714,699783456,0,1,-7,MAX_int32})for(int32 X=-18;X<=18;++X)
    {
        Stable&=HasRiver(X,Seed)==HasRiver(X+7,Seed);
        if(!HasRiver(X,Seed))continue;
        ++Rivers;Positive|=X>0;Negative|=X<0;
        const double Center=X*RogueWaterTests::Period+RiverOffset(X,Seed);
        const int32 Row=RogueWaterTests::OpenBridgeRow(X);
        const double BridgeY=Row*RogueWaterTests::Period,MidY=BridgeY+RogueWaterTests::Period*.5;
        for(float Radius:{0.f,24.f,64.f,119.f})
        {
            const FVector Wet(Center,MidY,0),Left(Center-HalfWidth-Radius-60.,MidY,0),Right(Center+HalfWidth+Radius+60.,MidY,0);
            Shore&=IsBlocked(Wet,Radius,Seed)&&!IsBlocked(Left,Radius,Seed)&&!IsBlocked(Right,Radius,Seed);
            Shore&=IsBlocked(FVector(Center-HalfWidth-Radius+.1,MidY,0),Radius,Seed)&&
                !IsBlocked(FVector(Center-HalfWidth-Radius-.1,MidY,0),Radius,Seed);
            const FVector Stopped=ResolveSegment(Left,Right,Radius,Seed);
            Shore&=!IsSegmentClear(Left,Right,Radius,Seed)&&!IsSegmentClear(Right,Left,Radius,Seed)&&
                !IsBlocked(Stopped,Radius,Seed)&&Stopped.X<=Center-HalfWidth-Radius+.001&&Stopped.X>Left.X;
            for(double Sign:{-1.,1.})
            {
                const double Y=BridgeY+Sign*(BridgeHalfWidth-Radius-.1);
                const FVector A(Left.X,Y,0),B(Right.X,Y,0);
                Bridges&=IsSegmentClear(A,B,Radius,Seed)&&ResolveSegment(A,B,Radius,Seed).Equals(B,.001);
            }
            const FVector A(Left.X,BridgeY+BridgeHalfWidth-Radius+.1,0),B(Right.X,A.Y,0);
            Bridges&=!IsSegmentClear(A,B,Radius,Seed);
            const FVector Far=Right+FVector(RogueWaterTests::Period*21.,0,0);
            LongSweep&=ResolveSegment(Left,Far,Radius,Seed).Equals(Stopped,.001)&&!IsSegmentClear(Left,Far,Radius,Seed);
        }
        // Chunk boundaries lie halfway between bridge centers; both sides are the same deep water.
        for(double Epsilon:{-.01,.01})Seams&=IsBlocked(FVector(Center,MidY+Epsilon,0),24.f,Seed);
        Bridges&=!IsSegmentClear(FVector(Center-400,BridgeY,0),FVector(Center+400,BridgeY,0),121.f,Seed);
    }
    TestTrue(TEXT("Several seeds cover positive and negative river columns"),Rivers>=20&&Positive&&Negative&&Stable);
    TestTrue(TEXT("Body radius stops movement at either shore without ending underwater"),Shore);
    TestTrue(TEXT("The whole bridge is passable only within its body-radius clearance"),Bridges);
    TestTrue(TEXT("Long sweeps and blink-length queries cannot skip the first river"),LongSweep);
    TestTrue(TEXT("Water has no collision gap at positive or negative streamed chunk seams"),Seams);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWaterSitesTest,"ProjectRogue.World.Water.StonePlatformsAndNearestLand",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWaterSitesTest::RunTest(const FString& Parameters)
{
    using namespace RogueWaterTerrain;
    // A dry site cuts a corner from a bank. Escaping its lower wet strip into an
    // already-visited left strip used to return another underwater point.
    const FVector Corner(9536,-9094.5,0);
    TestTrue(TEXT("Platform-corner regression begins in water"),IsBlocked(Corner,24.f,714));
    const FVector Escaped=NearestLand(Corner,24.f,714);
    TestTrue(TEXT("Nearest land validates the complete bank union after leaving a strip"),!IsBlocked(Escaped,24.f,714)&&!Escaped.Equals(Corner));
    const FVector InternalSeam(9535,-9094.5,0);
    TestTrue(TEXT("A shared edge between wet pieces cannot become an invisible dry channel"),IsBlocked(InternalSeam,24.f,714)&&
        IsBlocked(InternalSeam+FVector(-.01,0,0),24.f,714)&&IsBlocked(InternalSeam+FVector(.01,0,0),24.f,714));
    TestFalse(TEXT("Travel parallel to a wet partition seam remains blocked"),IsSegmentClear(InternalSeam-FVector(0,5,0),InternalSeam+FVector(0,4,0),24.f,714));
    int32 Sites=0,TrialSites=0,WetSamples=0;bool Dry=true,Reachable=true,Recovery=true;
    for(int32 Seed:{714,17})for(int32 X=-20;X<=20;++X)for(int32 Y=-8;Y<=8;++Y)
    {
        if(!HasRiver(X,Seed))continue;
        ERogueWorldSite Kind;FVector P;if(!URogueExpedition::DescribeSite(FIntPoint(X,Y),Kind,P))continue;
        ++Sites;const bool Trial=URogueExpedition::IsTrial(Kind);TrialSites+=Trial;
        P+=FVector(X*RogueWaterTests::Period,Y*RogueWaterTests::Period,0);
        const double HX=(Trial?360.:160.)-25.,HY=(Trial?360.:142.5)-25.;
        for(double DX:{-HX,0.,HX})for(double DY:{-HY,0.,HY})Dry&=!IsBlocked(P+FVector(DX,DY,0),24.f,Seed);
        Reachable&=IsSegmentClear(P+FVector(600,0,0),P,24.f,Seed);
        for(int32 DX=-400;DX<=400;DX+=40)for(int32 DY=-420;DY<=420;DY+=40)
        {
            const FVector Sample=P+FVector(DX,DY,0);if(!IsBlocked(Sample,24.f,Seed))continue;
            ++WetSamples;const FVector Land=NearestLand(Sample,24.f,Seed);
            Recovery&=!IsBlocked(Land,24.f,Seed)&&NearestLand(Land,24.f,Seed).Equals(Land,.001)&&
                FVector::Dist2D(Sample,Land)<600.;
        }
    }
    TestTrue(TEXT("Real authored site coordinates include ordinary and trial platforms"),Sites>20&&TrialSites>0&&WetSamples>100);
    TestTrue(TEXT("Stone platform interiors remain dry with a full character-radius margin"),Dry);
    TestTrue(TEXT("Every sampled stone site has a dry approach from its landward side"),Reachable);
    TestTrue(TEXT("Bank and platform recovery always returns nearby land and is idempotent"),Recovery);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWaterSteeringTest,"ProjectRogue.World.Water.SteeringUsesRealBridges",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWaterSteeringTest::RunTest(const FString& Parameters)
{
    using namespace RogueWaterTerrain;
    bool Reached=true,StayedDry=true,CrossedBridge=true;int32 Routes=0;
    for(int32 Seed:{714,699783456,-7})for(int32 StartColumn:{-16,9})
    {
        const int32 Column=RogueWaterTests::RiverColumn(Seed,StartColumn),Row=RogueWaterTests::OpenBridgeRow(Column);
        const double Center=Column*RogueWaterTests::Period+RiverOffset(Column,Seed),Y=Row*RogueWaterTests::Period+768.;
        for(double Side:{-1.,1.})
        {
            ++Routes;FVector Position(Center+Side*240.,Y,0);const FVector Goal(Center-Side*240.,Y+100.,0);
            TestFalse(TEXT("The route genuinely needs a crossing"),IsSegmentClear(Position,Goal,30.f,Seed));
            bool Crossed=false;
            for(int32 Step=0;Step<160&&FVector::Dist2D(Position,Goal)>1.;++Step)
            {
                const FVector Target=SteeringTarget(Position,Goal,30.f,Seed);
                const FVector Desired=Position+(Target-Position).GetSafeNormal2D()*FMath::Min(42.,FVector::Dist2D(Position,Target));
                const FVector Next=ResolveSegment(Position,Desired,30.f,Seed);
                StayedDry&=!IsBlocked(Next,30.f,Seed)&&IsSegmentClear(Position,Next,30.f,Seed);
                if((Position.X-Center)*(Next.X-Center)<=0.)
                {
                    Crossed=true;const double NearestBridge=FMath::RoundToDouble(Next.Y/RogueWaterTests::Period)*RogueWaterTests::Period;
                    CrossedBridge&=FMath::Abs(Next.Y-NearestBridge)<=BridgeHalfWidth-30.+.001;
                }
                Position=Next;
            }
            Reached&=FVector::Dist2D(Position,Goal)<=1.&&Crossed;
        }
    }
    TestTrue(TEXT("Navigation covers both banks and positive/negative logical terrain"),Routes==12);
    TestTrue(TEXT("Repeated steering reaches the far-bank target without oscillating"),Reached);
    TestTrue(TEXT("Every navigation step stays on a continuous dry path"),StayedDry);
    TestTrue(TEXT("Actual river crossings stay inside a bridge's body-radius margin"),CrossedBridge);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWaterRuntimeTest,"ProjectRogue.World.Water.FourCharacterDodgesStreamingAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWaterRuntimeTest::RunTest(const FString& Parameters)
{
    using namespace RogueWaterTerrain;
    RogueWaterTests::FWorld F;if(!TestTrue(TEXT("Isolated water authority world"),F.Initialize()))return false;
    const int32 Seed=F.Arena->DecorationSeed,Column=RogueWaterTests::RiverColumn(Seed,-12),Row=RogueWaterTests::OpenBridgeRow(Column);
    const double Center=Column*RogueWaterTests::Period+RiverOffset(Column,Seed),BridgeY=Row*RogueWaterTests::Period;
    const FVector Shore(Center-HalfWidth-30.,BridgeY+768.,0);
    F.Hero->SetActorLocation(Shore);F.Arena->RefreshStreaming(Shore,true);
    TestTrue(TEXT("Dodge fixture starts on clear ground next to real water"),ARogueArena::IsPositionClear(Shore,24.f,F.Hero));
    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("Hecate")),FName(TEXT("Atalanta")),FName(TEXT("StyxWolf"))})
    {
        F.Mode->Phase=ERoguePhase::Preparation;
        if(!TestTrue(FString::Printf(TEXT("%s can enter the water fixture"),*Character.ToString()),F.Mode->Progression->SelectCharacter(Character)))return false;
        F.Mode->Phase=ERoguePhase::Playing;
        F.Hero->ResetForRun();F.Hero->SetActorLocation(Shore);F.Hero->SetMoveInput(FVector2D(1,0));
        const int32 Charges=F.Hero->GetDodgeCharges();F.Hero->TryDodge();
        TestEqual(TEXT("The actual character dodge consumes one charge"),F.Hero->GetDodgeCharges(),Charges-1);
        bool Safe=ARogueArena::IsWaterPathClear(Shore,F.Hero->GetActorLocation(),24.f,F.Hero);
        for(int32 I=0;I<12;++I)
        {
            const FVector Before=F.Hero->GetActorLocation();F.Hero->Tick(.05f);
            const FVector After=F.Hero->GetActorLocation();
            Safe&=ARogueArena::IsWaterPathClear(Before,After,24.f,F.Hero)&&!IsBlocked(After,24.f,Seed)&&After.X<=Center-HalfWidth-24.+.01;
        }
        TestTrue(FString::Printf(TEXT("%s cannot walk or dodge through the river"),*Character.ToString()),Safe);
    }
    F.Mode->Phase=ERoguePhase::Preparation;F.Mode->Progression->SelectCharacter(TEXT("Hecate"));
    F.Mode->Phase=ERoguePhase::Playing;F.Hero->ResetForRun();
    const FVector BlinkStart(Center-HalfWidth-30.,BridgeY+BridgeHalfWidth-24.+170.,0);
    const FVector BlinkEnd=BlinkStart+FVector(240,-180,0);
    TestTrue(TEXT("Blink regression has dry endpoints but a water-crossing segment"),!IsBlocked(BlinkStart,24.f,Seed)&&!IsBlocked(BlinkEnd,24.f,Seed)&&!IsSegmentClear(BlinkStart,BlinkEnd,24.f,Seed));
    F.Hero->SetActorLocation(BlinkStart);F.Hero->SetMoveInput(FVector2D(.8,-.6));F.Hero->TryDodge();
    TestTrue(TEXT("Hecate's real blink cannot skip water to a dry bridge endpoint"),ARogueArena::IsWaterPathClear(BlinkStart,F.Hero->GetActorLocation(),24.f,F.Hero)&&FVector::Dist2D(BlinkStart,F.Hero->GetActorLocation())<50.);
    const FVector WaterDrop(Center,BridgeY+768.,0);
    TestTrue(TEXT("Flying-enemy loot fixture starts above deep water"),IsBlocked(WaterDrop,0.f,Seed));
    const int64 CoinId=F.Mode->SpawnObols(WaterDrop,17);F.Mode->Obols->RefreshPresentation();
    auto* Coin=F.Mode->Obols->GetActor(CoinId);
    if(!TestNotNull(TEXT("Waterborne reward presents a physical coin"),Coin))return false;
    const FVector CoinPosition=Coin->GetActorLocation();
    TestTrue(TEXT("Coin presentation moves from water to a nearby dry bank or stone platform"),!IsBlocked(CoinPosition,0.f,Seed)&&
        !CoinPosition.Equals(WaterDrop)&&FVector::Dist2D(CoinPosition,WaterDrop)<300.);
    TestTrue(TEXT("Moving the drop preserves all seventeen obols without early credit"),Coin->ObolAmount==17&&F.Mode->Obols->GetOutstandingAmount()==17&&F.Mode->RunObols==0);
    F.Mode->Obols->RefreshPresentation();
    TestTrue(TEXT("The live coin ledger adopts its dry-ground position"),F.Mode->Obols->GetLogicalPosition(CoinId).Equals(CoinPosition,.01));
    F.Hero->SetActorLocation(NearestLand(CoinPosition,24.f,Seed));
    TestTrue(TEXT("The redirected coin remains reachable from dry ground"),!IsBlocked(F.Hero->GetActorLocation(),24.f,Seed)&&Coin->TryCollect());
    TestFalse(TEXT("A water-origin coin cannot be collected twice"),Coin->TryCollect());
    TestTrue(TEXT("Actual collection transfers the unchanged reward once"),F.Mode->RunObols==17&&F.Mode->Obols->GetOutstandingAmount()==0);
    for(int32 FarStart:{-49,35})
    {
        const int32 FarColumn=RogueWaterTests::RiverColumn(Seed,FarStart);
        const double X=FarColumn*RogueWaterTests::Period+RiverOffset(FarColumn,Seed);
        const FVector LogicalFrom(X-HalfWidth-60.,768.,0),LogicalTo(X+HalfWidth+60.,768.,0);
        FVector Origin(double(F.Arena->LogicalOrigin.X)*RogueWaterTests::Period,double(F.Arena->LogicalOrigin.Y)*RogueWaterTests::Period,0);
        FVector From=LogicalFrom-Origin,To=LogicalTo-Origin;
        F.Hero->SetActorLocation(From);F.Arena->RefreshStreaming(From,true);
        const FVector Target=ARogueArena::FindGroundSteeringTarget(From,To,24.f,F.Hero)+Origin;
        TestFalse(TEXT("Loaded far terrain blocks a ground crossing"),ARogueArena::IsWaterPathClear(From,To,24.f,F.Hero));
        F.Arena->RefreshStreaming(From+FVector(20000,0,0),true);
        TestFalse(TEXT("Unloading presentation cannot remove the river collision"),ARogueArena::IsWaterPathClear(From,To,24.f,F.Hero));
        const int32 Rebases=F.Arena->RebaseCount;F.Arena->RebaseIfNeeded();
        TestTrue(TEXT("Far positive and negative travel actually rebases the arena"),F.Arena->RebaseCount>Rebases);
        Origin=FVector(double(F.Arena->LogicalOrigin.X)*RogueWaterTests::Period,double(F.Arena->LogicalOrigin.Y)*RogueWaterTests::Period,0);
        From=LogicalFrom-Origin;To=LogicalTo-Origin;F.Arena->RefreshStreaming(From,true);
        TestFalse(TEXT("Reconstructed terrain retains the same blocked logical crossing"),ARogueArena::IsWaterPathClear(From,To,24.f,F.Hero));
        TestTrue(TEXT("Bridge steering retains its logical waypoint across rebase"),(ARogueArena::FindGroundSteeringTarget(From,To,24.f,F.Hero)+Origin).Equals(Target,.01));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWaterCombatNavigationTest,"ProjectRogue.World.Water.RangedAlliesAndMinibossBridgeApproach",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWaterCombatNavigationTest::RunTest(const FString& Parameters)
{
    using namespace RogueWaterTerrain;
    RogueWaterTests::FWorld F;if(!TestTrue(TEXT("Isolated water combat world"),F.Initialize()))return false;
    const int32 Seed=F.Arena->DecorationSeed,Column=RogueWaterTests::RiverColumn(Seed,-12),Row=RogueWaterTests::OpenBridgeRow(Column);
    const double Center=Column*RogueWaterTests::Period+RiverOffset(Column,Seed),BridgeY=Row*RogueWaterTests::Period;
    const FVector ArcherStart(Center-200.,BridgeY+768.,0),TargetPosition(Center+200.,BridgeY+768.,0);
    F.Hero->SetActorLocation(ArcherStart-FVector(50,0,0));F.Arena->RefreshStreaming(ArcherStart,true);F.Mode->MaximumEnemies=10;
    TestFalse(TEXT("The archer and target really are separated by water"),ARogueHero::HasClearMeleePath(F.Hero,ArcherStart,TargetPosition,3.f));
    TestTrue(TEXT("The same shot has unobstructed ranged line of sight"),RogueSummonNavigation::ClearSegment(ArcherStart,TargetPosition,20.f,F.Hero,false));
    ARogueEnemy* Target=F.Mode->SpawnEnemy(0,&TargetPosition);
    ARogueSummon* Archer=F.World->SpawnActor<ARogueSummon>(ArcherStart,FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("Actual enemy target"),Target)||!TestNotNull(TEXT("Actual skeleton archer"),Archer))return false;
    FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::SkeletonArcher;Request.SourceId=TEXT("OssuaryArchers");
    Request.AttackRange=500.f;Request.Damage=7.f;Request.AttackInterval=1.f;Request.Duration=30.f;Archer->Activate(Request,F.Mode,0);
    const float BeforeHealth=Target->Health;
    bool Fired=false,StayedOnBank=true;
    for(int32 Step=0;Step<40&&Target->Health>=BeforeHealth;++Step)
    {
        Archer->Tick(.05f);
        StayedOnBank&=Archer->GetActorLocation().Equals(ArcherStart,.01)&&!IsBlocked(Archer->GetActorLocation(),20.f,Seed);
        TArray<ARogueProjectile*> Shots;
        for(TActorIterator<ARogueProjectile> It(F.World);It;++It)
            if(IsValid(*It)&&It->GetSpellVisualId()==FName(TEXT("OssuaryArchers")))Shots.Add(*It);
        Fired|=!Shots.IsEmpty();
        for(ARogueProjectile* Shot:Shots)if(IsValid(Shot)&&!Shot->IsActorBeingDestroyed())Shot->Tick(.05f);
    }
    TestTrue(TEXT("Archer acquisition, windup and release produce a real cross-water projectile"),Fired);
    TestTrue(TEXT("The released arrow damages the enemy on the opposite bank"),Target->Health<BeforeHealth);
    TestTrue(TEXT("The ranged ally fires without walking into or crossing water"),StayedOnBank);
    Archer->Deactivate();F.Mode->Enemies.Remove(Target);Target->Destroy();
    for(TActorIterator<ARogueProjectile> It(F.World);It;++It)It->Destroy();

    // A narrow view keeps attack telegraphs out of this approach-only fixture;
    // the normal enemy tick still performs recovery, steering and collision.
    F.Hero->Camera->SetOrthoWidth(100.f);
    const FVector BossStart(Center-240.,BridgeY+500.,0),HeroGoal(Center+300.,BridgeY+500.,0);
    F.Hero->SetActorLocation(HeroGoal);F.Arena->RefreshStreaming(BossStart,true);
    ARogueEnemy* Asterion=F.Mode->SpawnEnemy(ARogueEnemy::MinibossKind,&BossStart);
    if(!TestNotNull(TEXT("Actual Asterion on the near bank"),Asterion))return false;
    TestFalse(TEXT("The boss approach cannot go directly across the river"),ARogueArena::IsWaterPathClear(BossStart,HeroGoal,Asterion->CollisionRadius,Asterion));
    bool Dry=true,Crossed=false,BridgeClearance=true,ApproachOnly=true;
    double Travel=0.;int32 StalledSteps=0;FString RouteSamples;FVector PurePosition=BossStart;
    for(int32 Step=0;Step<650&&FVector::Dist2D(Asterion->GetActorLocation(),HeroGoal)>220.;++Step)
    {
        const FVector Before=Asterion->GetActorLocation();Asterion->Tick(.05f);const FVector After=Asterion->GetActorLocation();
        const double DistanceMoved=FVector::Dist2D(Before,After);Travel+=DistanceMoved;StalledSteps+=DistanceMoved<.01;
        if(Step%100==0)RouteSamples+=FString::Printf(TEXT(" [%d %.2f,%.2f]"),Step,After.X,After.Y);
        if(Step>=49&&FVector::Dist2D(PurePosition,HeroGoal)>220.)
        {
            const FVector PureGoal=SteeringTarget(PurePosition,HeroGoal,Asterion->CollisionRadius,Seed);
            PurePosition=ResolveSegment(PurePosition,PurePosition+(PureGoal-PurePosition).GetSafeNormal2D()*6.,Asterion->CollisionRadius,Seed);
        }
        Dry&=ARogueArena::IsWaterPathClear(Before,After,Asterion->CollisionRadius,Asterion)&&!IsBlocked(After,Asterion->CollisionRadius,Seed)&&
            ARogueArena::IsPositionClear(After,Asterion->CollisionRadius,Asterion);
        ApproachOnly&=!Asterion->HasCommittedAttack();
        if((Before.X-Center)*(After.X-Center)<=0.)
        {
            Crossed=true;
            const double NearestBridge=FMath::RoundToDouble(After.Y/RogueWaterTests::Period)*RogueWaterTests::Period;
            BridgeClearance&=FMath::Abs(After.Y-NearestBridge)<=BridgeHalfWidth-Asterion->CollisionRadius+.01;
        }
    }
    if(!Crossed||FVector::Dist2D(Asterion->GetActorLocation(),HeroGoal)>220.)
    {
        const FVector Final=Asterion->GetActorLocation();
        const FVector Waypoint=ARogueArena::FindGroundSteeringTarget(Final,HeroGoal,Asterion->CollisionRadius,Asterion);
        const FVector Desired=Final+(Waypoint-Final).GetSafeNormal2D()*6.;
        const FVector WaterResolved=ResolveSegment(Final,Desired,Asterion->CollisionRadius,Seed);
        const FVector ArenaResolved=ARogueArena::ResolveMovement(Final,Desired,Asterion->CollisionRadius,Asterion);
        AddInfo(FString::Printf(TEXT("Asterion route seed=%d column=%d bridgeY=%.2f radius=%.1f start=%s goal=%s final=%s waypoint=%s travel=%.2f stalled=%d crossed=%d recovery=%.2f phase=%d visible=%d currentClear=%d desiredClear=%d desired=%s waterResolved=%s arenaResolved=%s pureFinal=%s pureDistance=%.2f samples=%s"),
            Seed,Column,BridgeY,Asterion->CollisionRadius,*BossStart.ToCompactString(),*HeroGoal.ToCompactString(),*Final.ToCompactString(),*Waypoint.ToCompactString(),Travel,StalledSteps,Crossed,
            Asterion->GetMinibossRecoveryRemaining(),int32(F.Mode->Phase),F.Hero->IsPointInCombatView(Final,35.f),ARogueArena::IsPositionClear(Final,Asterion->CollisionRadius,Asterion),
            ARogueArena::IsPositionClear(Desired,Asterion->CollisionRadius,Asterion),*Desired.ToCompactString(),*WaterResolved.ToCompactString(),*ArenaResolved.ToCompactString(),
            *PurePosition.ToCompactString(),FVector::Dist2D(PurePosition,HeroGoal),*RouteSamples));
    }
    TestTrue(TEXT("Asterion's ordinary approach reaches the far-bank hero via a bridge"),Crossed&&FVector::Dist2D(Asterion->GetActorLocation(),HeroGoal)<=220.);
    TestTrue(TEXT("The boss's whole collision radius stays clear of water and props throughout the crossing"),Dry&&BridgeClearance);
    TestTrue(TEXT("Bridge traversal uses approach movement without a charge or teleport"),ApproachOnly);
    return true;
}
#endif
