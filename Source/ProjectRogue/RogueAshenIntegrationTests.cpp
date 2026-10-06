#if WITH_DEV_AUTOMATION_TESTS
#include "RogueGameMode.h"
#include "RogueMaps.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueEncounterDirector.h"
#include "RogueExperience.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "RoguePowerScrolls.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAshenIntegrationTest,"ProjectRogue.Ashen.ActualScheduleSixScrollsAndNormalizedHealth",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAshenIntegrationTest::RunTest(const FString& Parameters)
{
    const float Due[]={120.f,400.f,600.f,840.f};
    for(int32 I=0;I<4;++I)TestTrue(TEXT("Desert champion proportions use the authored clock"),FMath::IsNearlyEqual(RogueEncounterDirector::PowerEncounterTime(I,1200.f),Due[I],.001f));
    TestFalse(TEXT("Final surge has not begun just before minute nineteen"),RogueEncounterDirector::Evaluate(1139.f,1200.f,714,1.f,true).bFinalSurge);
    TestTrue(TEXT("Final surge begins at minute nineteen"),RogueEncounterDirector::Evaluate(1140.f,1200.f,714,1.f,true).bFinalSurge);
    TestFalse(TEXT("Final surge stops at the twenty-minute boss deadline"),RogueEncounterDirector::Evaluate(1200.f,1200.f,714,1.f,true).bFinalSurge);
    TestTrue(TEXT("The first minute does not receive the desert density bonus"),FMath::IsNearlyEqual(RogueMaps::Density(60.f),1.f));
    TestTrue(TEXT("Desert density reaches fifteen percent higher"),FMath::IsNearlyEqual(RogueMaps::Density(180.f),1.15f));
    TestEqual(TEXT("Talos uses the existing final-boss XP reward distribution"),RogueExperience::ExpectedAmount(ARogueEnemy::TalosKind),RogueExperience::ExpectedAmount(5));
    for(int32 Kind=20;Kind<=23;++Kind)TestEqual(TEXT("Desert champions use the existing elite XP reward distribution"),RogueExperience::ExpectedAmount(Kind),RogueExperience::ExpectedAmount(12));

    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Isolated desert integration world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);
    TestFalse(TEXT("Normal selection enforces the fresh-profile lock"),Mode->SelectExpedition(RogueMaps::Dunes()));
    TestTrue(TEXT("A committed Shores win unlocks normal desert selection"),Mode->Progression->RecordExpeditionVictory(RogueMaps::Shores())&&Mode->SelectExpedition(RogueMaps::Dunes()));
    Mode->StartRun();Hero->Camera->SetOrthoWidth(1500.f);
    if(!TestTrue(TEXT("Normal start selects the desert and twenty-minute timer"),Mode->Phase==ERoguePhase::Playing&&Mode->IsAshenDunes()&&Mode->RunDuration==1200.f))return false;
    TestEqual(TEXT("Playtest report captures the expedition identity"),Mode->RunReport->GetSummary().MapId,RogueMaps::Dunes());
    TestFalse(TEXT("A live run cannot change its expedition"),Mode->SelectExpedition(RogueMaps::Shores()));
    Mode->SpawnCountdown=BIG_NUMBER;Mode->NextEliteTime=BIG_NUMBER;
    Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=Mode->LootChance=Mode->EliteLootChance=0.f;
    auto* Scrolls=Mode->PowerScrolls.Get();auto* Divinity=Mode->Divinity.Get();
    TestEqual(TEXT("No free independent power"),Divinity->GetAcquiredPowerCount(),0);
    TestEqual(TEXT("The desert plans exactly six rewards"),Scrolls->GetRecordCount(),6);
    TestTrue(TEXT("Two initial exploration rewards are available"),Scrolls->IsAvailable(Scrolls->GetExplorationRewardId(0))&&Scrolls->IsAvailable(Scrolls->GetExplorationRewardId(1)));
    TestTrue(TEXT("Exploration destinations are separated and away from spawn"),FVector::Dist2D(Scrolls->GetLocalPosition(Scrolls->GetExplorationRewardId(0)),Scrolls->GetLocalPosition(Scrolls->GetExplorationRewardId(1)))>ARogueArena::ChunkSize&&FVector::Dist2D(Hero->GetActorLocation(),Scrolls->GetLocalPosition(Scrolls->GetExplorationRewardId(0)))>1000.f);
    for(int32 I=0;I<2;++I)
    {
        TArray<FVector> Route;TestTrue(TEXT("An authored exploration route exists"),Scrolls->GetExplorationRoute(I,Route));
        for(int32 Segment=1;Segment<Route.Num();++Segment)TestTrue(TEXT("Desert exploration route remains reachable"),Scrolls->IsGroundSegmentClear(Route[Segment-1],Route[Segment]));
    }
    // Terrain/streaming are tested above and in the world suite. A clear reference
    // floor isolates scheduler identities, normalized health and pickup transactions.
    Arena->Destroy();Hero->SetActorLocation(FVector::ZeroVector);
    Mode->EnemyArchetypes[ARogueEnemy::DuneHopliteKind]=Mode->EnemyArchetypes[0];
    for(float Stage:{0.f,.5f,1.f})
    {
        const FVector At(400,0,0);
        Mode->ActiveMapId=RogueMaps::Shores();Mode->RunDuration=900.f;Mode->RunTime=Stage*900.f;
        auto* Base=Mode->SpawnEnemy(0,&At);
        Mode->ActiveMapId=RogueMaps::Dunes();Mode->RunDuration=1200.f;Mode->RunTime=Stage*1200.f;
        auto* Desert=Mode->SpawnEnemy(ARogueEnemy::DuneHopliteKind,&At);
        if(!TestNotNull(TEXT("Matched Shores specimen"),Base)||!TestNotNull(TEXT("Matched desert specimen"),Desert))return false;
        const float ShoresGrowth=1.f+.6f*FMath::Pow(Stage,1.5f),DunesGrowth=1.f+.85f*FMath::Pow(Stage,1.5f);
        TestTrue(TEXT("The longer map applies its health premium and chapter growth exactly once at normalized stage"),
            FMath::IsNearlyEqual(Desert->MaxHealth/Base->MaxHealth,RogueMaps::OrdinaryHealth(Stage)*DunesGrowth/ShoresGrowth,.0001f));
        Base->Destroy();Desert->Destroy();Mode->Enemies.Remove(Base);Mode->Enemies.Remove(Desert);
    }
    Mode->RunTime=119.9f;Mode->TickPowerEncounterSchedule();TestNull(TEXT("No early first champion"),Mode->GetPowerEncounterEnemy(0));
    for(int32 I=0;I<4;++I)
    {
        Mode->RunTime=Due[I];Mode->TickPowerEncounterSchedule();
        for(int32 Retry=0;Retry<12&&!Mode->GetPowerEncounterEnemy(I);++Retry){Mode->RunTime+=1.01f;Mode->TickPowerEncounterSchedule();}
        auto* Champion=Mode->GetPowerEncounterEnemy(I);
        if(!TestNotNull(TEXT("Each champion arrives while earlier champions remain alive"),Champion))return false;
        TestEqual(TEXT("Each opportunity owns its distinct desert archetype"),Champion->Kind,RogueMaps::ChampionKind(I));
    }
    TestEqual(TEXT("Spawning enemies does not grant their scrolls"),Scrolls->GetDefeatedEncounterCount(),0);
    // Ring geometry has a separate suite. Suppress its expensive fixture placement
    // here so the actual final-boss clock is tested with four unbeaten champions.
    Mode->ShieldRingDelivered[0]=Mode->ShieldRingDelivered[1]=true;
    Mode->RunTime=1199.9f;Mode->TickEncounterDirector(0.f);TestNull(TEXT("No early Talos"),Mode->Boss.Get());
    Mode->RunTime=1200.f;Mode->TickEncounterDirector(0.f);
    for(int32 Retry=0;Retry<12&&!Mode->Boss;++Retry){Mode->RunTime+=1.01f;Mode->TickEncounterDirector(0.f);}
    if(!TestNotNull(TEXT("Talos is independent of every unfinished champion"),Mode->Boss.Get()))return false;
    TestEqual(TEXT("The twenty-minute guardian is Talos"),Mode->Boss->Kind,ARogueEnemy::TalosKind);
    for(int32 I=0;I<4;++I)
    {
        auto* Champion=Mode->GetPowerEncounterEnemy(I);Champion->DefeatByOdynLightning();
        const int32 Kills=Mode->Kills;Mode->EnemyDefeated(Champion);
        TestTrue(TEXT("Each actual defeat earns exactly one durable reward"),Scrolls->IsEncounterDefeated(I)&&Scrolls->GetDefeatedEncounterCount()==I+1&&Mode->Kills==Kills);
    }
    TSet<FName> Powers;const auto Weapon=Hero->GetActiveWeapon();
    for(int32 Reward=0;Reward<6;++Reward)
    {
        const int64 Id=Reward<2?Scrolls->GetExplorationRewardId(Reward):Scrolls->GetEncounterRewardId(Reward-2);
        Hero->SetActorLocation(Scrolls->GetLocalPosition(Id)+FVector(180,0,0));Scrolls->RefreshPresentation();
        auto* Pickup=Scrolls->GetActor(Id);if(!TestNotNull(TEXT("Physical earned scroll materializes on reachable ground"),Pickup))return false;
        Hero->SetActorLocation(Pickup->GetActorLocation());
        if(!TestTrue(TEXT("Actual collection opens a nonempty acquisition choice"),Pickup->TryCollect()&&Mode->BoonChoices.Num()>0))return false;
        for(int32 Choice:Mode->BoonChoices)TestTrue(TEXT("Acquisition only offers an eligible unowned Power"),Divinity->IsEligibleForChoice(Choice,ERogueChoiceSource::PowerScroll)&&Mode->BoonRank(Choice)==0&&Divinity->GetCategory(Divinity->GetDefinitions()[Choice].Id)==ERoguePowerCategory::Power);
        Powers.Add(Divinity->GetDefinitions()[Mode->BoonChoices[0]].Id);Mode->ChooseBoon(0);
        TestTrue(TEXT("Selection consumes exactly this reward"),Scrolls->IsConsumed(Id)&&Scrolls->GetCollectedCount()==Reward+1&&Divinity->GetAcquiredPowerCount()==Reward+1);
        TestFalse(TEXT("Consumed reward cannot reserve a second time"),Scrolls->Reserve(Id));
    }
    TestEqual(TEXT("All six acquired Powers are distinct"),Powers.Num(),6);
    TestTrue(TEXT("Weapon remains separate"),Hero->GetActiveWeapon()==Weapon&&!Divinity->GetWeaponPowerId(Weapon).IsNone());
    TArray<FRoguePowerScrollMarker> Markers;Scrolls->GetMarkers(Markers);TestTrue(TEXT("Consumed rewards remove all their markers"),Markers.IsEmpty());
    Mode->AddExperience(FMath::CeilToInt(Mode->ExperienceForNext/.75));
    TestTrue(TEXT("Ordinary XP still opens an upgrade choice"),Mode->Phase==ERoguePhase::ChoosingBoon&&Divinity->GetChoiceSource()==ERogueChoiceSource::LevelUp);
    for(int32 Choice:Mode->BoonChoices)TestTrue(TEXT("Ordinary level cannot acquire another independent Power"),Divinity->GetCategory(Divinity->GetDefinitions()[Choice].Id)!=ERoguePowerCategory::Power||Mode->BoonRank(Choice)>0);
    Mode->ChooseBoon(0);TestEqual(TEXT("Level upgrade preserves six slots"),Divinity->GetAcquiredPowerCount(),6);
    const int64 PreviousReward=Scrolls->GetExplorationRewardId(0);
    Mode->EndRun(false);Mode->ReturnToPreparation();Mode->StartRun();
    TestTrue(TEXT("A new desert run resets all six rewards with fresh identities"),Mode->IsAshenDunes()&&Scrolls->GetRecordCount()==6&&Scrolls->GetCollectedCount()==0&&Scrolls->GetDefeatedEncounterCount()==0&&Scrolls->GetExplorationRewardId(0)!=PreviousReward);
    return true;
}
#endif
