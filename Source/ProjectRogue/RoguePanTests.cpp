#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerEvolution.h"
#include "RogueWorldProjection.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueSpriteComponent.h"
#include "RogueRunReport.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePanTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        UGameInstance* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=NewObject<URogueProgression>(GI);Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();Mode->LootChance=0;
        Arena->SetSanctuary(true);Reset();
    }
    ~FWorld() {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset(FName Character=TEXT("FallenHoplite"))
    {
        for(ARogueEnemy* E:Mode->Enemies) if(IsValid(E)&&!E->IsActorBeingDestroyed()) E->Destroy();Mode->Enemies.Reset();
        for(TActorIterator<ARogueProjectile> It(World);It;++It) if(!It->IsActorBeingDestroyed()) It->Destroy();
        Mode->Phase=ERoguePhase::Preparation;Mode->Progression->SelectCharacter(Character);
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->bVictoryPending=false;Mode->Boss=nullptr;Mode->Level=1;Mode->Kills=0;Mode->Divinity->Reset();Mode->Summons->Reset();Mode->Summons->SetBaseCapacity(8);
        Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Health=100;Hero->SetActorLocation(FVector::ZeroVector);Hero->SetMoveInput(FVector2D::ZeroVector);
        Hero->SetManualAim(true,FVector(100,0,0));Mode->Phase=ERoguePhase::Playing;Mode->RunReport->BeginRun(Mode);
    }
    void Power(FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {const int32 Index=URogueDivinity::FindPower(Id);if(Index!=INDEX_NONE){Mode->BoonRanks[Index]=Rank;Mode->BoonRarities[Index]=Rarity;}}
    ARogueEnemy* Enemy(FVector P,float HP=1000)
    {auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Initialize(0,1);E->Health=E->MaxHealth=HP;E->SetActorTickEnabled(false);Mode->Enemies.Add(E);return E;}
    double Damage(FName Id) const
    {const auto* Row=Mode->RunReport->GetSummary().Damage.FindByPredicate([Id](const FRogueDamageEntry& D){return D.SourceId==Id;});return Row?Row->Damage:0.;}
    void TickArmies(float Dt)
    {
        Mode->Divinity->Tick(Dt);Mode->Summons->TickComponent(Dt,LEVELTICK_All,nullptr);
        for(ARogueSummon* Ally:Mode->Summons->GetPool()) if(IsValid(Ally)) {Ally->Tick(Dt);Ally->Sprite->AdvanceAnimation(Dt);}
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePanPrimaryRangeTest,"ProjectRogue.Pan.PrimaryRangeGeometryFlightAndCadence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePanPrimaryRangeTest::RunTest(const FString& Parameters)
{
    FRogueStats Base;
    const auto Sword=ARogueHero::GetMeleeProfile(Base,1,ERogueWeapon::Sword);
    TestEqual(TEXT("Wolf baseline reach is 180"),Sword.Reach,180.f);TestEqual(TEXT("Wolf baseline arc is 130 degrees"),Sword.HalfAngleDegrees*2.f,130.f);
    for(ERogueWeapon Weapon:{ERogueWeapon::Spear,ERogueWeapon::Sword,ERogueWeapon::Bow,ERogueWeapon::Staff})
    {
        FRogueStats Extended=Base;Extended.PrimaryAttackRangeMultiplier=1.6f;Extended.ProjectileCount=3;
        const auto Profile=ARogueHero::ApplyWeaponProfile(Extended,Weapon),Ordinary=ARogueHero::ApplyWeaponProfile(Base,Weapon);
        const bool Melee=Weapon==ERogueWeapon::Spear||Weapon==ERogueWeapon::Sword;
        TestTrue(TEXT("Range and ranged count cannot accelerate melee cadence"),FMath::IsNearlyEqual(Profile.AttackInterval,Ordinary.AttackInterval));
        TestEqual(TEXT("Primary range never modifies chain search range"),Profile.ChainRange,Base.ChainRange);
        if(Melee)
        {const auto Shape=ARogueHero::GetMeleeProfile(Profile,1,Weapon);TestTrue(TEXT("Melee geometry matches three Common Titan's Reach ranks"),FMath::IsNearlyEqual(Shape.Reach,288.f));}
    }
    RoguePanTests::FWorld W;TestFalse(TEXT("Native range fixture has no persistent player profile"),W.Mode->Progression->IsPersistentProfile());
    W.Power(TEXT("TitansReach"),3);FRogueStats Titan=Base;W.Mode->Divinity->ApplyStats(Titan);
    TestTrue(TEXT("Three ordinary Titan ranks add sixty percent once"),FMath::IsNearlyEqual(Titan.PrimaryAttackRangeMultiplier,1.6f));
    W.Power(TEXT("TitansReach"),3,ERogueRarity::Legendary);Titan=Base;Titan.PrimaryAttackRangeMultiplier=1.4f;W.Mode->Divinity->ApplyStats(Titan);
    TestTrue(TEXT("Gear range and quality-scaled Titan share one additive pool"),FMath::IsNearlyEqual(Titan.PrimaryAttackRangeMultiplier,1.4f+.60f*2.1f,.001f));
    W.Reset();W.Hero->Stats.PrimaryAttackRangeMultiplier=2;W.Hero->Stats.CritChance=0;auto* Far=W.Enemy(FVector(340,0,0));W.Mode->Enemies.Add(Far);
    for(int32 I=0;I<50&&W.Hero->GetReleasedMeleeStrikeCount()==0;++I) W.Hero->Tick(.016f);
    TestTrue(TEXT("A real spear strike reaches a target beyond the former cap"),Far->Health<1000);
    TestEqual(TEXT("Duplicate registry entries still produce one strike hit"),W.Hero->GetLastMeleeHitCount(),1);
    for(float Zoom:{760.f,1600.f})
    {
        W.Reset(TEXT("Hecate"));W.Hero->Camera->SetOrthoWidth(Zoom);W.Hero->Stats.PrimaryAttackRangeMultiplier=1.5f;
        ARogueProjectile* Fired=nullptr;
        for(int32 Step=0;Step<90&&!Fired;++Step)
        {
            W.Hero->Tick(.016f);
            for(TActorIterator<ARogueProjectile> It(W.World);It;++It) if(!It->IsActorBeingDestroyed()&&It->IsPrimaryProjectile()) {Fired=*It;break;}
        }
        if(TestNotNull(TEXT("Manual staff aim releases a real primary projectile"),Fired))
        {
            TestEqual(TEXT("Actual primary travel remains 1350 at both camera widths"),Fired->GetMaximumTravelDistance(),1350.f);
            TestTrue(TEXT("Range also increases real staff splash coverage once"),FMath::IsNearlyEqual(Fired->GetSplashRadius(),100.f*FMath::Sqrt(1.5f),.001f));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePanFieldsTest,"ProjectRogue.Pan.FixedAuraVinesIndependentStonesAndLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePanFieldsTest::RunTest(const FString& Parameters)
{
    RoguePanTests::FWorld W;auto* D=W.Mode->Divinity.Get();W.Power(TEXT("BirdSwarm"));
    auto* Near=W.Enemy(FVector(140,0,0));auto* Outside=W.Enemy(FVector(240,0,0));W.Mode->Enemies.Add(Near);
    D->Tick(.4f);TestEqual(TEXT("Birds cannot damage on every rendering frame"),Near->Health,1000.f);
    W.Mode->Phase=ERoguePhase::Paused;D->Tick(10);TestEqual(TEXT("Pause preserves the aura tick remainder"),D->GetPanSnapshot().BirdPulseCount,0);
    W.Mode->Phase=ERoguePhase::Playing;D->Tick(.6f);
    TestEqual(TEXT("One fixed second deals one bird hit despite duplicate enemy entries"),Near->Health,990.4f);
    TestEqual(TEXT("Enemies outside the aura remain untouched"),Outside->Health,1000.f);
    TestEqual(TEXT("Bird damage retains its own source"),W.Damage(TEXT("Power.BirdSwarm")),9.6);
    float Prior=D->GetBirdSwarmRadius();for(int32 Rank=2;Rank<=3;++Rank){W.Power(TEXT("BirdSwarm"),Rank);TestTrue(TEXT("Every aura rank strictly enlarges radius"),D->GetBirdSwarmRadius()>Prior);Prior=D->GetBirdSwarmRadius();}
    W.Power(TEXT("WildGrowth"));W.Power(TEXT("WildConcord"));TestTrue(TEXT("Nature supports enlarge the same live radius without primary-range inheritance"),D->GetBirdSwarmRadius()>Prior);
    const float PanRadius=D->GetBirdSwarmRadius();W.Hero->Stats.PrimaryAttackRangeMultiplier=5;TestEqual(TEXT("Primary range does not inflate the bird aura"),D->GetBirdSwarmRadius(),PanRadius);

    W.Reset();W.Power(TEXT("Thornlash"));Near=W.Enemy(FVector(180,0,0));Outside=W.Enemy(FVector(-100,0,0));
    D->Tick(.1f);const float Initial=Near->Health;D->Tick(.15f);D->Tick(.15f);D->Tick(.16f);
    TestTrue(TEXT("Outward vine growth reaches the forward target"),Near->Health<1000&&Initial>=Near->Health);
    TestEqual(TEXT("All three overlapping vine lanes hit one target at most once"),Near->Health,955.f);
    TestEqual(TEXT("Independent vines also target behind manual aim"),Outside->Health,955.f);
    TestEqual(TEXT("Vine damage has its own report source"),W.Damage(TEXT("Power.Thornlash")),90.0);
    TestEqual(TEXT("Completed vines release their bounded hit registry"),D->GetPanSnapshot().ActiveVineCasts,0);
    const float OrdinaryVineReach=D->GetThornlashReach();W.Power(TEXT("Thornlash"),3,ERogueRarity::Rare);
    TestTrue(TEXT("Vine ranks add real lanes and quality extends actual reach"),D->GetThornlashRayCount()==5&&D->GetThornlashReach()>OrdinaryVineReach);
    W.Reset();W.Power(TEXT("Thornlash"));W.Hero->SetActorLocation(FVector(450,0,0));W.Hero->SetManualAim(true,FVector(700,0,0));
    Outside=W.Enemy(FVector(650,0,0));D->Tick(.3f);
    TestEqual(TEXT("Vines cannot cross the actual sanctuary terrain boundary"),Outside->Health,1000.f);
    W.Reset();W.Power(TEXT("Thornlash"));Near=W.Enemy(FVector(180,0,0));
    auto* Boss=W.Enemy(FVector(190,5,0));Boss->Initialize(5,1);Boss->Health=Boss->MaxHealth=1000;
    auto* Elite=W.Enemy(FVector(180,-5,0));Elite->Initialize(4,1);Elite->Health=Elite->MaxHealth=1000;
    D->Tick(.3f);
    TestTrue(TEXT("Thornlash gives ordinary foes its full two-second slow"),FMath::IsNearlyEqual(Near->GetSlowFraction(),.30f)&&FMath::IsNearlyEqual(Near->GetSlowRemaining(),2.f));
    TestTrue(TEXT("Warden resists vine control strength and duration"),FMath::IsNearlyEqual(Boss->GetSlowFraction(),.105f)&&FMath::IsNearlyEqual(Boss->GetSlowRemaining(),.6f));
    TestTrue(TEXT("Elites retain partial vine control resistance"),FMath::IsNearlyEqual(Elite->GetSlowFraction(),.18f)&&FMath::IsNearlyEqual(Elite->GetSlowRemaining(),1.2f));

    W.Reset();W.Power(TEXT("StoneWard"));D->Tick(0.f);auto State=D->GetPanSnapshot();
    TestEqual(TEXT("Rank one begins with two independently ready boulders"),State.Stones.Num(),2);
    TestEqual(TEXT("Baseline Ward speed is 112.5 degrees per second"),D->GetStoneWardOrbitSpeed(),112.5f);
    if(State.Stones.Num()!=2)return false;
    const auto InitialStones=State.Stones;D->Tick(.1f);State=D->GetPanSnapshot();
    for(int32 I=0;I<State.Stones.Num();++I)
    {
        const FVector2D Before=RogueWorldProjection::ScreenDirection(InitialStones[I].Position-W.Hero->GetActorLocation());
        const FVector2D After=RogueWorldProjection::ScreenDirection(State.Stones[I].Position-W.Hero->GetActorLocation());
        TestTrue(TEXT("Both live stones orbit clockwise on screen"),Before.X*After.Y-Before.Y*After.X>0.f);
        const FVector Expected=InitialStones[I].Position.RotateAngleAxis(11.25f,FVector::UpVector);
        TestTrue(TEXT("Actual orbit advances at the stated speed"),State.Stones[I].Position.Equals(Expected,.01f));
    }
    Near=W.Enemy(State.Stones[0].Position);D->Tick(.01f);State=D->GetPanSnapshot();
    TestTrue(TEXT("Both rocks stay intact and record physical overlap after impact"),State.Stones[0].bReady&&State.Stones[1].bReady&&State.StoneImpactCount==1&&State.Stones[0].ActiveContacts==1);
    const float AfterImpact=Near->Health;D->Tick(.1f);TestEqual(TEXT("A lingering overlap cannot deal frame-rate-dependent damage"),Near->Health,AfterImpact);
    auto* SecondTarget=W.Enemy(D->GetPanSnapshot().Stones[0].Position);D->Tick(0.f);
    TestTrue(TEXT("Contact with one enemy never prevents another enemy's hit"),SecondTarget->Health<1000);
    W.Mode->Phase=ERoguePhase::ChoosingBoon;const FVector PausedPosition=D->GetPanSnapshot().Stones[0].Position;D->Tick(9);
    TestTrue(TEXT("Choices freeze orbital motion and contacts"),D->GetPanSnapshot().Stones[0].Position.Equals(PausedPosition)&&D->GetPanSnapshot().Stones[0].ActiveContacts==2);
    W.Mode->Phase=ERoguePhase::Playing;Near->SetActorLocation(FVector(500,500,0));SecondTarget->SetActorLocation(FVector(500,500,0));D->Tick(0.f);
    TestEqual(TEXT("Leaving contact clears eligibility immediately, with no clock"),D->GetPanSnapshot().Stones[0].ActiveContacts,0);
    Near->SetActorLocation(D->GetPanSnapshot().Stones[0].Position);D->Tick(0.f);
    TestEqual(TEXT("Immediate new contact strikes again without waiting"),Near->Health,AfterImpact-28.125f);
    TestTrue(TEXT("Stone damage is independently attributed"),W.Damage(TEXT("Power.StoneWard"))>0);
    const float OrdinaryOrbit=D->GetPanSnapshot().StoneOrbitRadius;
    W.Power(TEXT("StoneWard"),2);D->Tick(0);TestEqual(TEXT("Rank two earns four rocks"),D->GetStoneWardCount(),4);
    W.Power(TEXT("StoneWard"),3,ERogueRarity::Rare);D->Tick(0);
    TestTrue(TEXT("Rank three earns six rocks and enlarges their orbit"),D->GetStoneWardCount()==6&&D->GetPanSnapshot().StoneOrbitRadius>OrdinaryOrbit);
    W.Power(TEXT("WildConcord"));D->Tick(0);TestEqual(TEXT("Wild Concord adds a seventh earned rock"),D->GetStoneWardCount(),7);
    const float RankedSpeed=D->GetStoneWardOrbitSpeed();W.Power(TEXT("LivingStone"));FRogueStats Living;D->ApplyStats(Living);
    TestTrue(TEXT("Living Stone adds twenty percent orbit speed and preserves maximum health"),FMath::IsNearlyEqual(D->GetStoneWardOrbitSpeed(),RankedSpeed*1.2f)&&Living.MaxHealth==FRogueStats().MaxHealth+8.f);
    const auto BeforeShift=D->GetPanSnapshot();const FVector Shift(32768,-32768,0);
    W.Hero->ApplyWorldOffset(Shift,false);D->ApplyWorldOffset(Shift);
    TestTrue(TEXT("Orbit positions rebase with the hero"),D->GetPanSnapshot().Stones[0].Position.Equals(BeforeShift.Stones[0].Position+Shift,.01));
    D->Reset();TestTrue(TEXT("Reset clears all persistent spell state"),D->GetPanSnapshot().Stones.IsEmpty()&&D->GetPanSnapshot().ActiveVineCasts==0&&D->GetPanSnapshot().StoneImpactCount==0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePanContactTest,"ProjectRogue.Pan.WardContactsSweepsAndFrameRate",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePanContactTest::RunTest(const FString& Parameters)
{
    RoguePanTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    auto Run=[&](float Step)
    {
        W.Reset();W.Power(TEXT("StoneWard"));auto* E=W.Enemy(FVector(110,0,0).RotateAngleAxis(70,FVector::UpVector));
        for(int32 I=0;I<FMath::RoundToInt(6.4f/Step);++I)D->Tick(Step);
        return 1000.f-E->Health;
    };
    const float Fine=Run(.01f),Coarse=Run(1.6f);
    TestEqual(TEXT("Two complete revolutions produce four physical contacts from two stones"),Fine,112.5f);
    TestEqual(TEXT("Swept arcs preserve every contact over a long update"),Coarse,Fine);
    W.Reset();W.Power(TEXT("StoneWard"));auto* Huge=W.Enemy(FVector::ZeroVector);Huge->CollisionRadius=300.f;
    D->Tick(0.f);D->Tick(6.4f);
    TestEqual(TEXT("Two rocks each hit a continuously overlapping target once, however long the frame"),Huge->Health,943.75f);
    W.Reset();W.Power(TEXT("StoneWard"));D->Tick(0.f);
    auto* Moving=W.Enemy(D->GetPanSnapshot().Stones[0].Position+FVector(27,0,0));Moving->CollisionRadius=8.f;D->Tick(0.f);
    TestEqual(TEXT("Co-moving fixture begins with one genuine contact"),Moving->Health,971.875f);
    for(int32 Step=1;Step<=24;++Step)
    {
        const FVector HeroPosition(Step*5.f,0,0);W.Hero->SetActorLocation(HeroPosition);
        Moving->SetActorLocation(HeroPosition+FVector(110,0,0).RotateAngleAxis(Step*112.5f/120.f,FVector::UpVector)+FVector(27,0,0));
        D->Tick(1.f/120.f);
    }
    TestEqual(TEXT("A rock and enemy moving together cannot invent a new hit every update"),Moving->Health,971.875f);
    const FVector Rebase(80,0,0);W.Hero->ApplyWorldOffset(Rebase,false);Moving->ApplyWorldOffset(Rebase,false);D->ApplyWorldOffset(Rebase);D->Tick(0.f);
    TestEqual(TEXT("World rebasing preserves relative target history and continuous contact"),Moving->Health,971.875f);
    D->Reset();W.Hero->SetActorLocation(FVector::ZeroVector);Moving->SetActorLocation(FVector(137,0,0));D->Tick(0.f);
    TestEqual(TEXT("Reset clears old contact history before the next run's first hit"),Moving->Health,943.75f);
    W.Reset();W.Power(TEXT("StoneWard"));D->Tick(0.f);
    const FVector Rock=D->GetPanSnapshot().Stones[0].Position;
    auto* Crossing=W.Enemy(Rock+FVector(0,-100,0));Crossing->CollisionRadius=8.f;D->Tick(0.f);
    Crossing->SetActorLocation(Rock+FVector(0,100,0));D->Tick(0.f);
    TestEqual(TEXT("A moving enemy crossing a stationary rock is hit even when both sampled endpoints are outside"),Crossing->Health,971.875f);
    D->Tick(0.f);TestEqual(TEXT("An already-finished crossing cannot repeat without new movement"),Crossing->Health,971.875f);
    Crossing->SetActorLocation(Rock+FVector(0,-100,0));D->Tick(0.f);
    TestEqual(TEXT("A real second crossing can immediately hit again without a cooldown"),Crossing->Health,943.75f);
    W.Reset();W.Power(TEXT("StoneWard"));auto* Relocated=W.Enemy(FVector(-1500,0,0));D->Tick(0.f);
    TestTrue(TEXT("A real pursuit relocation preserves the same living enemy actor"),Relocated->RelocateForPursuit(FVector(1500,0,0)));
    D->Tick(0.f);
    TestEqual(TEXT("Off-screen pursuit relocation cannot sweep phantom contact through the player's stones"),Relocated->Health,1000.f);
    TestEqual(TEXT("Pursuit discontinuity adds no Ward hit events"),D->GetPanSnapshot().StoneImpactCount,0);
    W.Reset();W.Power(TEXT("StoneWard"));D->Tick(0.f);TArray<ARogueEnemy*> Crowd;
    for(int32 I=0;I<400;++I)Crowd.Add(W.Enemy(D->GetPanSnapshot().Stones[0].Position));
    W.Mode->Enemies.Add(Crowd[0]);D->Tick(0.f);
    TestEqual(TEXT("Ward has no global, per-rock, or per-frame target budget"),D->GetPanSnapshot().StoneImpactCount,400);
    for(auto* Enemy:Crowd)TestEqual(TEXT("Each distinct touching enemy receives one physical contact hit"),Enemy->Health,971.875f);
    D->Tick(0.f);TestEqual(TEXT("Duplicate registry entries and lingering overlap add no extra hits"),D->GetPanSnapshot().StoneImpactCount,400);
    W.Reset();W.Power(TEXT("StoneWard"));W.Hero->SetActorLocation(FVector(500,0,0));
    auto* Blocked=W.Enemy(FVector(610,0,0));D->Tick(0.f);
    TestEqual(TEXT("Orbit contact cannot damage through the sanctuary wall"),Blocked->Health,1000.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueThornLinksTest,"ProjectRogue.Pan.ThornTargetsBranchesMovingEndpointsAndDepth",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueThornLinksTest::RunTest(const FString& Parameters)
{
    RoguePanTests::FWorld W;auto* D=W.Mode->Divinity.Get();W.Power(TEXT("Thornlash"));
    W.Power(RoguePowerEvolution::MakeId(TEXT("Thornlash"),TEXT("Branching")));
    TArray<ARogueEnemy*> Primaries,Branches;
    for(int32 I=0;I<3;++I)
    {
        const float Angle=I*120.f;
        Primaries.Add(W.Enemy(FVector(180,0,0).RotateAngleAxis(Angle,FVector::UpVector)));
        for(float Side:{-65.f,65.f})Branches.Add(W.Enemy(FVector(235,Side,0).RotateAngleAxis(Angle,FVector::UpVector)));
    }
    for(ARogueEnemy* Enemy:W.Mode->Enemies)Enemy->CollisionRadius=8.f;
    W.Hero->SetManualAim(true,FVector(-700,-700,0));D->Tick(.25f);
    auto State=D->GetPanSnapshot();int32 PrimaryCount=0,BranchCount=0;
    for(const auto& Vine:State.Vines){PrimaryCount+=!Vine.bBranch;BranchCount+=Vine.bBranch;}
    TestEqual(TEXT("Manual aim does not constrain independent primary targeting"),PrimaryCount,3);
    TestEqual(TEXT("Every primary arrival creates its own two branches"),BranchCount,6);
    for(auto* Enemy:Primaries)TestEqual(TEXT("Each reserved primary receives full damage"),Enemy->Health,955.f);
    for(auto* Enemy:Branches)TestEqual(TEXT("New branches do not deal instant damage before their visible growth"),Enemy->Health,1000.f);
    Primaries[0]->AddActorWorldOffset(FVector(4,3,0));Branches[0]->AddActorWorldOffset(FVector(2,-2,0));W.Hero->AddActorWorldOffset(FVector(-4,3,0));
    D->Tick(.18f);State=D->GetPanSnapshot();
    for(auto* Enemy:Branches)TestEqual(TEXT("Each separate branch deals forty percent damage on arrival"),Enemy->Health,982.f);
    for(auto* Enemy:Primaries)TestEqual(TEXT("A branch cannot replace or repeat a primary hit"),Enemy->Health,955.f);
    bool HasTrackedBranch=false;
    for(const auto& Vine:State.Vines)
    {
        if(!Vine.bBranch)TestTrue(TEXT("Primary roots follow the moving player"),Vine.Start.Equals(W.Hero->GetActorLocation(),.01f));
        if(Vine.bBranch&&Vine.Target.Equals(Branches[0]->GetActorLocation(),.01f))
        {HasTrackedBranch=true;TestTrue(TEXT("Branch starts at its moving primary target and ends at its own moving target"),Vine.Start.Equals(Primaries[0]->GetActorLocation(),.01f)&&Vine.End.Equals(Branches[0]->GetActorLocation(),.01f));}
    }
    TestTrue(TEXT("Tracked branch remains present during its visible lifetime"),HasTrackedBranch);
    auto* Effects=ARogueVFXSystem::Get(W.Mode);Effects->Tick(0.f);
    int32 ConnectedVisuals=0;for(const auto& Visual:Effects->GetActiveSprites())ConnectedVisuals+=Visual.VisualId==TEXT("Thornlash")?1:0;
    TestEqual(TEXT("All three primaries and six branches have actual rendered endpoint geometry"),ConnectedVisuals,9);
    const auto BeforePause=D->GetPanSnapshot();W.Mode->Phase=ERoguePhase::Paused;D->Tick(8);Effects->Tick(8);
    TestEqual(TEXT("Pause preserves all primary and branch lifetimes"),D->GetPanSnapshot().Vines.Num(),BeforePause.Vines.Num());
    W.Mode->Phase=ERoguePhase::Playing;
    const FVector Shift(32768,-32768,0);W.Hero->ApplyWorldOffset(Shift,false);
    for(ARogueEnemy* Enemy:W.Mode->Enemies)Enemy->ApplyWorldOffset(Shift,false);D->ApplyWorldOffset(Shift);Effects->ApplyWorldOffset(Shift,false);
    TestTrue(TEXT("Vine gameplay endpoints rebase with both actors"),D->GetPanSnapshot().Vines[0].Start.Equals(BeforePause.Vines[0].Start+Shift,.01f));
    Effects->Tick(0.f);
    for(const auto& Visual:Effects->GetActiveSprites())if(Visual.VisualId==TEXT("Thornlash"))
    {
        FVector2D Root,Tip;ARogueVFXSystem::GetThornVineAnchors(Visual.Frame,Root,Tip);
        const auto PixelWorld=[&](FVector2D P){return Visual.Position+Visual.Rotation.GetAxisX()*((P.X-.5)*Visual.Size.X)+Visual.Rotation.GetAxisY()*((P.Y-.5)*Visual.Size.Y);};
        TestTrue(TEXT("Measured root pixel projects exactly onto the real source actor"),RogueWorldProjection::ScreenDirection(PixelWorld(Root)-Visual.SegmentStart).Size()<.02f);
        TestTrue(TEXT("Measured tip pixel projects exactly onto the real target actor"),RogueWorldProjection::ScreenDirection(PixelWorld(Tip)-Visual.SegmentEnd).Size()<.02f);
        const float Lowest=Visual.Position.Z-FMath::Abs(Visual.Rotation.GetAxisX().Z)*Visual.Size.X*.5f-FMath::Abs(Visual.Rotation.GetAxisY().Z)*Visual.Size.Y*.5f;
        TestTrue(TEXT("Every downward or upward vine corner clears opaque ground"),Lowest>=5.99f);
    }
    Branches[0]->Destroy();Effects->Tick(0.f);
    int32 AfterInvalid=0;for(const auto& Visual:Effects->GetActiveSprites())AfterInvalid+=Visual.VisualId==TEXT("Thornlash")?1:0;
    D->Reset();Effects->Tick(0.f);
    TestTrue(TEXT("Invalid targets and run reset release tracked vine visuals"),AfterInvalid==8&&Effects->GetActiveSprites().IsEmpty());
    W.Reset();auto* VisualTarget=W.Enemy(FVector(200,0,0));
    for(int32 Direction=0;Direction<8;++Direction)for(float Progress:{.10f,.30f,.55f,.80f,1.f})
    {
        VisualTarget->SetActorLocation(FVector(240,0,0).RotateAngleAxis(Direction*45.f,FVector::UpVector));
        ARogueVFXSystem::SetThornVine(W.Mode,TEXT("EndpointAudit"),W.Hero,VisualTarget,48,Progress,.1f,true);
        Effects->Tick(0.f);const auto Visuals=Effects->GetActiveSprites();
        const auto* Visual=Visuals.FindByPredicate([](const auto& S){return S.PersistentId==TEXT("EndpointAudit");});
        if(!TestNotNull(TEXT("Each growth frame in all eight directions creates visible vine geometry"),Visual))continue;
        FVector2D Root,Tip;ARogueVFXSystem::GetThornVineAnchors(Visual->Frame,Root,Tip);
        const auto Point=[&](FVector2D P){return Visual->Position+Visual->Rotation.GetAxisX()*((P.X-.5)*Visual->Size.X)+Visual->Rotation.GetAxisY()*((P.Y-.5)*Visual->Size.Y);};
        TestTrue(TEXT("Every growth pose starts at the actual player pixel"),RogueWorldProjection::ScreenDirection(Point(Root)-W.Hero->GetActorLocation()).Size()<.02f);
        const FVector GrowingTip=FMath::Lerp(W.Hero->GetActorLocation(),VisualTarget->GetActorLocation(),Progress);
        TestTrue(TEXT("Every growth pose ends at the same point as its damage segment"),RogueWorldProjection::ScreenDirection(Point(Tip)-GrowingTip).Size()<.02f);
        const float Lowest=Visual->Position.Z-FMath::Abs(Visual->Rotation.GetAxisX().Z)*Visual->Size.X*.5f-FMath::Abs(Visual->Rotation.GetAxisY().Z)*Visual->Size.Y*.5f;
        TestTrue(TEXT("Screen-down links remain entirely above opaque ground"),Lowest>=5.99f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueThornGuardOriginTest,"ProjectRogue.Pan.ThornlashRespectsFrontalGuardFromActualRoot",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueThornGuardOriginTest::RunTest(const FString& Parameters)
{
    RoguePanTests::FWorld W;
    float Damage[2]={0.f,0.f};
    for(int32 Side=0;Side<2;++Side)
    {
        W.Reset();W.Power(TEXT("Thornlash"));
        ARogueEnemy* Guard=W.Enemy(FVector(150,0,0),10000.f);
        Guard->Initialize(ARogueEnemy::DuneHopliteKind,1.f);Guard->Health=Guard->MaxHealth=10000.f;
        // Initialize faces the hero at the origin. No enemy ticks run, so moving
        // the hero behind it changes the attack origin without turning its guard.
        const FVector Facing=Guard->GetEliteFacing();
        if(Side==1)W.Hero->SetActorLocation(FVector(300,0,0));
        W.Hero->SetManualAim(true,Guard->GetActorLocation());
        TestTrue(TEXT("The ordinary Dune Hoplite begins with its directional guard raised"),Guard->IsShieldRaised());
        TestTrue(TEXT("The test guard faces its original front in both cases"),Facing.Equals(FVector(-1,0,0),.001f));
        W.Mode->Divinity->Tick(.25f);
        Damage[Side]=10000.f-Guard->Health;
        TestTrue(TEXT("Thornlash actually damages the guarded target"),Damage[Side]>0.f);
        TestTrue(TEXT("The target does not turn during the isolated Thornlash cast"),Guard->GetEliteFacing().Equals(Facing,.001f));
        TestTrue(TEXT("The direct hit remains attributed to Thornlash"),FMath::Abs(W.Damage(TEXT("Power.Thornlash"))-double(Damage[Side]))<.01);
        const auto State=W.Mode->Divinity->GetPanSnapshot();
        TestEqual(TEXT("The one-target cast keeps one actual vine visual"),State.Vines.Num(),1);
        if(State.Vines.Num()==1)
            TestTrue(TEXT("The visible vine root uses the same hero-side origin as the guarded hit"),State.Vines[0].Start.Equals(W.Hero->GetActorLocation(),.001f));
    }
    TestTrue(TEXT("A frontal Thornlash hit deals the raised guard's 35 percent of equal-range rear damage"),
        FMath::IsNearlyEqual(Damage[0],Damage[1]*.35f,.01f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAlphaPackTest,"ProjectRogue.Pan.AlphaPackMixedArmyLeadershipAndAttribution",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAlphaPackTest::RunTest(const FString& Parameters)
{
    RoguePanTests::FWorld W;W.Power(TEXT("AlphaPack"));W.TickArmies(.01f);
    auto Snapshot=W.Mode->Summons->GetSnapshot();
    TestTrue(TEXT("The initial pack appears without any kill prerequisite"),W.Mode->Kills==0&&Snapshot.Wolves==2&&Snapshot.AlphaLeaders==1);
    ARogueSummon* Leader=nullptr;for(ARogueSummon* Ally:W.Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&Ally->IsPackLeader())Leader=Ally;
    if(!TestNotNull(TEXT("Exactly one living wolf is the recognizable Alpha"),Leader)) return false;
    TestTrue(TEXT("Alpha uses its own animated quadruped profile"),Leader->Sprite->GetAnimationProfile()!=nullptr);
    auto* Target=W.Enemy(Leader->GetActorLocation()+FVector(50,0,0),8.f);
    for(int32 I=0;I<180&&!Target->bDead;++I) W.TickArmies(1.f/60.f);
    TestTrue(TEXT("Animated pack AI actually attacks and kills a hostile"),Target->bDead&&W.Mode->Kills==1&&W.Damage(TEXT("Summon.AlphaPack"))>0);
    const int32 Kills=W.Mode->Kills;Leader->ReceiveDamage(100000);W.TickArmies(.9f);
    TestEqual(TEXT("Ally death does not award an enemy kill"),W.Mode->Kills,Kills);
    Snapshot=W.Mode->Summons->GetSnapshot();TestEqual(TEXT("Leadership transfers to a living pack member"),Snapshot.AlphaLeaders,1);
    for(int32 I=0;I<120;++I) W.TickArmies(1.f/60.f);
    TestEqual(TEXT("A fallen maintained wolf does not reform before the existing four-second delay"),W.Mode->Summons->GetSnapshot().Wolves,1);
    for(int32 I=0;I<126;++I) W.TickArmies(1.f/60.f);
    TestEqual(TEXT("The maintained pack replenishes its lost member"),W.Mode->Summons->GetSnapshot().Wolves,2);
    W.Power(TEXT("AsphodelLegion"));W.Power(TEXT("ShadesOfStyx"));W.Mode->Summons->SetBaseCapacity(3);W.TickArmies(.9f);
    Snapshot=W.Mode->Summons->GetSnapshot();TestTrue(TEXT("Pan and Hades formations coexist despite the legacy capacity value"),Snapshot.ActiveCount==6&&Snapshot.Wolves==2&&Snapshot.Warriors==2&&Snapshot.Ghosts==2&&Snapshot.Capacity==Snapshot.ActiveCount&&Snapshot.PoolCount>=Snapshot.ActiveCount);
    W.Mode->Phase=ERoguePhase::Paused;const float Lifetime=Leader->GetRemainingLifetime();W.TickArmies(10);
    TestEqual(TEXT("Menus freeze ally lifetimes and replenishment"),Leader->GetRemainingLifetime(),Lifetime);
    W.Mode->Summons->Reset();TestEqual(TEXT("Run cleanup deactivates every dynamically pooled ally"),W.Mode->Summons->GetSnapshot().ActiveCount,0);
    return true;
}
#endif
