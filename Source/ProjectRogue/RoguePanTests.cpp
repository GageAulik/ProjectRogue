#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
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
        FRogueStats Extended=Base;Extended.PrimaryAttackRangeMultiplier=1.75f;Extended.ProjectileCount=3;
        const auto Profile=ARogueHero::ApplyWeaponProfile(Extended,Weapon),Ordinary=ARogueHero::ApplyWeaponProfile(Base,Weapon);
        const bool Melee=Weapon==ERogueWeapon::Spear||Weapon==ERogueWeapon::Sword;
        TestTrue(TEXT("Range does not replace melee count division or alter ranged firing cadence"),FMath::IsNearlyEqual(Profile.AttackInterval,Ordinary.AttackInterval/(Melee?3.f:1.f)));
        TestEqual(TEXT("Primary range never modifies chain search range"),Profile.ChainRange,Base.ChainRange);
        if(Melee)
        {const auto Shape=ARogueHero::GetMeleeProfile(Profile,1,Weapon);TestTrue(TEXT("Ordinary rank-three Titan range passes the former 300-unit ceiling"),FMath::IsNearlyEqual(Shape.Reach,315.f));}
    }
    RoguePanTests::FWorld W;TestFalse(TEXT("Native range fixture has no persistent player profile"),W.Mode->Progression->IsPersistentProfile());
    W.Power(TEXT("TitansReach"),3);FRogueStats Titan=Base;W.Mode->Divinity->ApplyStats(Titan);
    TestTrue(TEXT("Three ordinary Titan ranks add seventy-five percent once"),FMath::IsNearlyEqual(Titan.PrimaryAttackRangeMultiplier,1.75f));
    W.Power(TEXT("TitansReach"),3,ERogueRarity::Legendary);Titan=Base;Titan.PrimaryAttackRangeMultiplier=1.4f;W.Mode->Divinity->ApplyStats(Titan);
    TestTrue(TEXT("Gear range and quality-scaled Titan share one additive pool"),FMath::IsNearlyEqual(Titan.PrimaryAttackRangeMultiplier,1.4f+.75f*2.1f,.001f));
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
    TestEqual(TEXT("One fixed second deals one bird hit despite duplicate enemy entries"),Near->Health,992.f);
    TestEqual(TEXT("Enemies outside the aura remain untouched"),Outside->Health,1000.f);
    TestEqual(TEXT("Bird damage retains its own source"),W.Damage(TEXT("Power.BirdSwarm")),8.0);
    float Prior=D->GetBirdSwarmRadius();for(int32 Rank=2;Rank<=3;++Rank){W.Power(TEXT("BirdSwarm"),Rank);TestTrue(TEXT("Every aura rank strictly enlarges radius"),D->GetBirdSwarmRadius()>Prior);Prior=D->GetBirdSwarmRadius();}
    W.Power(TEXT("WildGrowth"));W.Power(TEXT("WildConcord"));TestTrue(TEXT("Nature supports enlarge the same live radius without primary-range inheritance"),D->GetBirdSwarmRadius()>Prior);
    const float PanRadius=D->GetBirdSwarmRadius();W.Hero->Stats.PrimaryAttackRangeMultiplier=5;TestEqual(TEXT("Primary range does not inflate the bird aura"),D->GetBirdSwarmRadius(),PanRadius);

    W.Reset();W.Power(TEXT("Thornlash"));Near=W.Enemy(FVector(180,0,0));Outside=W.Enemy(FVector(-100,0,0));
    D->Tick(.1f);const float Initial=Near->Health;D->Tick(.15f);D->Tick(.15f);D->Tick(.16f);
    TestTrue(TEXT("Outward vine growth reaches the forward target"),Near->Health<1000&&Initial>=Near->Health);
    TestEqual(TEXT("All three overlapping vine lanes hit one target at most once"),Near->Health,970.f);
    TestEqual(TEXT("Vines cannot damage a rearward target"),Outside->Health,1000.f);
    TestEqual(TEXT("Vine damage has its own report source"),W.Damage(TEXT("Power.Thornlash")),30.0);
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
    if(State.Stones.Num()!=2) return false;
    const auto InitialStones=State.Stones;D->Tick(.1f);State=D->GetPanSnapshot();
    for(int32 I=0;I<State.Stones.Num();++I)
    {
        const FVector2D Before=RogueWorldProjection::ScreenDirection(InitialStones[I].Position-W.Hero->GetActorLocation());
        const FVector2D After=RogueWorldProjection::ScreenDirection(State.Stones[I].Position-W.Hero->GetActorLocation());
        TestTrue(TEXT("Both live stones orbit counterclockwise on screen"),Before.X*After.Y-Before.Y*After.X<0.f);
    }
    Near=W.Enemy(State.Stones[0].Position);D->Tick(.01f);State=D->GetPanSnapshot();
    TestTrue(TEXT("Only the colliding boulder shatters"),!State.Stones[0].bReady&&State.Stones[1].bReady&&State.StoneImpactCount==1);
    const float AfterImpact=Near->Health;D->Tick(.1f);TestEqual(TEXT("A shattered boulder cannot repeatedly damage its target"),Near->Health,AfterImpact);
    W.Mode->Phase=ERoguePhase::ChoosingBoon;const float Recovery=D->GetPanSnapshot().Stones[0].RechargeRemaining;D->Tick(9);
    TestEqual(TEXT("Choices freeze independent stone regeneration"),D->GetPanSnapshot().Stones[0].RechargeRemaining,Recovery);
    W.Mode->Phase=ERoguePhase::Playing;Near->SetActorLocation(FVector(500,500,0));D->Tick(Recovery+.01f);
    TestTrue(TEXT("Spent stone reforms after its own recovery"),D->GetPanSnapshot().Stones[0].bReady);
    TestTrue(TEXT("Stone damage is independently attributed"),W.Damage(TEXT("Power.StoneWard"))>0);
    const float OrdinaryOrbit=D->GetPanSnapshot().StoneOrbitRadius,OrdinaryRecovery=D->GetStoneWardRegenerationSeconds();
    W.Power(TEXT("StoneWard"),3,ERogueRarity::Rare);D->Tick(0);
    TestTrue(TEXT("Stone's own rank and quality enlarge orbit and shorten regeneration"),D->GetPanSnapshot().StoneOrbitRadius>OrdinaryOrbit&&D->GetStoneWardRegenerationSeconds()<OrdinaryRecovery);
    const auto BeforeShift=D->GetPanSnapshot();const FVector Shift(32768,-32768,0);
    W.Hero->ApplyWorldOffset(Shift,false);D->ApplyWorldOffset(Shift);
    TestTrue(TEXT("Orbit positions rebase with the hero"),D->GetPanSnapshot().Stones[0].Position.Equals(BeforeShift.Stones[0].Position+Shift,.01));
    D->Reset();TestTrue(TEXT("Reset clears all persistent spell state"),D->GetPanSnapshot().Stones.IsEmpty()&&D->GetPanSnapshot().ActiveVineCasts==0&&D->GetPanSnapshot().StoneImpactCount==0);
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
    TestEqual(TEXT("The maintained pack replenishes its lost member"),W.Mode->Summons->GetSnapshot().Wolves,2);
    W.Power(TEXT("AsphodelLegion"));W.Power(TEXT("ShadesOfStyx"));W.Mode->Summons->SetBaseCapacity(3);W.TickArmies(.9f);
    Snapshot=W.Mode->Summons->GetSnapshot();TestTrue(TEXT("Pan and Hades receive fair shared-capacity slots"),Snapshot.ActiveCount==3&&Snapshot.Wolves==1&&Snapshot.Warriors==1&&Snapshot.Ghosts==1&&Snapshot.PoolCount<=24);
    W.Mode->Phase=ERoguePhase::Paused;const float Lifetime=Leader->GetRemainingLifetime();W.TickArmies(10);
    TestEqual(TEXT("Menus freeze ally lifetimes and replenishment"),Leader->GetRemainingLifetime(),Lifetime);
    W.Mode->Summons->Reset();TestEqual(TEXT("Run cleanup returns every ally to the shared pool"),W.Mode->Summons->GetSnapshot().ActiveCount,0);
    return true;
}
#endif
