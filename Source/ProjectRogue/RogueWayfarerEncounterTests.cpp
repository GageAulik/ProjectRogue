#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueExpedition.h"
#include "RogueObolLedger.h"
#include "RoguePickup.h"
#include "RogueProjectile.h"
#include "RogueSummon.h"
#include "RogueRunReport.h"
#include "RogueDivinity.h"
#include "RogueWarningSigil.h"
#include "RogueSpriteComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueWayfarerTests
{
struct FFixture
{
    UWorld* World=nullptr; ARogueGameMode* Mode=nullptr; ARogueHero* Hero=nullptr; ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if (!GEngine) return false;
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        if (!World) return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
        UGameInstance* Instance=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=Instance; World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if (!World->SetGameMode(FURL())) return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>(); Hero=World->SpawnActor<ARogueHero>(); Arena=World->SpawnActor<ARogueArena>();
        if (!Mode || !Hero || !Arena) return false;
        World->InitializeActorsForPlay(FURL()); World->BeginPlay();
        Mode->Hero=Hero; Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->StartRun(); Hero->Camera->SetOrthoWidth(1030.f); Arena->RefreshStreaming(FVector::ZeroVector,true);
        return true;
    }
    ~FFixture()
    {
        if (World) { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueOdynLightningTest,"ProjectRogue.Wayfarer.OdynDefeatsExistingHostilesAndRewardsOnce",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWayfarerMinimapTest,"ProjectRogue.Wayfarer.MinimapLogicalDensityConsumptionAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEnemyReactionTest,"ProjectRogue.Wayfarer.EnemyRapidHitsDoNotRestartReaction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueOdynLightningTest::RunTest(const FString& Parameters)
{
    RogueWayfarerTests::FFixture F;
    if (!TestTrue(TEXT("Isolated lightning world"),F.Initialize())) return false;
    F.Mode->HeartDropChance=F.Mode->MagnetDropChance=0.f;
    F.Mode->LootChance=F.Mode->EliteLootChance=1.f;
    const FVector OldPosition(200,0,0);
    ARogueEnemy* AlreadyDead=F.Mode->SpawnEnemy(0,&OldPosition);
    AlreadyDead->TakeHit(100000.f,false);
    F.Mode->RunTime=300.f; F.Mode->OdynLightningDropChance=1.f;
    const int32 KillsBefore=F.Mode->Kills;
    const int32 XPBefore=F.Mode->Expedition->GetExperienceRecordCount();
    const int32 GearBefore=F.Mode->Expedition->EquipmentRecords.Num()+F.Mode->RunLoot.Num();
    TArray<ARogueEnemy*> Targets;
    double RemainingHP=0.;
    for (int32 Kind:{0,1,4,5,5,11})
    {
        // The center lane contains the real stone crossings for every river
        // seed. These offscreen victims must be on dry ground to spawn.
        const FVector Position(4500+Targets.Num()*200,0,0);
        ARogueEnemy* Enemy=F.Mode->SpawnEnemy(Kind,&Position);
        if (!TestNotNull(TEXT("Offscreen lightning victim spawns on the dry center lane"),Enemy)) return false;
        Enemy->Health=Enemy->MaxHealth*.61f;
        Enemy->TelegraphRemaining=1.f;
        RemainingHP+=Enemy->Health; Targets.Add(Enemy);
        if (Kind==5) {F.Mode->Boss=Enemy;Enemy->WardenPhase=3;Enemy->bWardenPhasePatternComplete=true;}
    }
    // An existing hostile outside the normal targeting registry must still die.
    F.Mode->Enemies.Remove(Targets[0]);
    ARogueSummon* Ally=F.World->SpawnActor<ARogueSummon>();
    FRogueSummonRequest Request; Request.SourceId=TEXT("Test.Ally"); Ally->Activate(Request,F.Mode,0);
    const float AllyHealth=Ally->Health, HeroHealth=F.Hero->Health;
    ARogueProjectile* Friendly=F.World->SpawnActor<ARogueProjectile>(); Friendly->Initialize(FVector::ForwardVector,1.f,0,false);
    ARogueProjectile* Hostile=F.World->SpawnActor<ARogueProjectile>(); Hostile->Initialize(FVector::ForwardVector,1.f,0,true);
    ARogueWarningSigil* Warning=ARogueWarningSigil::Spawn(F.World,FVector::ZeroVector,100.f,5.f,FLinearColor::Red);
    ARoguePickup* ExistingHeart=F.World->SpawnActor<ARoguePickup>(); ExistingHeart->InitializeHeart();
    ARoguePickup* Bolt=F.World->SpawnActor<ARoguePickup>(); Bolt->InitializeOdynLightning();
    F.Mode->Phase=ERoguePhase::ChoosingBoon;
    TestFalse(TEXT("Gift menus cannot consume or trigger the bolt"),Bolt->TryCollect());
    F.Mode->Phase=ERoguePhase::Playing;
    if (!TestTrue(TEXT("Collecting the bolt triggers its effect"),Bolt->TryCollect())) return false;
    TestEqual(TEXT("Every existing hostile is counted exactly once"),F.Mode->LastOdynDefeated,Targets.Num());
    for (ARogueEnemy* Enemy:Targets) TestTrue(TEXT("Bosses and offscreen hostiles use actual death state"),Enemy->bDead&&Enemy->Health==0.f&&Enemy->TelegraphRemaining==0.f);
    TestTrue(TEXT("Committed warning and hostile projectiles are cleared"),Warning->IsActorBeingDestroyed()&&Hostile->IsActorBeingDestroyed());
    TestFalse(TEXT("Player projectiles remain intact"),Friendly->IsActorBeingDestroyed());
    TestTrue(TEXT("Allies and previous loot survive"),Ally->IsActive()&&Ally->Health==AllyHealth&&!ExistingHeart->IsActorBeingDestroyed());
    TestEqual(TEXT("The player takes no lightning damage"),F.Hero->Health,HeroHealth);
    TestEqual(TEXT("Every hostile grants exactly its usual kill reward"),F.Mode->Kills,KillsBefore+Targets.Num());
    TestEqual(TEXT("Every hostile creates one ordinary XP reward"),F.Mode->Expedition->GetExperienceRecordCount(),XPBefore+Targets.Num());
    TestEqual(TEXT("Guaranteed fixture drops all survive the boss victory transition"),F.Mode->Expedition->EquipmentRecords.Num()+F.Mode->RunLoot.Num(),GearBefore+Targets.Num());
    const auto* Damage=F.Mode->RunReport->GetSummary().Damage.FindByPredicate([](const FRogueDamageEntry& Entry){return Entry.SourceId==TEXT("Pickup.OdynLightningBolt");});
    TestTrue(TEXT("Lightning records actual remaining health without overkill or armor inflation"),Damage&&FMath::IsNearlyEqual(Damage->Damage,RemainingHP,.01));
    TestTrue(TEXT("Victory waits until the complete death batch has paid its rewards"),F.Mode->bVictoryPending&&F.Mode->VictoryExtraExperienceIds.Num()==1);
    int32 ExtraBolts=0;
    for (TActorIterator<ARoguePickup> It(F.World);It;++It) if (It->Kind==ERoguePickupKind::OdynLightning&&!It->IsActorBeingDestroyed()) ++ExtraBolts;
    TestEqual(TEXT("A bolt cannot seed another natural bolt even with a forced drop roll"),ExtraBolts,0);
    const int32 RewardCount=F.Mode->Expedition->GetExperienceRecordCount();
    TestFalse(TEXT("The consumed pickup cannot activate a second time"),Bolt->TryCollect());
    TestEqual(TEXT("A second invocation during pending victory is inert"),F.Mode->InvokeOdynLightning(),0);
    for (ARogueEnemy* Enemy:Targets) TestFalse(TEXT("A dead target cannot pay twice"),Enemy->DefeatByOdynLightning());
    TestEqual(TEXT("Repeated callbacks cannot duplicate XP"),F.Mode->Expedition->GetExperienceRecordCount(),RewardCount);
    // Physical collection of both boss records still drives ordinary gift choices.
    for (int32 Frame=0;Frame<300 && F.Mode->bVictoryPending;++Frame)
    {
        if (F.Mode->Phase==ERoguePhase::ChoosingBoon) { F.Mode->ChooseBoon(0); continue; }
        F.Mode->Tick(.05f);
        TArray<ARoguePickup*> Pickups;
        for (TActorIterator<ARoguePickup> It(F.World);It;++It) if (!It->IsActorBeingDestroyed()) Pickups.Add(*It);
        for (ARoguePickup* Pickup:Pickups) Pickup->Tick(.05f);
    }
    TestTrue(TEXT("Collected boss XP and resolved gifts finish victory without deadlock"),F.Mode->Phase==ERoguePhase::Victory&&!F.Mode->bVictoryPending);

    // Real on-kill dispatch can defeat a boss before the enclosing guardian's
    // own death callback. Trial completion and its vault reward must still run.
    F.Mode->StartRun(); F.Mode->Level=30;
    F.Mode->LootChance=F.Mode->EliteLootChance=0.f;
    for (FName Id:{FName(TEXT("Rend")),FName(TEXT("BloodNova")),FName(TEXT("WrathOfAres"))})
    {
        F.Mode->Divinity->GenerateChoices(URogueDivinity::GetCategory(Id)==ERoguePowerCategory::Power?
            ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp);
        F.Mode->Phase=ERoguePhase::ChoosingBoon;
        F.Mode->BoonChoices={URogueDivinity::FindPower(Id)};
        F.Mode->BoonChoiceRarities={ERogueRarity::Legendary};
        TestTrue(TEXT("Real death-proc fixture acquires its prerequisite power"),F.Mode->Divinity->AcquireChoice(0));
        F.Mode->Phase=ERoguePhase::Playing;
    }
    const FIntPoint TrialId(42,42);
    F.Mode->Expedition->BeginEncounter(TrialId,ERogueWorldSite::RelicGuardian,F.Hero->GetActorLocation());
    TArray<ARogueEnemy*> Guardians;
    for (ARogueEnemy* Enemy:F.Mode->Enemies) if (F.Mode->Expedition->IsEncounterEnemy(Enemy)) Guardians.Add(Enemy);
    if (!TestEqual(TEXT("Simultaneous fixture uses the real three-guardian vault"),Guardians.Num(),3)) return false;
    const FVector ReentrantBossPosition=Guardians[0]->GetActorLocation()+FVector(30,0,0);
    ARogueEnemy* ReentrantBoss=F.Mode->SpawnEnemy(5,&ReentrantBossPosition);
    if (!ReentrantBoss) return false;
    ReentrantBoss->WardenPhase=3;ReentrantBoss->bWardenPhasePatternComplete=true;
    ReentrantBoss->Health=1.f; F.Mode->Boss=ReentrantBoss;
    Guardians[0]->TakeHit(1.f,false,1.f,false,TEXT("Weapon.Spear"));
    TestEqual(TEXT("Simultaneous guardian/boss defeat counts every original hostile"),F.Mode->InvokeOdynLightning(),4);
    const auto* DeathProc=F.Mode->RunReport->GetSummary().Damage.FindByPredicate([](const FRogueDamageEntry& Entry){return Entry.SourceId==TEXT("Power.WrathOfAres");});
    TestTrue(TEXT("The boss is actually defeated reentrantly by the normal on-kill power"),DeathProc&&DeathProc->Damage>=1.0&&ReentrantBoss->bDead);
    ERogueEncounterState TrialState;
    TestTrue(TEXT("Vault completion runs after reentrant boss defeat and before victory freezes"),
        F.Mode->Expedition->GetEncounterState(TrialId,TrialState)&&TrialState==ERogueEncounterState::Completed&&F.Mode->bVictoryPending);
    TestEqual(TEXT("All four normal deaths and eight vault shards survive simultaneous completion"),F.Mode->Expedition->GetExperienceRecordCount(),12);
    TestEqual(TEXT("The completed vault still stores exactly one secured item"),F.Mode->Expedition->GetPendingRewardCount(),1);
    const int32 CompletedKills=F.Mode->Kills,CompletedObols=F.Mode->RunObols;const int64 GroundObols=F.Mode->Obols->GetOutstandingAmount();
    F.Mode->Expedition->EnemyDefeated(Guardians[0]);
    TestTrue(TEXT("Repeated guardian completion cannot duplicate kills or trial currency"),F.Mode->Kills==CompletedKills&&F.Mode->RunObols==CompletedObols&&F.Mode->Obols->GetOutstandingAmount()==GroundObols);
    return true;
}

bool FRogueWayfarerMinimapTest::RunTest(const FString& Parameters)
{
    RogueWayfarerTests::FFixture F;
    if (!F.Initialize()) return false;
    F.Mode->ExperienceForNext=100000;
    TArray<int64> NearIds;
    for (int32 I=0;I<100;++I) NearIds.Add(F.Mode->Expedition->SpawnExperience(FVector(150+I%20,180,0),3));
    for (int32 I=0;I<5000;++I) F.Mode->Expedition->SpawnExperience(FVector(50000+I*401,30000,0),1);
    FRogueItem Item=F.Mode->Progression->GenerateItem(F.Mode->RunRandom,1);
    ARoguePickup* Gear=F.Mode->SpawnEquipmentPickup(FVector(500,200,0),Item);
    ARoguePickup* Magnet=F.World->SpawnActor<ARoguePickup>(FVector(600,-200,0),FRotator::ZeroRotator); Magnet->InitializeMagnet();
    TArray<FRogueMinimapMarker> Markers;
    const auto Before=F.Mode->Expedition->QueryMinimap(FVector::ZeroVector,2400.f,Markers);
    const auto* Cluster=Markers.FindByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Experience;});
    TestTrue(TEXT("XP records combine into a compact density marker"),Cluster&&Cluster->Count==100&&Cluster->Amount==300);
    TestTrue(TEXT("Five thousand remote records add no query scanning work"),Before.CellsVisited<=194&&Before.ActorsVisited<=12);
    TestTrue(TEXT("Ordinary ground gear is represented through a logical record"),Gear->EquipmentRecordId>0&&Markers.ContainsByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Gear;}));
    TestTrue(TEXT("Rare world pickups have their own markers"),Markers.ContainsByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Magnet;}));
    F.Mode->Expedition->UsedSites.Add(FIntPoint(1,0));
    F.Mode->Expedition->QueryMinimap(FVector::ZeroVector,2400.f,Markers);
    TestTrue(TEXT("Consumed shrines remain distinguishable without an available interaction"),Markers.ContainsByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Shrine&&M.bConsumed&&!M.bAvailable;}));
    F.Mode->Expedition->CollectExperience(NearIds[0]);
    Gear->TryCollect(); Magnet->Destroy();
    F.Mode->Expedition->QueryMinimap(FVector::ZeroVector,2400.f,Markers);
    Cluster=Markers.FindByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Experience;});
    TestTrue(TEXT("Collected XP is removed from its density without losing the remaining shard values"),Cluster&&Cluster->Count==99&&Cluster->Amount==297);
    TestFalse(TEXT("Consumed gear and removed rare pickups leave no stale markers"),Markers.ContainsByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Gear||M.Kind==ERogueMinimapKind::Magnet;}));
    const auto Limited=F.Mode->Expedition->QueryMinimap(FVector::ZeroVector,999999.f,Markers,1);
    TestTrue(TEXT("Radius and output count are bounded even for excessive caller requests"),Limited.CellsVisited<=194&&Markers.Num()<=1&&Limited.bTruncated);

    F.Hero->SetActorLocation(FVector(30000,0,0));
    F.Mode->Expedition->SpawnExperience(F.Hero->GetActorLocation()+FVector(100,100,0),7);
    F.Mode->Expedition->QueryMinimap(F.Hero->GetActorLocation(),600.f,Markers);
    const auto* BeforeRebase=Markers.FindByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Experience;});
    if (!BeforeRebase) return false;
    const FVector Relative=BeforeRebase->WorldPosition-F.Hero->GetActorLocation();
    F.Arena->RebaseIfNeeded();
    F.Mode->Expedition->QueryMinimap(F.Hero->GetActorLocation(),600.f,Markers);
    const auto* AfterRebase=Markers.FindByPredicate([](const auto& M){return M.Kind==ERogueMinimapKind::Experience;});
    TestTrue(TEXT("Real world rebasing preserves the logical marker's relative position and value"),AfterRebase&&AfterRebase->Amount==7&&(AfterRebase->WorldPosition-F.Hero->GetActorLocation()).Equals(Relative,.01f));
    return true;
}

bool FRogueEnemyReactionTest::RunTest(const FString& Parameters)
{
    RogueWayfarerTests::FFixture F;
    if (!F.Initialize()) return false;
    const FVector Position(500,0,0);
    ARogueEnemy* Enemy=F.Mode->SpawnEnemy(4,&Position);
    if (!Enemy || !TestNotNull(TEXT("Enemy has authored animation profile"),Enemy->Sprite->GetAnimationProfile())) return false;
    Enemy->TakeHit(1.f,false);
    Enemy->Sprite->AdvanceAnimation(Enemy->Sprite->GetAnimationDuration(ERogueAnimationState::Hit)*.65f);
    const int32 Frame=Enemy->Sprite->GetFrameIndex();
    for (int32 I=0;I<10;++I) Enemy->TakeHit(1.f,false);
    TestEqual(TEXT("Rapid impacts cannot reset the current hit reaction"),Enemy->Sprite->GetFrameIndex(),Frame);
    Enemy->Sprite->AdvanceAnimation(Enemy->Sprite->GetAnimationDuration(ERogueAnimationState::Hit));
    TestTrue(TEXT("The hit reaction can finish under repeated damage"),Enemy->Sprite->IsAnimationFinished());
    Enemy->Sprite->PlayAnimation(ERogueAnimationState::Attack,true,1.f);
    Enemy->Sprite->AdvanceAnimation(.3f); const int32 AttackFrame=Enemy->Sprite->GetFrameIndex();
    Enemy->TakeHit(1.f,false);
    TestTrue(TEXT("Damage cannot interrupt a committed attack pose"),Enemy->Sprite->GetAnimationState()==ERogueAnimationState::Attack&&Enemy->Sprite->GetFrameIndex()==AttackFrame);
    Enemy->TakeHit(100000.f,false);
    TestEqual(TEXT("Actual defeat still transitions immediately to death"),Enemy->Sprite->GetAnimationState(),ERogueAnimationState::Death);
    return true;
}
#endif

