#if WITH_DEV_AUTOMATION_TESTS
#include "RogueObolLedger.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RogueExpedition.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueObolTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode || !Hero || !Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->MaximumEnemies=0;Mode->RunDuration=100000.f;Mode->LootChance=Mode->EliteLootChance=0.f;
        Mode->HeartDropChance=Mode->MagnetDropChance=Mode->OdynLightningDropChance=0.f;
        Hero->SetActorLocation(FVector::ZeroVector);Hero->Stats.PickupRadiusMultiplier=1.f;
        return true;
    }
    void AdvanceCoins(float DeltaSeconds)
    {
        Mode->Obols->Tick(DeltaSeconds);
        TArray<ARoguePickup*> Coins;
        for(TActorIterator<ARoguePickup> It(World);It;++It)
            if(It->Kind==ERoguePickupKind::Obol && !It->IsActorBeingDestroyed())Coins.Add(*It);
        for(auto* Coin:Coins)Coin->Tick(DeltaSeconds);
    }
    ~FWorld()
    {
        if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueObolAccountingTest,"ProjectRogue.Obols.PhysicalCollectionExactAmountAndNoDuplicate",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueObolAccountingTest::RunTest(const FString& Parameters)
{
    RogueObolTests::FWorld F;if(!TestTrue(TEXT("Isolated coin world"),F.Initialize()))return false;
    auto* Ledger=F.Mode->Obols.Get();
    const int64 Id=F.Mode->SpawnObols(FVector(600,30,0),14);
    TestEqual(TEXT("Nearby awards coalesce without changing their total"),F.Mode->SpawnObols(FVector(610,35,0),50),Id);
    TestEqual(TEXT("A major enemy's two awards remain all sixty-four obols"),Ledger->GetOutstandingAmount(),int64(64));
    TestEqual(TEXT("Spawn does not credit currency"),F.Mode->RunObols,0);
    Ledger->RefreshPresentation();auto* Coin=Ledger->GetActor(Id);
    if(!TestNotNull(TEXT("Ledger presents a real coin"),Coin))return false;
    TestTrue(TEXT("Gold uses its own sprite and amount, not XP art"),Coin->Kind==ERoguePickupKind::Obol && Coin->ObolAmount==64 &&
        Coin->Sprite->SpriteName==TEXT("ObolCoin") && !Coin->IsUsingExperienceArt());
    auto* Profile=Coin->Sprite->GetAnimationProfile();
    if(!TestNotNull(TEXT("Coin has its imported spin animation"),Profile))return false;
    const FRogueAnimationFrame Layout=Profile->GetFrameLayout(Coin->Sprite->GetFrameIndex());
    const FVector Pivot=RogueWorldProjection::FrameCenterOffset((Layout.UVMin+Layout.UVMax)*.5,Layout.Anchor,
        Coin->Sprite->GetSpriteWidth()*Profile->Columns,Coin->Sprite->GetSpriteHeight()*Profile->Rows,1.f);
    TestTrue(TEXT("A newly spawned coin uses its authored foot pivot immediately"),Coin->Sprite->GetRelativeLocation().Equals(Pivot,.001));
    Coin->Tick(.1f);
    TestTrue(TEXT("Pickup ticking cannot replace the authored coin pivot with a bob"),Coin->Sprite->GetRelativeLocation().Equals(Pivot,.001));
    const int32 FirstFrame=Coin->Sprite->GetFrameIndex();
    Coin->Sprite->AdvanceAnimation(1.f/Profile->FindClip(ERogueAnimationState::Idle)->FramesPerSecond+.001f);
    TestTrue(TEXT("The spin visibly advances to a different frame"),Coin->Sprite->GetFrameIndex()!=FirstFrame);
    TestTrue(TEXT("Changing spin frames preserves the same ground pivot"),Coin->Sprite->GetRelativeLocation().Equals(Pivot,.001));
    Coin->Tick(.1f);
    TestTrue(TEXT("The next pickup tick leaves the new spin frame anchored"),Coin->Sprite->GetRelativeLocation().Equals(Pivot,.001));
    TestFalse(TEXT("Calling collection from outside pickup distance cannot pay"),Coin->TryCollect());
    const int32 XP=F.Mode->Experience;
    F.Hero->SetActorLocation(Coin->GetActorLocation()+FVector(38.1,0,0));
    TestFalse(TEXT("Collection boundary is enforced"),Coin->TryCollect());
    F.Hero->SetActorLocation(Coin->GetActorLocation()+FVector(37.9,0,0));
    F.Mode->Phase=ERoguePhase::Paused;
    TestFalse(TEXT("Paused collection cannot pay"),Coin->TryCollect());
    F.Mode->Phase=ERoguePhase::Playing;
    auto* Impostor=F.World->SpawnActor<ARoguePickup>(F.Hero->GetActorLocation(),FRotator::ZeroRotator);
    Impostor->InitializeObols(1000);Impostor->ObolRecordId=Id;
    TestFalse(TEXT("An unrelated actor cannot spend another coin's record"),Impostor->TryCollect());
    Impostor->ObolRecordId=0;
    TestFalse(TEXT("A coin without an award record cannot create currency"),Impostor->TryCollect());Impostor->Destroy();
    TestTrue(TEXT("Entering collection distance credits the exact recorded amount"),Coin->TryCollect());
    TestFalse(TEXT("Repeated collection is inert"),Coin->TryCollect());
    TestEqual(TEXT("Balance includes the award once"),F.Mode->RunObols,64);
    TestEqual(TEXT("Coins never award XP"),F.Mode->Experience,XP);
    TestEqual(TEXT("Collected record is removed"),Ledger->GetOutstandingAmount(),int64(0));
    TestEqual(TEXT("Zero or negative rewards create no drops"),F.Mode->SpawnObols(FVector::ZeroVector,-1),int64(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueObolStreamingTest,"ProjectRogue.Obols.BoundedPresentationCoalescingRebaseAndRestart",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueObolStreamingTest::RunTest(const FString& Parameters)
{
    RogueObolTests::FWorld F;if(!TestTrue(TEXT("Isolated streaming world"),F.Initialize()))return false;
    auto* Ledger=F.Mode->Obols.Get();F.Mode->MaximumObolPickups=16;
    int64 First=0;
    for(int32 I=0;I<2000;++I)
    {
        const int64 Id=F.Mode->SpawnObols(FVector(600+I%8,20+I%4,0),1);
        if(I==0)First=Id;
        if(Id!=First){AddError(TEXT("Dense awards must share one stable coin record"));return false;}
    }
    TestEqual(TEXT("Two thousand nearby awards use one large coin"),Ledger->GetRecordCount(),1);
    for(int32 X=-4;X<4;++X)for(int32 Y=-4;Y<4;++Y)F.Mode->SpawnObols(FVector(X*180+5,Y*180+5,0),3);
    const int64 Total=Ledger->GetOutstandingAmount();Ledger->RefreshPresentation();Ledger->RefreshPresentation();
    TestTrue(TEXT("Presentation remains capped below logical award count"),Ledger->GetActiveActorCount()<=16 && Ledger->GetRecordCount()>16);
    TestEqual(TEXT("Capping presentation never credits hidden value"),F.Mode->RunObols,0);
    F.Hero->SetActorLocation(FVector(100000,0,0));Ledger->RefreshPresentation();
    TestEqual(TEXT("Distant coin actors unload"),Ledger->GetActiveActorCount(),0);
    TestEqual(TEXT("Unloading preserves every obol"),Ledger->GetOutstandingAmount(),Total);
    F.Arena->RebaseIfNeeded();Ledger->RefreshPresentation();
    TestTrue(TEXT("Arena actually changed local origin"),F.Arena->LogicalOrigin!=FIntPoint::ZeroValue);
    TestTrue(TEXT("Logical coin location survives rebase"),Ledger->GetLogicalPosition(First).Equals(FVector(600,20,0),.01));
    const FVector Offset(double(F.Arena->LogicalOrigin.X)*ARogueArena::ChunkSize,double(F.Arena->LogicalOrigin.Y)*ARogueArena::ChunkSize,0);
    F.Hero->SetActorLocation(FVector(600,20,0)-Offset);Ledger->RefreshPresentation();
    auto* Returned=Ledger->GetActor(First);
    if(!TestNotNull(TEXT("Returning to the old ground recreates its large coin"),Returned))return false;
    TestTrue(TEXT("Restored art is placed at the correct local position"),Returned->GetActorLocation().Equals(FVector(600,20,0)-Offset,.01));
    Returned->Destroy();Ledger->RefreshPresentation();
    TestEqual(TEXT("Unexpected presentation loss preserves value and recreates the coin"),Ledger->GetOutstandingAmount(),Total);
    TestNotNull(TEXT("Destroyed actor is replaced without paying"),Ledger->GetActor(First));
    const FVector EngineShift(-3000,2100,0);
    for(TActorIterator<AActor> It(F.World);It;++It)if(*It!=F.Arena && !It->IsActorBeingDestroyed())It->ApplyWorldOffset(EngineShift,true);
    Ledger->RefreshPresentation();
    TestTrue(TEXT("A genuine world-origin shift preserves logical position too"),Ledger->GetLogicalPosition(First).Equals(FVector(600,20,0),.01));
    F.Mode->EndRun(false);F.Mode->ReturnToPreparation();F.Mode->StartRun();
    TestEqual(TEXT("Restart discards uncollected old-run currency"),Ledger->GetOutstandingAmount(),int64(0));
    const int64 NewId=F.Mode->SpawnObols(F.Hero->GetActorLocation()+FVector(200,0,0),7);
    TestTrue(TEXT("Old record IDs cannot alias the new run"),NewId>First && !Ledger->IsPending(First));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueObolMagnetVictoryTest,"ProjectRogue.Obols.MagnetFlightPauseAndFinalBossCollection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueObolMagnetVictoryTest::RunTest(const FString& Parameters)
{
    RogueObolTests::FWorld F;if(!TestTrue(TEXT("Isolated magnet world"),F.Initialize()))return false;
    F.Mode->MaximumObolPickups=16;int32 Expected=0;
    for(int32 I=0;I<90;++I){F.Mode->SpawnObols(FVector(8000+I*180,200,0),I+1);Expected+=I+1;}
    F.Mode->Expedition->SpawnExperience(FVector(60000,0,0),1);
    TestEqual(TEXT("Existing magnet still reports its XP shard count"),F.Mode->Expedition->ActivateMagnet(),1);
    F.Mode->Obols->RefreshPresentation();
    TestEqual(TEXT("A global magnet starts visible flight, not automatic payment"),F.Mode->RunObols,0);
    TestEqual(TEXT("Global magnet still respects the actor cap"),F.Mode->Obols->GetActiveActorCount(),16);
    ARoguePickup* Flying=nullptr;
    for(TActorIterator<ARoguePickup> It(F.World);It;++It)if(It->Kind==ERoguePickupKind::Obol&&!It->IsActorBeingDestroyed()){Flying=*It;break;}
    if(!TestNotNull(TEXT("Magnet presents physical coins from remote terrain"),Flying))return false;
    const FVector Before=Flying->GetActorLocation();F.Mode->Phase=ERoguePhase::ChoosingBoon;Flying->Tick(2.f);
    TestTrue(TEXT("Level choices freeze coin flight and payment"),Before.Equals(Flying->GetActorLocation())&&F.Mode->RunObols==0);
    F.Mode->Phase=ERoguePhase::Playing;
    for(int32 Step=0;Step<1200&&F.Mode->Obols->GetOutstandingAmount()>0;++Step)F.AdvanceCoins(1.f/60.f);
    TestEqual(TEXT("Every distant coin arrives once through bounded flight batches"),F.Mode->RunObols,Expected);
    TestEqual(TEXT("Collected batches leave no stranded logical currency"),F.Mode->Obols->GetOutstandingAmount(),int64(0));
    // Fresh run: a boss killed at long range must leave its 14+50 currency award
    // visible and collectible before the safe victory window can finish.
    F.Mode->EndRun(false);F.Mode->ReturnToPreparation();F.Mode->StartRun();F.Mode->MaximumEnemies=1;
    F.Hero->SetActorLocation(FVector::ZeroVector);
    F.Mode->SpawnObols(FVector(12000,0,0),9);
    const FVector BossPosition(16000,0,0);auto* Boss=F.Mode->SpawnEnemy(5,&BossPosition);
    if(!TestNotNull(TEXT("Final boss fixture"),Boss))return false;
    // Collection begins after a legitimate final phase, not by bypassing a
    // fresh Warden's mandatory phase patterns or the global enemy cap.
    Boss->WardenPhase=3;Boss->bWardenPhasePatternComplete=true;
    Boss->DefeatByOdynLightning();
    TestTrue(TEXT("Boss death opens physical collection with all seventy-three obols pending"),F.Mode->bVictoryPending&&F.Mode->RunObols==0&&F.Mode->Obols->GetOutstandingAmount()==73);
    F.Mode->Tick(4.f);
    TestTrue(TEXT("Expired timer cannot strand final coins"),F.Mode->bVictoryPending&&F.Mode->Phase==ERoguePhase::Playing);
    for(int32 Step=0;Step<1200&&F.Mode->bVictoryPending;++Step)
    {
        if(F.Mode->Phase==ERoguePhase::ChoosingBoon){F.Mode->ChooseBoon(0);continue;}
        F.Mode->Tick(1.f/60.f);
        TArray<ARoguePickup*> Pickups;for(TActorIterator<ARoguePickup> It(F.World);It;++It)if(!It->IsActorBeingDestroyed())Pickups.Add(*It);
        for(auto* Pickup:Pickups)Pickup->Tick(1.f/60.f);
    }
    TestTrue(TEXT("Victory completes after actual coin and final XP arrival"),F.Mode->Phase==ERoguePhase::Victory&&!F.Mode->bVictoryPending);
    TestEqual(TEXT("Final report includes only the collected coin amount"),F.Mode->RunReport->GetSummary().Obols,73);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueObolTimeRewardTest,"ProjectRogue.Obols.TimeRewardsDropDuringRunAndOnlyCollectedCurrencyBanks",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueObolTimeRewardTest::RunTest(const FString& Parameters)
{
    RogueObolTests::FWorld F;if(!TestTrue(TEXT("Isolated timed-reward world"),F.Initialize()))return false;
    const int32 BankBefore=F.Mode->Progression->Obols;
    F.Mode->Tick(29.9f);TestEqual(TEXT("No time coin before thirty seconds"),F.Mode->Obols->GetOutstandingAmount(),int64(0));
    F.Mode->Tick(.2f);TestEqual(TEXT("Thirty seconds produces one physical coin"),F.Mode->Obols->GetOutstandingAmount(),int64(1));
    TestEqual(TEXT("The clock itself cannot credit currency"),F.Mode->RunObols,0);
    F.Mode->Tick(0.f);TestEqual(TEXT("A repeated frame cannot duplicate a time reward"),F.Mode->Obols->GetOutstandingAmount(),int64(1));
    F.Mode->Phase=ERoguePhase::Paused;F.Mode->Tick(60.f);
    TestEqual(TEXT("Pause earns no time coins"),F.Mode->Obols->GetOutstandingAmount(),int64(1));F.Mode->Phase=ERoguePhase::Playing;
    for(int32 I=0;I<120&&F.Mode->Obols->GetOutstandingAmount()>0;++I)F.AdvanceCoins(1.f/60.f);
    TestEqual(TEXT("Timed reward can be collected like any coin"),F.Mode->RunObols,1);
    F.Mode->Tick(60.f);TestEqual(TEXT("A long frame preserves each crossed time milestone"),F.Mode->Obols->GetOutstandingAmount(),int64(2));
    F.Mode->SpawnObols(FVector(5000,0,0),30);
    F.Mode->EndRun(false);
    TestEqual(TEXT("Retreat banks collected currency only, without an end-time bonus"),F.Mode->Progression->Obols,BankBefore+1);
    TestEqual(TEXT("Report excludes uncollected time and enemy coins"),F.Mode->RunReport->GetSummary().Obols,1);
    F.Mode->EndRun(false);TestEqual(TEXT("Duplicate end cannot pay again"),F.Mode->Progression->Obols,BankBefore+1);
    return true;
}
#endif
