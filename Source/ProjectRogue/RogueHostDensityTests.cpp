#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEncounterDirector.h"
#include "RogueSanctuaryUpgrades.h"
#include "RogueProgression.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RoguePowerScrolls.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRestlessHostTest,"ProjectRogue.Sanctuary.RestlessHostPurchasePersistenceRefundAndLegacyDefault",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueRestlessHostTest::RunTest(const FString&)
{
    const FString Slot=TEXT("ProjectRogue_RestlessHostTest_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);
    P->SaveSlot=Slot;P->Obols=100000;
    TestTrue(TEXT("Existing catalog ranks save without a Restless Host record"),P->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    auto* OldShape=URogueProgression::CreateTransientProfile(GI);OldShape->SaveSlot=Slot;
    TestTrue(TEXT("A profile with no new rank record still loads"),OldShape->LoadProfile());
    TestEqual(TEXT("Missing Restless Host defaults to rank zero"),OldShape->GetDifficultySelectedRank(TEXT("RestlessHost")),0);
    TestEqual(TEXT("Missing rank leaves ordinary rate unchanged"),OldShape->GetDifficultyEffects().OrdinarySpawnRateMultiplier,1.f);
    const int32 Before=P->Obols;const float ExistingRarity=P->GetDifficultyEffects().EquipmentRarityWeightBonus;
    const int32 Prices[]={100,250,500,900,1400};int32 Spent=0;
    for(int32 Rank=1;Rank<=5;++Rank)
    {
        TestEqual(TEXT("Restless Host uses the health-difficulty price curve"),P->GetDifficultyPurchaseCost(TEXT("RestlessHost")),Prices[Rank-1]);
        TestTrue(TEXT("Restless Host rank purchase succeeds"),P->PurchaseDifficultyRank(TEXT("RestlessHost")));
        Spent+=Prices[Rank-1];TestEqual(TEXT("Purchase charges exactly the recorded price"),P->Obols,Before-Spent);
        const auto Effects=P->GetDifficultyEffects();
        TestTrue(TEXT("Spawn-rate ranks add ten percentage points"),FMath::IsNearlyEqual(Effects.OrdinarySpawnRateMultiplier,1.f+.1f*Rank,1.e-6f));
        TestTrue(TEXT("Each rank adds twelve equipment-rarity points"),FMath::IsNearlyEqual(Effects.EquipmentRarityWeightBonus,ExistingRarity+.12f*Rank));
        TestEqual(TEXT("Ordinary density never modifies elite cadence"),Effects.EliteFrequencyMultiplier,1.f);
        TestEqual(TEXT("Ordinary density never adds enemy projectiles"),Effects.ExtraProjectiles,0);
    }
    TestFalse(TEXT("A sixth rank is unavailable"),P->PurchaseDifficultyRank(TEXT("RestlessHost")));
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
    TestTrue(TEXT("Purchased ranks reload from their real save"),Reload->LoadProfile());
    TestEqual(TEXT("Maximum Restless Host rank persists"),Reload->GetDifficultySelectedRank(TEXT("RestlessHost")),5);
    for(int32 Rank=5;Rank>0;--Rank)
    {
        TestEqual(TEXT("Refund quotes each original paid price"),Reload->GetDifficultyRefundAmount(TEXT("RestlessHost")),Prices[Rank-1]);
        TestTrue(TEXT("Refund removes only the highest purchased rank"),Reload->RefundDifficultyRank(TEXT("RestlessHost")));
    }
    TestEqual(TEXT("Refunding all ranks returns their complete cost"),Reload->Obols,Before);
    TestEqual(TEXT("Refund restores the ordinary baseline"),Reload->GetDifficultyEffects().OrdinarySpawnRateMultiplier,1.f);
    TestEqual(TEXT("Unrelated health difficulty is preserved"),Reload->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
    TestFalse(TEXT("An exhausted rank cannot refund twice"),Reload->RefundDifficultyRank(TEXT("RestlessHost")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueHostDensityTest,"ProjectRogue.Encounters.HostDensityRampActualCapsSnapshotAndNoCatchup",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueHostDensityTest::RunTest(const FString&)
{
    for(float Difficulty:{1.f,1.1f,1.3f,1.5f})
    {
        for(float Time:{0.f,30.f,59.9f,60.f})
            TestEqual(TEXT("Every rank preserves the first real minute"),RogueEncounterDirector::OrdinaryDensityMultiplier(Time,Difficulty),1.f);
        float Previous=1.f;
        for(int32 Second=61;Second<=120;++Second)
        {
            const float Current=RogueEncounterDirector::OrdinaryDensityMultiplier(Second,Difficulty);
            TestTrue(TEXT("The second minute ramps smoothly and monotonically"),Current>=Previous&&Current-Previous<.051f);Previous=Current;
        }
        TestTrue(TEXT("After two minutes the new baseline and difficulty stack multiplicatively"),FMath::IsNearlyEqual(Previous,2.f*Difficulty));
    }
    // Golden cadence samples from the preceding director, independently of the new policy.
    for(float Time:{30.f,60.f,90.f,120.f,400.f,800.f,850.f})
    {
        const int32 Cycle=FMath::FloorToInt(Time/90.f);const float Within=FMath::Fmod(Time,90.f);
        FRandomStream Variation(static_cast<int32>(HashCombineFast(uint32(170218),uint32(Cycle+1))));
        if(Cycle>=6&&Variation.RandRange(0,3)==0)Variation.RandRange(0,4);
        float OldInterval=FMath::Lerp(.8f,.24f,Time/900.f)*FMath::Lerp(1.f,.92f,FMath::Clamp((Time-180.f)/720.f,0.f,1.f))*Variation.FRandRange(.94f,1.06f);
        if(Within<12.f&&Cycle>0)OldInterval*=1.6f;
        if(Within>=76.f)OldInterval=2.f;if(Time>=840.f)OldInterval=.20f;
        const auto Base=RogueEncounterDirector::Evaluate(Time,900.f,170218);
        const auto Hard=RogueEncounterDirector::Evaluate(Time,900.f,170218,1.5f);
        if(Time<=60.f)TestTrue(TEXT("Actual early cadence matches the previous director"),FMath::IsNearlyEqual(Base.SpawnInterval,OldInterval));
        if(Time>=120.f)
        {
            TestTrue(TEXT("Actual ordinary rate is doubled, including recovery and final surge"),FMath::IsNearlyEqual(Base.SpawnInterval,OldInterval*.5f));
            TestTrue(TEXT("Five ranks produce three times the previous ordinary rate"),FMath::IsNearlyEqual(Hard.SpawnInterval,OldInterval/3.f));
        }
        TestEqual(TEXT("Difficulty preserves formation identity"),int32(Hard.Formation),int32(Base.Formation));
        TestEqual(TEXT("Difficulty preserves bounded per-frame group size"),Hard.GroupSize,Base.GroupSize);
    }
    // Initialize the game instance's real world context so sanctuary transaction
    // guards resolve this active run. The automation flag prevents real profiles.
    auto* GI=NewObject<UGameInstance>(GEngine);
    const FString PreviousCommandLine=FCommandLine::Get();
    FCommandLine::Append(TEXT(" -RogueDifficultyAutomation"));
    GI->InitializeStandalone();FCommandLine::Set(*PreviousCommandLine);
    UWorld* World=GI->GetWorld();
    ON_SCOPE_EXIT {if(World)World->EndPlay(EEndPlayReason::Quit);GI->Shutdown();if(World){World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}};
    if(!TestNotNull(TEXT("Density fixture owns a real isolated game-instance world"),World))return false;
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* M=World->GetAuthGameMode<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();M->Hero=Hero;M->bArtPreview=true;
    for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
    M->Progression=URogueProgression::CreateTransientProfile(GI);auto* P=M->Progression.Get();P->Obols=100000;
    const auto Clear=[&](){const auto Enemies=M->Enemies;for(ARogueEnemy* E:Enemies)if(IsValid(E))E->Destroy();M->Enemies.Reset();};
    for(int32 Rank:{0,5})
    {
        M->Phase=ERoguePhase::Preparation;
        for(int32 R=0;R<Rank;++R)TestTrue(TEXT("Fixture buys actual difficulty ranks"),P->PurchaseDifficultyRank(TEXT("RestlessHost")));
        M->StartRun();Clear();M->bPowerEncounterScheduleActive=false;M->bMinibossEncounterStarted=true;M->NextEliteTime=100000.f;
        M->ShieldRingDelivered[0]=M->ShieldRingDelivered[1]=true; // Measure ambient density independently of scheduled rings.
        M->EncounterGraceUntil=0.f;M->RunTime=849.f;M->SpawnCountdown=0.f;
        const int32 Limit=Rank==0?360:540;
        TestEqual(TEXT("Descent captures the increased actual actor limit"),M->GetEnemyPopulationLimit(),Limit);
        for(int32 Wave=0;Wave<75;++Wave)M->TickEncounterDirector(.1f);
        TestEqual(TEXT("Real ambient waves can fill the expanded budget"),M->Enemies.Num(),Limit);
        TestNull(TEXT("Direct spawns cannot overflow the same population cap"),M->SpawnEnemy(0));
        Clear();M->SpawnCountdown=0.f;M->TickEncounterDirector(30.f);
        TestEqual(TEXT("A long hitch emits one bounded wave, not missed-wave catch-up"),M->Enemies.Num(),8);
        M->TickEncounterDirector(.00001f);
        TestEqual(TEXT("A hitch stores no missed-wave debt for the next frame"),M->Enemies.Num(),8);
        Clear();M->SpawnCountdown=0.f;int32 WaveCount=0;
        for(int32 Frame=0;Frame<120;++Frame)
        {
            M->TickEncounterDirector(1.f/60.f);
            if(!M->Enemies.IsEmpty()){TestEqual(TEXT("Cadence samples keep one bounded final-surge wave"),M->Enemies.Num(),8);++WaveCount;Clear();}
        }
        const float AuthoredInterval=RogueEncounterDirector::Evaluate(M->RunTime,M->RunDuration,170218,Rank==0?1.f:1.5f).SpawnInterval;
        const int32 ExpectedWaves=FMath::RoundToInt(2.f/AuthoredInterval);
        TestTrue(TEXT("Subframe carry preserves authored 60fps rate without rounding away density"),FMath::Abs(WaveCount-ExpectedWaves)<=1);
        TestFalse(TEXT("An active run cannot refund its snapshotted density"),P->RefundDifficultyRank(TEXT("RestlessHost")));
        if(Rank==5)
        {
            Clear();M->Expedition->BeginEncounter(FIntPoint(97,97),ERogueWorldSite::SurvivalTrial,Hero->GetActorLocation());
            TestTrue(TEXT("Maximum-density fixture enters a real trial"),M->Expedition->HasActiveEncounter());
            for(int32 Wave=0;Wave<75;++Wave){M->SpawnCountdown=0.f;M->TickEncounterDirector(.1f);}
            TestEqual(TEXT("Maximum difficulty retains the trial crowd cap"),M->Enemies.Num(),55);
            M->Expedition->FinishEncounter(false);Clear();M->bTrialWasActive=false;M->EncounterGraceUntil=0.f;
            M->Miniboss=M->SpawnEnemy(12);
            TestNotNull(TEXT("Maximum-density fixture has a real miniboss"),M->Miniboss.Get());
            for(int32 Wave=0;Wave<40;++Wave){M->SpawnCountdown=0.f;M->TickEncounterDirector(.1f);}
            TestEqual(TEXT("Maximum difficulty retains the miniboss crowd cap"),M->Enemies.Num(),32);
            M->Miniboss=nullptr;Clear();M->Boss=M->SpawnEnemy(5);M->bBossSpawned=true;
            for(int32 Wave=0;Wave<35;++Wave){M->SpawnCountdown=0.f;M->TickEncounterDirector(.1f);}
            TestEqual(TEXT("Maximum difficulty retains the Warden crowd cap"),M->Enemies.Num(),24);
            M->Boss=nullptr;M->bBossSpawned=false;Clear();
            M->Phase=ERoguePhase::Preparation;TestTrue(TEXT("Sanctuary permits the next-run refund"),P->RefundDifficultyRank(TEXT("RestlessHost")));
            TestEqual(TEXT("Editing next-run difficulty cannot mutate the captured cap"),M->GetEnemyPopulationLimit(),540);
            M->StartRun();TestEqual(TEXT("A new descent captures the refunded rank"),M->GetEnemyPopulationLimit(),504);
        }
    }
    TestEqual(TEXT("Only the original four encounters can award a scheduled scroll"),RogueEncounterDirector::PowerEncounterCount,4);
    for(int32 I=0;I<4;++I)
        TestEqual(TEXT("Density preserves designated elite arrival times"),RogueEncounterDirector::PowerEncounterTime(I,900.f),TArray<float>{90.f,300.f,450.f,630.f}[I]);
    return true;
}
#endif
