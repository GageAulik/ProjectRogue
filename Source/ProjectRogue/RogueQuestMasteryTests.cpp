#if WITH_DEV_AUTOMATION_TESTS
#include "RogueQuests.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/ScopeExit.h"
#include "Misc/AutomationTest.h"

namespace RogueQuestMasteryTests
{
FRogueQuestRunSnapshot Run()
{
    FRogueQuestRunSnapshot S;S.RunId=FGuid::NewGuid();S.MapId=TEXT("ShoresOfStyx");S.CharacterId=TEXT("Hecate");S.bHasMasteryTelemetry=true;return S;
}
void Damage(FRogueQuestRunSnapshot& S,FName Source,int64 Amount,int64 Total)
{
    S.SourceDamage.Reset();FRogueQuestSourceDamage Entry;Entry.SourceId=Source;Entry.Damage=Amount;S.SourceDamage.Add(Entry);
    S.Set(ERogueQuestMetric::Damage,Total);S.Set(ERogueQuestMetric::SurvivalSeconds,600);
}
FString Serialize(const FRogueQuestSaveData& State)
{FString Text;FRogueQuestSaveData::StaticStruct()->ExportText(Text,&State,nullptr,nullptr,PPF_None,nullptr);return Text;}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestCatalogMigrationTest,"ProjectRogue.Quests.CatalogMigrationPreservesEarnedRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestCatalogMigrationTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestMasteryTests;
    FRogueQuestSaveData Old;FRogueQuestProgress Done;Done.Id=TEXT("Shores.FirstFifty");Done.Progress=50;Done.bCompleted=Done.bRewarded=true;Old.Progress.Add(Done);
    FRogueQuestProgress Partial;Partial.Id=TEXT("Hecate.Judgment");Partial.Progress=12000;Old.Progress.Add(Partial);
    const FName Delivered=RogueQuests::Find(Done.Id)->AchievementId;Old.DeliveredAchievements.Add(Delivered);
    Old.ActiveRun.RunId=FGuid::NewGuid();Old.ActiveRun.MapId=TEXT("ShoresOfStyx");Old.ActiveRun.CharacterId=TEXT("Hecate");Old.ActiveRun.Values.SetNum(27);
    const FGuid OldRun=Old.ActiveRun.RunId;
    TestTrue(TEXT("The original receipt validates against frozen original thresholds"),RogueQuests::IsValidState(Old));
    TestTrue(TEXT("An old earned achievement migrates without re-earning it"),RogueQuests::MigrateState(Old));
    TestEqual(TEXT("The receipt moves to the new target"),Old.Progress[0].Progress,RogueQuests::Find(Done.Id)->Target);
    TestTrue(TEXT("Completion and external delivery remain earned"),Old.Progress[0].bRewarded&&Old.Progress[0].bCompleted&&Old.DeliveredAchievements.Contains(Delivered));
    TestEqual(TEXT("Unfinished progress is preserved without inventing extra history"),Old.Progress[1].Progress,int64(12000));
    TestTrue(TEXT("The old active snapshot is retired rather than reused as new challenge evidence"),Old.RecordedRuns.Contains(OldRun)&&!Old.ActiveRun.RunId.IsValid());
    TestTrue(TEXT("The new account bonus includes the one existing earned achievement"),FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(Old),.0025,1.e-9));
    const FString Migrated=Serialize(Old);TestTrue(TEXT("Catalog migration is idempotent"),RogueQuests::MigrateState(Old)&&Serialize(Old)==Migrated);
    FRogueQuestSaveData Corrupt;Done.Progress=49;Corrupt.Progress.Add(Done);const FString Before=Serialize(Corrupt);
    TestFalse(TEXT("Migration rejects an invalid original completion receipt"),RogueQuests::MigrateState(Corrupt));
    TestEqual(TEXT("Failed migration never edits the invalid state"),Serialize(Corrupt),Before);
    Corrupt.Progress[0].Id=TEXT("Unknown.Quest");TestFalse(TEXT("Migration cannot bless an unknown quest identity"),RogueQuests::MigrateState(Corrupt));
    FRogueQuestSaveData Future;Future.CatalogRevision=RogueQuests::CurrentCatalogRevision+1;TestFalse(TEXT("Unknown future catalog versions remain protected"),RogueQuests::MigrateState(Future));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestSourceMasteryTest,"ProjectRogue.Quests.NamedSourceAndRestrictedRunMastery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestSourceMasteryTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestMasteryTests;using M=ERogueQuestMetric;
    FRogueQuestSaveData State;TArray<FName> Completed;int32 Reward=0;
    const FName First=RogueQuests::MasteryQuestId(TEXT("Thunderbolt"),1),Second=RogueQuests::MasteryQuestId(TEXT("Thunderbolt"),2),Third=RogueQuests::MasteryQuestId(TEXT("Thunderbolt"),3);
    auto S=Run();Damage(S,TEXT("Power.FrostNova"),50000,50000);RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestFalse(TEXT("Another named power cannot earn Thunderbolt mastery"),RogueQuests::IsCompleted(State,First));
    Damage(S,TEXT("Power.Thunderbolt"),49999,50000);RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestFalse(TEXT("A near miss stays incomplete"),RogueQuests::IsCompleted(State,First));
    Damage(S,TEXT("Power.Thunderbolt"),50000,50000);RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestTrue(TEXT("Actual damage from the chosen source earns its first mastery"),RogueQuests::IsCompleted(State,First));
    const double Bonus=RogueQuests::GetExperienceBonus(State);RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestTrue(TEXT("Repeating the same snapshot cannot compound its XP reward"),Reward==0&&Completed.IsEmpty()&&RogueQuests::GetExperienceBonus(State)==Bonus);
    Damage(S,TEXT("Power.Thunderbolt"),250000,1000000);S.Set(M::DifficultyRanks,5);RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestFalse(TEXT("A damage-share mastery waits until the finished build is known"),RogueQuests::IsCompleted(State,Second));
    S.bFinished=true;Damage(S,TEXT("Power.Thunderbolt"),250000,2000000);RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestFalse(TEXT("Late damage from other sources can invalidate the required share"),RogueQuests::IsCompleted(State,Second));
    auto Qualified=Run();Qualified.bFinished=true;Qualified.Set(M::DifficultyRanks,5);Damage(Qualified,TEXT("Power.Thunderbolt"),250000,1000000);
    RogueQuests::ApplySnapshot(State,Qualified,Completed,Reward);TestTrue(TEXT("A qualifying finished source-focused descent earns mastery II"),RogueQuests::IsCompleted(State,Second));
    auto Champion=Run();Champion.bFinished=true;Champion.Set(M::DifficultyRanks,10);Damage(Champion,TEXT("Power.Thunderbolt"),750000,1500000);
    RogueQuests::ApplySnapshot(State,Champion,Completed,Reward);TestFalse(TEXT("Mastery III requires a real victory"),RogueQuests::IsCompleted(State,Third));
    Champion=Run();Champion.bFinished=true;Champion.Set(M::DifficultyRanks,10);Champion.Set(M::WardenVictories,1);Damage(Champion,TEXT("Power.Thunderbolt"),750000,1500000);
    RogueQuests::ApplySnapshot(State,Champion,Completed,Reward);TestTrue(TEXT("Hard source-focused victory earns mastery III"),RogueQuests::IsCompleted(State,Third));
    TestTrue(TEXT("Source checkpoint state remains valid"),RogueQuests::IsValidState(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestCompoundTest,"ProjectRogue.Quests.CompoundConditionsAndAccountBonus",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestCompoundTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestMasteryTests;using M=ERogueQuestMetric;
    FRogueQuestSaveData State;TArray<FName> Completed;int32 Reward=0;
    auto S=Run();S.Set(M::DifficultyRanks,5);S.Set(M::AcquiredPowers,0);S.Set(M::WardenVictories,0);
    RogueQuests::ApplySnapshot(State,S,Completed,Reward);TestFalse(TEXT("Starting with no powers is not a weapon-only victory"),RogueQuests::IsCompleted(State,TEXT("Shores.WeaponOnly")));
    S.Set(M::AcquiredPowers,4);S.Set(M::WardenVictories,1);S.Set(M::WardenHitsTaken,1);S.bFinished=true;
    RogueQuests::ApplySnapshot(State,S,Completed,Reward);
    TestFalse(TEXT("Late acquired powers disqualify a restricted build"),RogueQuests::IsCompleted(State,TEXT("Shores.ThreePowers")));
    TestFalse(TEXT("One actual Warden health hit disqualifies the clean victory"),RogueQuests::IsCompleted(State,TEXT("Shores.CleanWarden")));
    auto Clean=Run();Clean.bFinished=true;Clean.Set(M::DifficultyRanks,5);Clean.Set(M::AcquiredPowers,3);Clean.Set(M::WardenVictories,1);
    RogueQuests::ApplySnapshot(State,Clean,Completed,Reward);
    TestTrue(TEXT("A completed restricted build can earn its own challenge"),RogueQuests::IsCompleted(State,TEXT("Shores.ThreePowers")));
    TestTrue(TEXT("An actual no-hit Warden victory earns its challenge"),RogueQuests::IsCompleted(State,TEXT("Shores.CleanWarden")));
    TestFalse(TEXT("Three acquired powers still cannot earn weapon-only"),RogueQuests::IsCompleted(State,TEXT("Shores.WeaponOnly")));
    const int32 Count=RogueQuests::CompletedCount(State);
    TestTrue(TEXT("Every unique completed quest contributes exactly 0.25 percent"),FMath::IsNearlyEqual(RogueQuests::GetExperienceBonus(State),Count*.0025,1.e-9));
    auto Another=State;Another.Progress.Add(State.Progress[0]);TestEqual(TEXT("Even duplicate malformed receipts cannot inflate the read-only bonus"),RogueQuests::CompletedCount(Another),Count);
    FRogueQuestSaveData OldEvidence;auto NoEvidence=Clean;NoEvidence.RunId=FGuid::NewGuid();NoEvidence.bHasMasteryTelemetry=false;
    RogueQuests::ApplySnapshot(OldEvidence,NoEvidence,Completed,Reward);TestFalse(TEXT("Old snapshots without restriction evidence do not earn new clean feats"),RogueQuests::IsCompleted(OldEvidence,TEXT("Shores.CleanWarden")));
    // Baseline participation no longer cascades through most of the catalog.
    FRogueQuestSaveData Ordinary;auto FirstRun=Run();FirstRun.Set(M::Descents,1);FirstRun.Set(M::Kills,600);FirstRun.Set(M::SurvivalSeconds,600);FirstRun.Set(M::RunLevel,15);
    FirstRun.Set(M::GearCollected,3);FirstRun.Set(M::RareGear,1);FirstRun.Set(M::DivineSchools,3);FirstRun.Set(M::ActiveSummons,4);FirstRun.Set(M::PowerDamage,15000);
    FirstRun.Set(M::Elites,5);FirstRun.Set(M::TrialsCompleted,1);FirstRun.Set(M::Minibosses,1);FirstRun.Set(M::WardenVictories,1);FirstRun.bFinished=true;
    RogueQuests::ApplySnapshot(Ordinary,FirstRun,Completed,Reward);
    TestTrue(TEXT("A representative ordinary first descent completes only an introductory minority"),RogueQuests::CompletedCount(Ordinary)<=6);
    for(const auto& Power:URogueDivinity::GetDefinitions())
        if(!URogueDivinity::GetMasteryRequirement(Power.Id).IsNone())TestNotNull(TEXT("Every upgrade gate has a real catalog objective"),RogueQuests::Find(URogueDivinity::GetMasteryRequirement(Power.Id)));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestRunXPWiringTest,"ProjectRogue.Quests.AccountBonusUsesRunXPPathOnce",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestRunXPWiringTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestMasteryTests;
    const UWorld::InitializationValues Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Isolated world for the production XP award path"),World))return false;
    ON_SCOPE_EXIT{World->DestroyWorld(false);};
    auto* Game=World->SpawnActor<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    if(!TestNotNull(TEXT("Production game mode"),Game)||!TestNotNull(TEXT("Production hero"),Hero))return false;
    Game->Hero=Hero;Game->Progression=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    Game->Phase=ERoguePhase::Playing;Game->Experience=0;Game->ExperienceForNext=100000;Hero->Stats.ExperienceMultiplier=1.f;
    Game->AddExperience(400);
    TestEqual(TEXT("Ordinary run XP is reduced by exactly 25 percent once"),Game->Experience,int64(300));
    Game->Experience=0;
    Game->AddExperience(1);
    TestEqual(TEXT("One-point pickups retain their reduced value as a fraction"),Game->Experience,int64(0));
    for(int32 Index=1;Index<400;++Index)Game->AddExperience(1);
    TestEqual(TEXT("400 separate one-point pickups award the same 300 XP as one bulk award"),Game->Experience,int64(300));
    Game->Experience=0;
    auto S=Run();S.Set(ERogueQuestMetric::Kills,500);Game->Progression->RecordQuestProgress(S,true);
    TestEqual(TEXT("The fixture earns exactly one achievement"),RogueQuests::CompletedCount(Game->Progression->GetQuestState()),1);
    for(int32 Index=0;Index<400;++Index)Game->AddExperience(1);
    TestEqual(TEXT("The quarter-percent quest bonus is applied after the 25 percent reduction"),Game->Experience,int64(300));
    for(int32 Index=0;Index<1200;++Index)Game->AddExperience(1);
    TestEqual(TEXT("1600 small pickups retain the full quarter-percent quest bonus and yield 1203 XP"),Game->Experience,int64(1203));
    Game->Experience=0;Hero->Stats.ExperienceMultiplier=1.5f;
    for(int32 Index=0;Index<400;++Index)Game->AddExperience(1);
    TestEqual(TEXT("Existing 1.5 XP modifier combines with the reduction and quest bonus exactly once"),Game->Experience,int64(451));
    for(int32 Index=0;Index<2800;++Index)Game->AddExperience(1);
    TestEqual(TEXT("Fractional XP survives successive awards with both existing multipliers"),Game->Experience,int64(3609));
    Game->Kills=400;Game->RunTime=40.f;
    TestEqual(TEXT("Permanent participation XP receives neither the run reduction nor pickup multipliers"),Game->CalculateRunCharacterExperience(false),int64(404));
    TestEqual(TEXT("Run pickups never award permanent character XP"),Game->Progression->GetCharacterExperience(),int64(0));
    Game->Experience=0;Game->Level=1;Game->Hero=nullptr;
    Game->GrantRunLevels(2);
    TestEqual(TEXT("Fixed run-level grants remain exactly two levels"),Game->Level,3);
    TestEqual(TEXT("Fixed level grants do not manufacture crystal XP"),Game->Experience,int64(0));
    return true;
}
#endif
