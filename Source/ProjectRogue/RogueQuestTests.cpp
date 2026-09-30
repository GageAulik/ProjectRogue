#if WITH_DEV_AUTOMATION_TESTS
#include "RogueQuests.h"
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "RogueQuestTracker.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueSummonDirector.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace RogueQuestTests
{
FRogueQuestRunSnapshot Run(FName Character=TEXT("Hecate"))
{FRogueQuestRunSnapshot S;S.RunId=FGuid::NewGuid();S.MapId=TEXT("ShoresOfStyx");S.CharacterId=Character;return S;}
int64 Progress(const FRogueQuestSaveData& State,FName Id)
{const auto* P=State.Progress.FindByPredicate([Id](const auto& Entry){return Entry.Id==Id;});return P?P->Progress:0;}
bool Complete(const FRogueQuestSaveData& State,FName Id)
{const auto* P=State.Progress.FindByPredicate([Id](const auto& Entry){return Entry.Id==Id;});return P&&P->bCompleted&&P->bRewarded;}
FString StateText(const FRogueQuestSaveData& Value)
{FString Text;FRogueQuestSaveData::StaticStruct()->ExportText(Text,&Value,nullptr,nullptr,PPF_None,nullptr);return Text;}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestDiscoveryTest,"ProjectRogue.Quests.HiddenDiscoveryAndCatalog",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestDiscoveryTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestTests;using M=ERogueQuestMetric;
    TestTrue(TEXT("Chapter I contains long-term and deliberate-build challenges"),RogueQuests::Category(0).Num()>40);
    TestTrue(TEXT("The catalog includes a substantial mastery journey"),RogueQuests::Catalog().Num()>=200);
    TSet<FName> IDs,Achievements;
    for(const auto& D:RogueQuests::Catalog())
    {
        TestFalse(TEXT("Quest and achievement identities are unique"),IDs.Contains(D.Id)||Achievements.Contains(D.AchievementId));IDs.Add(D.Id);Achievements.Add(D.AchievementId);
        TestTrue(TEXT("Every objective has a modest real reward and meaningful target"),D.ObolReward>=5&&D.ObolReward<=30&&D.Target>0&&!D.Description.IsEmpty()&&!D.Story.IsEmpty());
        for(FName Link:D.DiscoveryLinks)
        {const auto* Other=RogueQuests::Find(Link);TestTrue(TEXT("Discovery links remain within their journal category and map"),Other&&Other->CategoryIndex==D.CategoryIndex&&Other->MapId==D.MapId);}
    }
    for(int32 Category=0;Category<RogueQuests::CategoryCount;++Category)
    {
        const auto Nodes=RogueQuests::Category(Category);if(Category>0&&Category<5)TestEqual(TEXT("Every character has twelve stories"),Nodes.Num(),12);
        TestTrue(TEXT("Every journal category has at least one playable board"),RogueQuests::BoardCount(Category)>0);
    }
    FRogueQuestSaveData State;State.CatalogRevision=RogueQuests::CurrentCatalogRevision;RogueQuests::InitializeBoards(State,4181);
    // Select a hidden, independently earnable story instead of relying on an old static root.
    const FName HiddenId=RogueQuests::IsRevealed(State,TEXT("Hecate.LastDoor"))?FName(TEXT("Hecate.Judgment")):FName(TEXT("Hecate.LastDoor"));
    const auto Hidden=RogueQuests::Present(State,HiddenId);
    TestTrue(TEXT("Hidden details do not leak title, icon, reward, objective, flavor or progress"),!Hidden.bRevealed&&Hidden.Title==TEXT("Undiscovered")&&Hidden.Icon.IsNone()&&Hidden.Description.IsEmpty()&&Hidden.Story.IsEmpty()&&Hidden.ObolReward==0&&Hidden.Target==0&&Hidden.Progress==0);
    TSet<FName> PreviouslyVisible;for(FName Id:RogueQuests::Category(2))if(RogueQuests::IsRevealed(State,Id))PreviouslyVisible.Add(Id);
    auto S=Run();S.Set(HiddenId==TEXT("Hecate.LastDoor")?M::WardenVictories:M::PowerDamage,RogueQuests::Find(HiddenId)->Target);TArray<FName> Completed;int32 Reward=0;
    TestTrue(TEXT("An undiscovered final objective completes without accepting or completing linked quests"),RogueQuests::ApplySnapshot(State,S,Completed,Reward)&&Complete(State,HiddenId));
    TSet<FName> ExpectedVisible=PreviouslyVisible;
    for(FName Id:Completed){ExpectedVisible.Add(Id);for(FName Neighbor:RogueQuests::BoardNeighbors(State,Id))ExpectedVisible.Add(Neighbor);}
    for(FName Id:RogueQuests::Category(2))
    {
        TestEqual(TEXT("Completion reveals only itself and immediate neighbors; no reveal cascade"),RogueQuests::IsRevealed(State,Id),ExpectedVisible.Contains(Id));
    }
    TestTrue(TEXT("Completed hidden story now exposes earned detail"),RogueQuests::Present(State,HiddenId).bCompleted&&RogueQuests::Present(State,HiddenId).ObolReward==RogueQuests::Find(HiddenId)->ObolReward);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestScopeTest,"ProjectRogue.Quests.RunCharacterAndMapScope",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestScopeTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestTests;using M=ERogueQuestMetric;FRogueQuestSaveData State;TArray<FName> Done;int32 Reward=0;
    auto S=Run();S.Set(M::Kills,300);S.Set(M::WeaponDamage,2000);S.Set(M::SurvivalSeconds,90);
    auto Wrong=S;Wrong.MapId=TEXT("AnotherChapter");TestFalse(TEXT("Other map cannot credit Chapter I"),RogueQuests::ApplySnapshot(State,Wrong,Done,Reward));
    Wrong=S;Wrong.CharacterId=TEXT("Unknown");TestFalse(TEXT("Unknown character cannot credit stories"),RogueQuests::ApplySnapshot(State,Wrong,Done,Reward));
    RogueQuests::ApplySnapshot(State,S,Done,Reward);RogueQuests::ApplySnapshot(State,S,Done,Reward);
    TestEqual(TEXT("Repeated polling never adds the same kills twice"),Progress(State,TEXT("Shores.FirstFifty")),int64(300));
    TestEqual(TEXT("Caster damage does not advance archer's story"),Progress(State,TEXT("Atalanta.Aim")),int64(0));
    auto ChangedOwner=S;ChangedOwner.CharacterId=TEXT("Atalanta");TestFalse(TEXT("An existing run cannot change its owner"),RogueQuests::ApplySnapshot(State,ChangedOwner,Done,Reward));
    S.bFinished=true;RogueQuests::ApplySnapshot(State,S,Done,Reward);const FString Finished=StateText(State);
    S.Set(M::Kills,900);TestFalse(TEXT("Finished run replay cannot claim extra credit"),RogueQuests::ApplySnapshot(State,S,Done,Reward));TestEqual(TEXT("Finished receipt leaves state unchanged"),StateText(State),Finished);
    auto Next=Run(TEXT("Atalanta"));Next.Set(M::Kills,250);Next.Set(M::SurvivalSeconds,80);Next.Set(M::WeaponDamage,1700);
    RogueQuests::ApplySnapshot(State,Next,Done,Reward);
    TestTrue(TEXT("Map cumulative progress is shared across characters"),Complete(State,TEXT("Shores.FirstFifty")));
    TestEqual(TEXT("Survival objectives retain the best run instead of adding time"),Progress(State,TEXT("Shores.TwoMinutes")),int64(90));
    TestEqual(TEXT("Archer damage uses only the archer's run"),Progress(State,TEXT("Atalanta.Aim")),int64(1700));
    Next.Set(M::WeaponDamage,50000);Next.Set(M::ShieldBreaks,100);Next.Set(M::FruitPicked,8);RogueQuests::ApplySnapshot(State,Next,Done,Reward);
    TestTrue(TEXT("Actual shield breaks and fruit decisions advance their objectives"),Complete(State,TEXT("Shores.ShieldRank"))&&Complete(State,TEXT("Shores.FruitTaken")));
    TestFalse(TEXT("Picking fruit does not credit resisting it"),Complete(State,TEXT("Shores.FruitRefused")));
    TestTrue(TEXT("All derived state remains valid"),RogueQuests::IsValidState(State));
    auto MissingCompletion=State;MissingCompletion.Progress[0].bCompleted=MissingCompletion.Progress[0].bRewarded=false;
    TestFalse(TEXT("A target-complete entry requires its completion and reward receipt"),RogueQuests::IsValidState(MissingCompletion));
    State.Progress[0].bRewarded=!State.Progress[0].bCompleted;TestFalse(TEXT("Incomplete reward receipt cannot load"),RogueQuests::IsValidState(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestPersistenceTest,"ProjectRogue.Quests.AtomicRewardsMigrationAndAchievements",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestTests;using M=ERogueQuestMetric;
    const FString Slot=TEXT("ProjectRogue_QuestPersistence_")+FGuid::NewGuid().ToString(EGuidFormats::Digits),Backup=Slot+TEXT("_v10_backup");
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(Backup,0);};
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);P->SaveSlot=Slot;P->Obols=100;
    if(!TestTrue(TEXT("Isolated profile saves before migration"),P->Save()))return false;
    auto* Legacy=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));Legacy->Version=10;Legacy->Quests={};Legacy->DealerStock={};
    for(auto& Character:Legacy->Characters)Character.Equipped.SetNum(8);
    UGameplayStatics::SaveGameToSlot(Legacy,Slot,0);TArray<uint8> Original,BackedUp;UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
    auto* Migrated=URogueProgression::CreateTransientProfile(GI);Migrated->SaveSlot=Slot;
    TestTrue(TEXT("Version 10 migrates without resetting gear or obols"),Migrated->LoadProfile()&&Migrated->Obols==100&&Migrated->Inventory.Num()==P->Inventory.Num()&&Migrated->Inventory[0].Id==P->Inventory[0].Id&&Migrated->GetQuestState().Progress.IsEmpty());
    TestTrue(TEXT("Migration preserves exact original save bytes"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Original==BackedUp);
    P=Migrated;auto S=Run();S.Set(M::Descents,1);
    TestTrue(TEXT("Completion and obol rewards commit together"),P->RecordQuestProgress(S,true)&&P->Obols==110&&Complete(P->GetQuestState(),TEXT("Hecate.Crossroads")));
    const FString First=StateText(P->GetQuestState());TestTrue(TEXT("Duplicate snapshot cannot pay twice"),P->RecordQuestProgress(S,true)&&P->Obols==110&&StateText(P->GetQuestState())==First);
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;TestTrue(TEXT("Completed rewards survive reload"),Reload->LoadProfile()&&Reload->Obols==110&&StateText(Reload->GetQuestState())==First);
    P=Reload;TArray<uint8> DiskBefore,DiskAfter;UGameplayStatics::LoadDataFromSlot(DiskBefore,Slot,0);
#if PLATFORM_WINDOWS
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Slot+TEXT(".sav")));
    HANDLE Lock=CreateFileW(*Path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(!TestTrue(TEXT("Hold destination against atomic replacement"),Lock!=INVALID_HANDLE_VALUE))return false;
    ON_SCOPE_EXIT {if(Lock!=INVALID_HANDLE_VALUE)CloseHandle(Lock);};
    S.Set(M::Kills,500);TestFalse(TEXT("A real disk failure does not complete or pay the quest"),P->RecordQuestProgress(S,true));
    TestTrue(TEXT("Failed transaction restores all quest receipts and currency"),P->Obols==110&&StateText(P->GetQuestState())==First);
    TestTrue(TEXT("Failed transaction leaves the previous file intact"),UGameplayStatics::LoadDataFromSlot(DiskAfter,Slot,0)&&DiskBefore==DiskAfter);
    CloseHandle(Lock);Lock=INVALID_HANDLE_VALUE;
#else
    S.Set(M::Kills,500);
#endif
    TestTrue(TEXT("Same actual snapshot can retry and receives reward exactly once"),P->RecordQuestProgress(S,true)&&P->Obols==118);
    struct FTestSink final:IRogueAchievementSink {bool Accept=false;TArray<FName> Seen;bool Unlock(FName Id) override{Seen.Add(Id);return Accept;}} Sink;
    const FName Achievement=RogueQuests::Find(TEXT("Shores.FirstFifty"))->AchievementId;
    TestTrue(TEXT("Local achievement unlock does not need Steam"),P->IsLocalAchievementUnlocked(Achievement));
    TestEqual(TEXT("Unavailable platform retains pending deliveries"),P->DeliverQuestAchievements(Sink),0);TestEqual(TEXT("No failed platform delivery is marked accepted"),P->GetQuestState().DeliveredAchievements.Num(),0);
    Sink.Accept=true;TestEqual(TEXT("Platform adapter receives three pending stable IDs"),P->DeliverQuestAchievements(Sink),3);
    const int32 Calls=Sink.Seen.Num();TestEqual(TEXT("Successful delivery does not repeat"),P->DeliverQuestAchievements(Sink),0);TestEqual(TEXT("No duplicate platform calls"),Sink.Seen.Num(),Calls);
    auto* Final=URogueProgression::CreateTransientProfile(GI);Final->SaveSlot=Slot;TestTrue(TEXT("Achievement delivery receipts persist"),Final->LoadProfile()&&Final->GetQuestState().DeliveredAchievements.Num()==3&&Final->Obols==118);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueQuestTerminalRetryTest,"ProjectRogue.Quests.TerminalRetryPreservesLaterRuns",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueQuestTerminalRetryTest::RunTest(const FString& Parameters)
{
    using namespace RogueQuestTests;using M=ERogueQuestMetric;
    const UWorld::InitializationValues Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Isolated authority world for actual tracker queue"),World))return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    auto* Game=World->SpawnActor<ARogueGameMode>();auto* Tracker=NewObject<URogueQuestTracker>(World);
    if(!TestNotNull(TEXT("Game mode fixture exists"),Game))return false;
    Game->Progression=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    auto* P=Game->Progression.Get();P->Obols=0;P->bSaveBlocked=true;
    auto First=Run(TEXT("Hecate"));First.bFinished=true;First.Set(M::PowerDamage,50000);
    Tracker->QueueFinal(First);TestFalse(TEXT("A blocked commit preserves its final snapshot"),Tracker->FlushFinals(Game));
    auto Second=Run(TEXT("Atalanta"));Second.bFinished=true;Second.Set(M::WeaponDamage,50000);
    Tracker->QueueFinal(Second);Tracker->QueueFinal(First);
    TestEqual(TEXT("A later run cannot overwrite the previous pending result or duplicate it"),Tracker->PendingFinals.Num(),2);
    TestTrue(TEXT("Queued results preserve their respective character identities and order"),Tracker->PendingFinals[0].CharacterId==TEXT("Hecate")&&Tracker->PendingFinals[1].CharacterId==TEXT("Atalanta"));
    Game->bInSanctuary=true;P->bSaveBlocked=false;
    TestTrue(TEXT("Recovery in sanctuary commits both final snapshots in order"),Tracker->FlushFinals(Game)&&Tracker->PendingFinals.IsEmpty());
    TestTrue(TEXT("Each character receives only the story earned by that run"),Complete(P->GetQuestState(),TEXT("Hecate.Whispers"))&&Complete(P->GetQuestState(),TEXT("Atalanta.Aim"))&&!Complete(P->GetQuestState(),TEXT("Hoplite.Spear")));
    TestTrue(TEXT("Both terminal receipts survive the retry"),P->GetQuestState().RecordedRuns.Contains(First.RunId)&&P->GetQuestState().RecordedRuns.Contains(Second.RunId));
    TestEqual(TEXT("The two independent story rewards pay once"),P->Obols,20);
    TestTrue(TEXT("Idle terminal queue remains a no-op"),Tracker->FlushFinals(Game)&&P->Obols==20);
    P->bSaveBlocked=true;auto Older=Run(TEXT("Atalanta"));Older.bFinished=true;Tracker->QueueFinal(Older);
    Game->RunId=FGuid::NewGuid();Game->RunCharacterId=TEXT("Hecate");Game->Phase=ERoguePhase::Playing;Game->bInSanctuary=false;
    Game->Hero=World->SpawnActor<ARogueHero>();
    if(!TestNotNull(TEXT("Hero exists for the real summon director"),Game->Hero.Get()))return false;
    FRogueSummonRequest Request;Request.Kind=ERogueSummonKind::Ghost;Request.SourceId=TEXT("QuestPeakRegression");Request.Duration=60.f;
    TestEqual(TEXT("Real director activates four allied summons"),Game->Summons->SummonBurst(Request,4),4);
    Tracker->ObserveActiveSummons(Game);TestFalse(TEXT("Older blocked result still prevents persistence"),Tracker->FlushFinals(Game));
    Game->Summons->Reset();Tracker->ObserveActiveSummons(Game);
    TestEqual(TEXT("The actual active pool has returned to zero"),Game->Summons->GetSnapshot().ActiveCount,0);
    auto Observed=Tracker->Snapshot(Game);
    // The isolated world has no loaded map package. Use the production chapter
    // identity while retaining the actual director-derived count and run owner.
    Observed.MapId=TEXT("ShoresOfStyx");
    TestTrue(TEXT("The observed peak survives a blocked save and empty pool"),Observed.Get(M::ActiveSummons)==4&&Observed.CharacterId==TEXT("Hecate"));
    P->bSaveBlocked=false;TestTrue(TEXT("Recovery drains the old result before the current peak"),Tracker->FlushFinals(Game)&&P->RecordQuestProgress(Observed,true));
    TestTrue(TEXT("Recovered peak advances only its actual owner and does not shortcut the harder target"),Progress(P->GetQuestState(),TEXT("Hecate.DeadCompany"))==4&&Progress(P->GetQuestState(),TEXT("Keiana.Pack"))==0&&!Complete(P->GetQuestState(),TEXT("Hecate.DeadCompany")));
    Game->RunId=FGuid::NewGuid();Game->RunCharacterId=TEXT("StyxWolf");Tracker->ObserveActiveSummons(Game);
    TestEqual(TEXT("Another run starts without the previous character's summon peak"),Tracker->Snapshot(Game).Get(M::ActiveSummons),int64(0));
    return true;
}
#endif
