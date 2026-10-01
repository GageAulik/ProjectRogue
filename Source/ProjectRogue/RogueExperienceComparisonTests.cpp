#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueExpedition.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueMaps.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace RogueExperienceComparison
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
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->ActiveMapId=RogueMaps::Causeway();Arena->SetExpeditionMap(RogueMaps::Causeway());Arena->SetSanctuary(false);
        Mode->MaximumEnemies=0;Mode->MaximumExperiencePickups=256;Hero->SetActorLocation(FVector::ZeroVector);
        Mode->Expedition->Reset();return true;
    }
    ~FWorld()
    {if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
double Percentile(TArray<double> Values,double Fraction)
{Values.Sort();return Values.IsEmpty()?0.:Values[FMath::Clamp(FMath::CeilToInt(Fraction*Values.Num())-1,0,Values.Num()-1)];}
int32 LivingExperienceActors(UWorld* World)
{
    int32 Count=0;for(TActorIterator<ARoguePickup> It(World);It;++It)
        if(!It->IsActorBeingDestroyed()&&It->Kind==ERoguePickupKind::Experience)++Count;
    return Count;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueExperienceComparisonTest,"ProjectRogue.Causeway.Experience.NativeConsolidationWorkloadComparison",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueExperienceComparisonTest::RunTest(const FString& Parameters)
{
    constexpr int32 Seed=20031001,Cap=256,Warmups=8,Samples=64;
    auto Report=MakeShared<FJsonObject>();Report->SetStringField(TEXT("test"),TEXT("ProjectRogue.Causeway.Experience.NativeConsolidationWorkloadComparison"));
    Report->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());Report->SetNumberField(TEXT("seed"),Seed);
    Report->SetStringField(TEXT("scope"),TEXT("Native CPU ledger/presentation-refresh workload; no simulated actor ticks, pickup flights, rendering or GPU/FPS measurement."));
    Report->SetStringField(TEXT("comparison"),TEXT("Both cases use the current ledger, spatial index, actor pool and presentation code. Disabled skips only consolidation via a development-only diagnostic switch; it is not a historical binary or full historical implementation."));
    Report->SetStringField(TEXT("limitations"),TEXT("One sequential pass per case with prewarmed assets and 64 samples. Other desktop/editor workloads are uncontrolled. Timings describe this fixture only and are not a frame-rate claim."));
    Report->SetStringField(TEXT("workload"),TEXT("Stationary hero at logical origin; identical seeded unclaimed drops inside x[-1400,1400], y[-700,700]; raw amounts 1..10. Spawn and steady refresh are measured separately. Actor bound includes idle pooled actors. Conservation checks outstanding raw XP before any credit scaling."));
    Report->SetNumberField(TEXT("actorCap"),Cap);Report->SetNumberField(TEXT("refreshWarmups"),Warmups);Report->SetNumberField(TEXT("refreshSamples"),Samples);
    TArray<TSharedPtr<FJsonValue>> Cases;bool AllPassed=true;
    for(int32 Count:{1000,10000})for(int32 Pass=0;Pass<2;++Pass)
    {
        const bool Enabled=Count==1000?Pass==0:Pass==1; // Reverse pair order to avoid always favoring one cache order.
        RogueExperienceComparison::FWorld F;
        if(!TestTrue(TEXT("Native XP comparison uses an isolated world"),F.Initialize()))return false;
        auto* E=F.Mode->Expedition.Get();
        // Prime the exact production material path outside timing and discard
        // the records/actors. Both variants then begin with an empty ledger.
        E->SpawnExperience({1200,0,0},10);E->RefreshExperienceForAudit();E->Reset();
        E->SetExperienceConsolidationEnabledForAudit(Enabled);
        FRandomStream Random(Seed);TArray<FVector> Positions;TArray<int64> Amounts;Positions.Reserve(Count);Amounts.Reserve(Count);
        int64 Expected=0;
        for(int32 I=0;I<Count;++I)
        {Positions.Add({Random.FRandRange(-1400.f,1400.f),Random.FRandRange(-700.f,700.f),0});Amounts.Add(1+I%10);Expected+=Amounts.Last();}
        const double SpawnStart=FPlatformTime::Seconds();
        for(int32 I=0;I<Count;++I)E->SpawnExperience(Positions[I],Amounts[I]);
        const double SpawnMilliseconds=(FPlatformTime::Seconds()-SpawnStart)*1000.;
        const int32 RecordsAfterSpawn=E->GetExperienceRecordCount();
        bool Conserved=E->GetOutstandingExperience()==Expected;int32 PeakActors=0,PeakActive=0;
        const auto CheckPresentation=[&]()
        {
            PeakActive=FMath::Max(PeakActive,E->GetActiveShardCount());
            PeakActors=FMath::Max(PeakActors,RogueExperienceComparison::LivingExperienceActors(F.World));
            Conserved&=E->GetOutstandingExperience()==Expected&&E->GetCollectedShardCount()==0;
        };
        for(int32 I=0;I<Warmups;++I){E->RefreshExperienceForAudit();CheckPresentation();}
        const auto WorkBefore=E->GetExperienceDiagnostics();TArray<double> Times;Times.Reserve(Samples);
        for(int32 I=0;I<Samples;++I)
        {
            const double Start=FPlatformTime::Seconds();E->RefreshExperienceForAudit();Times.Add((FPlatformTime::Seconds()-Start)*1000.);
            CheckPresentation();
        }
        const auto Work=E->GetExperienceDiagnostics();
        const bool Bounded=PeakActors<=Cap&&PeakActive<=Cap&&Work.MaxCandidateChecksPerSearch<=URogueExpedition::ExperienceMergeCandidateBudget&&
            Work.MaxSeedsPerRefresh<=URogueExpedition::ExperienceMergeSeedBudget;
        const bool CorrectMode=Enabled?Work.Merges>0&&E->GetExperienceRecordCount()<Count:Work.Merges==0&&E->GetExperienceRecordCount()==Count;
        TestTrue(TEXT("Enabled and disabled cases preserve every raw XP unit"),Conserved);
        TestTrue(TEXT("Active plus pooled experience actors stay within 256 and merge work obeys its budgets"),Bounded);
        TestTrue(TEXT("The diagnostic toggle changes compaction only"),CorrectMode);
        AllPassed&=Conserved&&Bounded&&CorrectMode;
        auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("drops"),Count);Row->SetBoolField(TEXT("consolidationEnabled"),Enabled);
        Row->SetNumberField(TEXT("expectedRawXP"),double(Expected));Row->SetNumberField(TEXT("remainingRawXP"),double(E->GetOutstandingExperience()));
        Row->SetBoolField(TEXT("conservationPassed"),Conserved);Row->SetBoolField(TEXT("boundsPassed"),Bounded);
        Row->SetNumberField(TEXT("spawnMilliseconds"),SpawnMilliseconds);Row->SetNumberField(TEXT("recordsAfterSpawn"),RecordsAfterSpawn);
        Row->SetNumberField(TEXT("recordsAfterRefresh"),E->GetExperienceRecordCount());Row->SetNumberField(TEXT("peakActiveActors"),PeakActive);
        Row->SetNumberField(TEXT("peakActiveAndPooledActors"),PeakActors);Row->SetNumberField(TEXT("actorsCreated"),Work.ActorsCreated);
        Row->SetNumberField(TEXT("actorsReused"),Work.ActorsReused);Row->SetNumberField(TEXT("actorsReleased"),Work.ActorsReleased);
        Row->SetNumberField(TEXT("refreshMedianMilliseconds"),RogueExperienceComparison::Percentile(Times,.5));
        Row->SetNumberField(TEXT("refreshP95Milliseconds"),RogueExperienceComparison::Percentile(Times,.95));
        Row->SetNumberField(TEXT("totalMerges"),double(Work.Merges));Row->SetNumberField(TEXT("totalSearches"),double(Work.Searches));
        Row->SetNumberField(TEXT("totalCandidateChecks"),double(Work.CandidateChecks));
        Row->SetNumberField(TEXT("sampledRefreshMerges"),double(Work.Merges-WorkBefore.Merges));
        Row->SetNumberField(TEXT("sampledRefreshCandidateChecks"),double(Work.CandidateChecks-WorkBefore.CandidateChecks));
        Row->SetNumberField(TEXT("maximumCandidateChecksPerSearch"),Work.MaxCandidateChecksPerSearch);
        Row->SetNumberField(TEXT("maximumSeedsPerRefresh"),Work.MaxSeedsPerRefresh);
        TArray<TSharedPtr<FJsonValue>> RawTimes;for(double Time:Times)RawTimes.Add(MakeShared<FJsonValueNumber>(Time));
        Row->SetArrayField(TEXT("refreshMilliseconds"),RawTimes);Cases.Add(MakeShared<FJsonValueObject>(Row));
        AddInfo(FString::Printf(TEXT("XP %d compaction=%s: %d records, %.3fms median / %.3fms p95, %d actors, conserved=%s"),
            Count,Enabled?TEXT("on"):TEXT("off"),E->GetExperienceRecordCount(),RogueExperienceComparison::Percentile(Times,.5),
            RogueExperienceComparison::Percentile(Times,.95),PeakActors,Conserved?TEXT("yes"):TEXT("no")));
    }
    Report->SetArrayField(TEXT("cases"),Cases);Report->SetBoolField(TEXT("passed"),AllPassed);
    const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Validation/MourningCauseway"));
    IFileManager::Get().MakeDirectory(*Directory,true);FString JSON;
    FJsonSerializer::Serialize(Report,TJsonWriterFactory<>::Create(&JSON));
    TestTrue(TEXT("Native XP comparison evidence is written"),FFileHelper::SaveStringToFile(JSON,*(Directory/TEXT("XPComparison.json"))));
    return AllPassed;
}
#endif
