#if WITH_DEV_AUTOMATION_TESTS

#include "RogueExperience.h"
#include "RogueExpedition.h"
#include "RogueArena.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include <limits>

namespace RogueExperienceTests
{
// Authority world with an in-memory profile. Never initializes or modifies a player's save slot.
struct FFixture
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
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        auto* Profile=NewObject<URogueProgression>(Instance);Profile->Equipped.Init(FGuid(),URogueProgression::GetEquipmentSlotCount());
        Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());Mode->Progression=Profile;Mode->Hero=Hero;Mode->LootChance=0;
        Hero->SetActorLocation(FVector(0,230,0));Hero->ResetForRun();Mode->StartRun();
        Mode->MaximumExperiencePickups=32;Mode->ExperienceForNext=MAX_int32;Hero->Stats.ExperienceMultiplier=1.f;
        return true;
    }
    ARoguePickup* Actor(int64 Id) const
    {
        for(TActorIterator<ARoguePickup> It(World);It;++It)
            if(!It->IsActorBeingDestroyed()&&!It->IsConsumed()&&It->ExperienceRecordId==Id)return *It;
        return nullptr;
    }
    ~FFixture()
    {
        if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperienceTerrainTest,"ProjectRogue.Experience.NoConsolidationThroughObstacles",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperienceTerrainTest::RunTest(const FString& Parameters)
{
    RogueExperienceTests::FFixture F;if(!TestTrue(TEXT("XP terrain fixture"),F.Initialize()))return false;
    auto* Ledger=F.Mode->Expedition.Get();F.Arena->bSanctuary=true;F.Arena->SanctuaryBlockers.Reset();
    F.Arena->SanctuaryBlockers.Add({FVector2D(400,230),24.f});
    const FVector Left(350,230,0),Right(450,230,0);
    const auto Populate=[&]()
    {
        for(int32 I=0;I<31;++I)Ledger->SpawnExperience(Left,1,true);
        Ledger->SpawnExperience(Left,8);Ledger->SpawnExperience(Right,25);
    };
    Populate();Ledger->RefreshPresentation();
    TestEqual(TEXT("Overload across a blocker stays as separate logical rewards"),Ledger->GetExperienceRecordCount(),33);
    TestEqual(TEXT("Blocked merging does not lose raw XP"),Ledger->GetOutstandingExperience(),int64(64));
    TestEqual(TEXT("Blocked excess still respects the visible actor cap"),Ledger->GetActiveShardCount(),32);
    Ledger->Reset();F.Arena->SanctuaryBlockers.Reset();Populate();Ledger->RefreshPresentation();
    TestEqual(TEXT("The same reachable pair merges after the obstruction is removed"),Ledger->GetExperienceRecordCount(),32);
    TestEqual(TEXT("Reachable consolidation conserves raw XP"),Ledger->GetOutstandingExperience(),int64(64));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperience64Test,"ProjectRogue.Experience.FullWidthCreditsAndThresholds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperience64Test::RunTest(const FString& Parameters)
{
    int64 Whole=0;double Fraction=0;
    TestTrue(TEXT("Five-billion raw credit is representable"),RogueExperience::TryScaleCredit(5000000000LL,.75,0,Whole,Fraction));
    TestEqual(TEXT("Run reduction is applied once above int32"),Whole,3750000000LL);
    TestTrue(TEXT("Full signed raw width remains valid"),RogueExperience::TryScaleCredit(MAX_int64,.75,0,Whole,Fraction));
    TestEqual(TEXT("Scaling keeps low raw bits above double's exact integer range"),Whole,(MAX_int64/4)*3+2);
    TestEqual(TEXT("Full-width fraction is retained"),Fraction,.25);
    TestTrue(TEXT("Identity scaling preserves MAX_int64"),RogueExperience::TryScaleCredit(MAX_int64,1,0,Whole,Fraction));
    TestEqual(TEXT("No float conversion truncates the raw integer"),Whole,int64(MAX_int64));
    TestFalse(TEXT("Unrepresentable scaled credit is rejected"),RogueExperience::TryScaleCredit(MAX_int64,2,0,Whole,Fraction));
    TestFalse(TEXT("Non-finite scaling is rejected"),RogueExperience::TryScaleCredit(1,std::numeric_limits<double>::infinity(),0,Whole,Fraction));
    int64 Separate=0;double Carry=0;
    for(int32 I=0;I<1600;++I){int64 Award=0;double Next=0;RogueExperience::TryScaleCredit(1,.75*1.0025,Carry,Award,Next);Separate+=Award;Carry=Next;}
    TestEqual(TEXT("Quarter-percent achievement bonus and fractional one-point rewards are preserved"),Separate,int64(1203));
    for(int32 I=0;I<RogueExperience::TierCount;++I)
    {
        const int64 Amount=RogueExperience::GetTiers()[I].Amount;
        TestEqual(TEXT("Every appearance threshold is inclusive"),RogueExperience::TierIndexForAmount(Amount),I);
        if(I)TestEqual(TEXT("One below threshold keeps previous appearance"),RogueExperience::TierIndexForAmount(Amount-1),I-1);
    }
    TestEqual(TEXT("Above-red payload remains exact with top-tier appearance"),RogueExperience::TierIndexForAmount(MAX_int64),4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperienceLedgerTest,"ProjectRogue.Experience.OverloadConservationProtectionAndPool",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperienceLedgerTest::RunTest(const FString& Parameters)
{
    RogueExperienceTests::FFixture F;if(!TestTrue(TEXT("XP authority fixture"),F.Initialize()))return false;
    auto* Ledger=F.Mode->Expedition.Get();const FVector Drop(650,230,0);
    for(int32 I=0;I<32;++I)Ledger->SpawnExperience(Drop,1);
    Ledger->RefreshPresentation();
    TestEqual(TEXT("Below and at budget crystals do not merge"),Ledger->GetExperienceDiagnostics().Merges,int64(0));
    TestEqual(TEXT("Full normal field remains visible"),Ledger->GetActiveShardCount(),32);
    const int64 Combined=Ledger->SpawnExperience(Drop,74);
    Ledger->RefreshPresentation();
    TestEqual(TEXT("A single excess drop causes exactly one merge"),Ledger->GetExperienceDiagnostics().Merges,int64(1));
    TestEqual(TEXT("Consolidation stops at the normal population"),Ledger->GetExperienceRecordCount(),32);
    TestEqual(TEXT("The full field stays populated after overload"),Ledger->GetActiveShardCount(),32);
    TestEqual(TEXT("Raw payload is summed rather than rounded to a tier"),Ledger->GetOutstandingExperience(),int64(106));
    auto* Crystal=F.Actor(Combined);
    if(!TestNotNull(TEXT("The new surviving ID is visible"),Crystal))return false;
    TestEqual(TEXT("Existing crimson art represents the combined 75 payload"),Crystal->ExperienceTier,4);
    TestEqual(TEXT("Combined actor has exact payload"),Crystal->ExperienceAmount,int64(75));
    TestTrue(TEXT("Donor presentation is reused"),Ledger->GetExperienceDiagnostics().ActorsReused>0);
    TestEqual(TEXT("Pooling avoids new actor allocation on overload"),Ledger->GetExperienceDiagnostics().ActorsCreated,32);
    TArray<FRogueMinimapMarker> Markers;Ledger->QueryMinimap(Drop,1000,Markers,160);
    int64 MinimapAmount=0;for(const auto& M:Markers)if(M.Kind==ERogueMinimapKind::Experience)MinimapAmount+=M.Amount;
    TestEqual(TEXT("Atomic minimap accounting preserves the exact sum"),MinimapAmount,Ledger->GetOutstandingExperience());
    TestTrue(TEXT("Real collection consumes the combined record"),Crystal->TryCollect());
    TestFalse(TEXT("A pooled actor cannot collect again"),Crystal->TryCollect());
    TestFalse(TEXT("A collected ID cannot credit twice"),Ledger->CollectExperience(Combined));
    TestEqual(TEXT("Combined arrival preserves original source-drop statistics"),Ledger->GetCollectedShardCount(),int64(2));
    TestEqual(TEXT("Combined collection applies the run reduction once"),F.Mode->Experience,int64(56));
    const int64 Follow=Ledger->SpawnExperience(Drop,1);Ledger->RefreshPresentation();
    TestTrue(TEXT("Fractional remainder combines with later arrivals"),Ledger->CollectExperience(Follow));
    TestEqual(TEXT("75+1 raw XP produces 57 credited XP"),F.Mode->Experience,int64(57));

    Ledger->Reset();F.Mode->Experience=0;
    const int64 Protected=Ledger->SpawnExperience(Drop,75,true);
    for(int32 I=0;I<31;++I)Ledger->SpawnExperience(Drop,1);
    Ledger->RefreshPresentation();
    auto* BossCrystal=F.Actor(Protected);
    for(int32 I=0;I<100;++I)Ledger->SpawnExperience(Drop,1);
    TestTrue(TEXT("Boss ID survives neighboring overload"),Ledger->IsExperiencePending(Protected));
    TestTrue(TEXT("Boss reward is never absorbed or enlarged"),BossCrystal&&BossCrystal->ExperienceAmount==75);
    const int32 BeforeMagnet=Ledger->GetExperienceRecordCount();Ledger->ActivateMagnet();
    const int64 MergesBefore=Ledger->GetExperienceDiagnostics().Merges;
    const int64 Future=Ledger->SpawnExperience(Drop,8);
    Ledger->RefreshPresentation();
    TestEqual(TEXT("In-flight magnet rewards cannot be consolidated"),Ledger->GetExperienceDiagnostics().Merges,MergesBefore);
    TestEqual(TEXT("A new drop does not join an earlier magnet"),Ledger->GetMagnetPendingCount(),BeforeMagnet);
    TestTrue(TEXT("Overflow after magnet retains the future ID"),Ledger->IsExperiencePending(Future));
    const int64 BeforePause=Ledger->GetOutstandingExperience();F.Mode->TogglePause();
    TestFalse(TEXT("Pause prevents physical collection"),Ledger->CollectExperience(Protected));
    TestEqual(TEXT("Pause does not debit XP"),Ledger->GetOutstandingExperience(),BeforePause);F.Mode->TogglePause();
    Ledger->Reset();
    TestEqual(TEXT("Reset empties exact XP bank"),Ledger->GetOutstandingExperience(),int64(0));
    TestEqual(TEXT("Reset empties active presentations"),Ledger->GetActiveShardCount(),0);
    TestEqual(TEXT("Reset clears consolidation diagnostics"),Ledger->GetExperienceDiagnostics().Merges,int64(0));
    if(BossCrystal)TestFalse(TEXT("A retired actor cannot consume a recycled next-run ID"),BossCrystal->TryCollect());
    // A local pickup-radius flight is protected just like a global magnet, even across new drops.
    const FVector LocalDrop=F.Hero->GetActorLocation()+FVector(100,0,0);
    const int64 LocalFlight=Ledger->SpawnExperience(LocalDrop,25);
    TestTrue(TEXT("XP IDs never repeat after a run reset"),LocalFlight>Future);
    TestFalse(TEXT("A stale prior-run numeric callback cannot claim new XP"),Ledger->CollectExperience(Protected));
    TestEqual(TEXT("Stale callbacks leave the new run's reward intact"),Ledger->GetOutstandingExperience(),int64(25));
    for(int32 I=0;I<31;++I)Ledger->SpawnExperience(LocalDrop,1);
    Ledger->RefreshPresentation();auto* LocalActor=F.Actor(LocalFlight);
    if(TestNotNull(TEXT("Local flight presentation exists"),LocalActor))
    {
        LocalActor->Tick(0.f);
        TestTrue(TEXT("Pickup radius has started a local flight"),LocalActor->IsAttracted()&&!LocalActor->IsGloballyAttracted());
        for(int32 I=0;I<40;++I)Ledger->SpawnExperience(LocalDrop,1);
        Ledger->RefreshPresentation();
        TestTrue(TEXT("Local flight ID remains pending through overload"),Ledger->IsExperiencePending(LocalFlight));
        TestTrue(TEXT("Local flight actor and payload remain intact"),F.Actor(LocalFlight)==LocalActor&&LocalActor->ExperienceAmount==25);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperienceStressTest,"ProjectRogue.Experience.BoundedSpatialWorkTravelAndOverflow",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperienceStressTest::RunTest(const FString& Parameters)
{
    RogueExperienceTests::FFixture F;if(!TestTrue(TEXT("XP stress fixture"),F.Initialize()))return false;
    auto* Ledger=F.Mode->Expedition.Get();int64 Expected=0;
    for(int32 I=0;I<5000;++I){const int64 Amount=RogueExperience::GetTiers()[I%5].Amount;Expected+=Amount;Ledger->SpawnExperience(FVector(650+I%5,230+I%7,0),Amount);}
    Ledger->RefreshPresentation();
    const auto Stats=Ledger->GetExperienceDiagnostics();
    TestEqual(TEXT("Stress consolidates exactly the excess population"),Stats.Merges,int64(5000-32));
    TestEqual(TEXT("Stress retains all raw XP"),Ledger->GetOutstandingExperience(),Expected);
    TestEqual(TEXT("Stress still displays the full normal field"),Ledger->GetActiveShardCount(),32);
    TestTrue(TEXT("Every merge lookup stays within the measured candidate budget"),Stats.MaxCandidateChecksPerSearch<=URogueExpedition::ExperienceMergeCandidateBudget);
    TestTrue(TEXT("Total search work is linear in overflow arrivals"),Stats.CandidateChecks<=Stats.Searches*URogueExpedition::ExperienceMergeCandidateBudget);
    TestTrue(TEXT("Refresh seed work stays bounded"),Stats.MaxSeedsPerRefresh<=URogueExpedition::ExperienceMergeSeedBudget);
    F.Hero->SetActorLocation(FVector(26000,27000,0));F.Arena->RefreshStreaming(F.Hero->GetActorLocation(),true);F.Arena->RebaseIfNeeded();Ledger->RefreshPresentation();
    TestEqual(TEXT("Rebase preserves summed payloads"),Ledger->GetOutstandingExperience(),Expected);
    TestEqual(TEXT("Distant idle actors return to the pool"),Ledger->GetActiveShardCount(),0);
    for(int32 I=0;I<32;++I)Ledger->SpawnExperience(F.Hero->GetActorLocation()+FVector(650+I,0,0),1);
    Ledger->RefreshPresentation();
    TestEqual(TEXT("Remote overflow cannot shrink a new local field below its normal cap"),Ledger->GetActiveShardCount(),32);
    TestEqual(TEXT("Travel reuses presentations instead of spawning another pool"),Ledger->GetExperienceDiagnostics().ActorsCreated,32);
    TestEqual(TEXT("Travel cannot discard remote XP"),Ledger->GetOutstandingExperience(),Expected+32);
    // A burst can happen after the hero moves but before the next .08s presentation refresh.
    F.Hero->SetActorLocation(F.Hero->GetActorLocation()+FVector(8000,0,0));
    for(int32 I=0;I<32;++I)Ledger->SpawnExperience(F.Hero->GetActorLocation()+FVector(650+I,0,0),1);
    Ledger->RefreshPresentation();
    TestEqual(TEXT("A stale local count cannot collapse a fresh field before refresh"),Ledger->GetActiveShardCount(),32);
    TestEqual(TEXT("Movement-boundary bursts preserve exact outstanding XP"),Ledger->GetOutstandingExperience(),Expected+64);
    Ledger->Reset();
    TestTrue(TEXT("The largest raw payload can be stored"),Ledger->SpawnExperience(FVector(650,230,0),MAX_int64)>0);
    TestEqual(TEXT("Unrepresentable ledger total is explicitly rejected"),Ledger->SpawnExperience(FVector(650,230,0),1),int64(0));
    TestEqual(TEXT("Rejected input cannot mutate the accepted ledger"),Ledger->GetOutstandingExperience(),int64(MAX_int64));
    TestEqual(TEXT("Rejected input is observable in diagnostics"),Ledger->GetExperienceDiagnostics().RejectedAmounts,int64(1));
    Ledger->Reset();F.Mode->Experience=MAX_int64-1;
    const int64 Overflow=Ledger->SpawnExperience(FVector(650,230,0),4);
    TestFalse(TEXT("Credit overflow cannot consume a crystal"),Ledger->CollectExperience(Overflow));
    TestTrue(TEXT("Unpaid overflow reward remains pending"),Ledger->IsExperiencePending(Overflow));
    TestEqual(TEXT("Unpaid reward remains in exact accounting"),Ledger->GetOutstandingExperience(),int64(4));
    F.Mode->Experience=0;TestTrue(TEXT("Collection resumes when the bank has capacity"),Ledger->CollectExperience(Overflow));
    TestEqual(TEXT("Retried credit is awarded once"),F.Mode->Experience,int64(3));
    AddInfo(FString::Printf(TEXT("5000-drop measured work: merges=%lld searches=%lld checks=%lld max/search=%d max seeds/refresh=%d actors=%d"),Stats.Merges,Stats.Searches,Stats.CandidateChecks,Stats.MaxCandidateChecksPerSearch,Stats.MaxSeedsPerRefresh,Stats.ActorsCreated));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperienceLevelBankTest,"ProjectRogue.Experience.LargeCreditLevelPauseAndBoundedFallback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperienceLevelBankTest::RunTest(const FString& Parameters)
{
    RogueExperienceTests::FFixture F;if(!TestTrue(TEXT("Large-credit level fixture"),F.Initialize()))return false;
    F.Mode->ExperienceForNext=6;
    const int64 BeforeCharacterXP=F.Mode->CalculateRunCharacterExperience(false);
    F.Mode->AddExperience(5000000000LL);
    TestEqual(TEXT("A huge legitimate credit opens just one level-choice pause"),F.Mode->Level,2);
    TestEqual(TEXT("Level choice retains the entire 64-bit remainder"),F.Mode->Experience,3750000000LL-6);
    TestTrue(TEXT("Choosing boon pauses XP processing"),F.Mode->Phase==ERoguePhase::ChoosingBoon);
    const int64 Banked=F.Mode->Experience;F.Mode->Tick(.1f);
    TestEqual(TEXT("Paused levels retain their bank"),F.Mode->Experience,Banked);
    TestEqual(TEXT("Run crystal credit never grants permanent character XP"),F.Mode->CalculateRunCharacterExperience(false),BeforeCharacterXP);
    // Isolate the no-choice path without relying on randomly generated upgrade availability.
    F.Mode->Phase=ERoguePhase::Playing;F.Mode->Divinity=nullptr;F.Mode->BoonChoices.Reset();
    F.Mode->Experience=0;F.Mode->Level=1;F.Mode->ExperienceForNext=6;
    F.Mode->AddExperience(5000000000LL);
    TestEqual(TEXT("Empty-choice fallback performs at most 16 levels per call"),F.Mode->Level,17);
    TestEqual(TEXT("Fallback stores the entire unspent bank"),F.Mode->Experience,3750000000LL-366);
    F.Mode->Tick(0.f);
    TestEqual(TEXT("The next playing tick resumes only another bounded batch"),F.Mode->Level,33);
    const int64 Consumed=int64(F.Mode->Level)*F.Mode->Level+5LL*F.Mode->Level-8;
    TestEqual(TEXT("Fallback continuation neither reapplies multipliers nor loses banked XP"),F.Mode->Experience+Consumed,3750000000LL);
    return true;
}

#endif
