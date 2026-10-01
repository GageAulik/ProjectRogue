#if WITH_DEV_AUTOMATION_TESTS
#include "RogueQuests.h"
#include "RogueProgression.h"
#include "RogueQuestNavigation.h"
#include "RogueSaveGame.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace RogueCausewayQuestTests
{
FString BoardText(const FRogueQuestBoardState& Board)
{FString Text;FRogueQuestBoardState::StaticStruct()->ExportText(Text,&Board,nullptr,nullptr,PPF_None,nullptr);return Text;}
FRogueQuestRunSnapshot Run(FName Map,FName Character=TEXT("Hecate"))
{FRogueQuestRunSnapshot S;S.RunId=FGuid::NewGuid();S.MapId=Map;S.CharacterId=Character;S.bHasMasteryTelemetry=true;return S;}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayBoardMigrationTest,"ProjectRogue.Causeway.Quests.AdditiveBoardMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayBoardMigrationTest::RunTest(const FString& Parameters)
{
    FRogueQuestSaveData State;State.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    TestTrue(TEXT("Current boards initialize"),RogueQuests::InitializeBoards(State,31811));
    State.Boards.RemoveAll([](const auto& B){return B.BoardId==TEXT("Board.ChapterIII");});State.BoardRevision=1;
    TestTrue(TEXT("An intact prior-release board set remains valid"),RogueQuests::IsValidState(State));
    const auto OldBoards=State.Boards;
    FRogueQuestProgress Earned;Earned.Id=TEXT("Shores.FirstDescent");Earned.Progress=1;Earned.bCompleted=Earned.bRewarded=true;State.Progress.Add(Earned);
    State.DeliveredAchievements.Add(RogueQuests::Find(Earned.Id)->AchievementId);State.CompletedExpeditions.Add(TEXT("AshenDunes"));
    TestTrue(TEXT("Migration appends Chapter III"),RogueQuests::MigrateState(State));
    TestEqual(TEXT("Only one board is added"),State.Boards.Num(),OldBoards.Num()+1);
    for(const auto& Old:OldBoards)
    {
        const auto* Current=State.Boards.FindByPredicate([&Old](const auto& B){return B.BoardId==Old.BoardId;});
        TestTrue(TEXT("Every existing seed, starter, layout and placement stays byte-for-byte equivalent"),Current&&RogueCausewayQuestTests::BoardText(*Current)==RogueCausewayQuestTests::BoardText(Old));
    }
    TestTrue(TEXT("Earned rewards and external delivery receipts are preserved"),RogueQuests::IsCompleted(State,Earned.Id)&&State.DeliveredAchievements.Num()==1&&State.CompletedExpeditions.Contains(TEXT("AshenDunes")));
    const auto* New=State.Boards.FindByPredicate([](const auto& B){return B.BoardId==TEXT("Board.ChapterIII");});
    if(!TestNotNull(TEXT("New chapter owns a board"),New))return false;
    TestTrue(TEXT("New starter occupies the center"),RogueQuests::BoardGrid(State,New->StarterQuestId)==FIntPoint(3,3));
    int32 Revealed=0;for(FName Id:RogueQuests::Category(7))Revealed+=RogueQuests::IsRevealed(State,Id)?1:0;
    TestEqual(TEXT("Added board begins with exactly one discoverable objective"),Revealed,1);
    const FString NewBefore=RogueCausewayQuestTests::BoardText(*New);
    TestTrue(TEXT("Repeated migration is idempotent"),RogueQuests::MigrateState(State));
    TestEqual(TEXT("Added chapter cannot reroll later"),RogueCausewayQuestTests::BoardText(State.Boards.Last()),NewBefore);
    auto Broken=State;Broken.BoardRevision=1;Broken.Boards.RemoveAll([](const auto& B){return B.BoardId==TEXT("Board.ChapterIII");});Broken.Boards.RemoveAt(0);
    TestFalse(TEXT("Additive migration cannot repair a corrupt missing old board silently"),RogueQuests::MigrateState(Broken));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayQuestScopeTest,"ProjectRogue.Causeway.Quests.HiddenScopeAndOneTimeRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayQuestScopeTest::RunTest(const FString& Parameters)
{
    using M=ERogueQuestMetric;using namespace RogueCausewayQuestTests;
    FRogueQuestSaveData State;State.CatalogRevision=RogueQuests::CurrentCatalogRevision;RogueQuests::InitializeBoards(State,92318);
    TestEqual(TEXT("Chapter III appends sixteen objectives"),RogueQuests::Category(7).Num(),16);
    TestFalse(TEXT("Unvisited late objective begins hidden"),RogueQuests::IsRevealed(State,TEXT("Causeway.ThirtyMinutes")));
    TSet<FName> InitiallyVisible;for(FName Id:RogueQuests::Category(7))if(RogueQuests::IsRevealed(State,Id))InitiallyVisible.Add(Id);
    TArray<FName> Done;int32 Reward=0;auto Survival=Run(TEXT("MourningCauseway"));Survival.Set(M::SurvivalSeconds,1800);
    TestTrue(TEXT("A hidden objective completes without discovery prerequisites"),RogueQuests::ApplySnapshot(State,Survival,Done,Reward)&&RogueQuests::IsCompleted(State,TEXT("Causeway.ThirtyMinutes")));
    auto ExpectedVisible=InitiallyVisible;
    for(FName Id:Done){ExpectedVisible.Add(Id);for(FName Neighbor:RogueQuests::BoardNeighbors(State,Id))ExpectedVisible.Add(Neighbor);}
    for(FName Id:RogueQuests::Category(7))TestEqual(TEXT("Completion reveals only its own immediate connected objectives"),RogueQuests::IsRevealed(State,Id),ExpectedVisible.Contains(Id));
    auto Desert=Run(TEXT("AshenDunes"));Desert.Set(M::CausewayBraziers,3);Desert.Set(M::CausewayAlcoves,3);Desert.Set(M::AeacusVictories,1);Desert.bFinished=true;
    RogueQuests::ApplySnapshot(State,Desert,Done,Reward);
    TestFalse(TEXT("Desert counters cannot complete Causeway discovery objectives"),RogueQuests::IsCompleted(State,TEXT("Causeway.ThreeBraziers")));
    TestFalse(TEXT("Desert counters cannot grant an Aeacus victory"),RogueQuests::IsCompleted(State,TEXT("Causeway.Aeacus")));
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
    const FName Victories[]={TEXT("Causeway.HopliteVictory"),TEXT("Causeway.HecateVictory"),TEXT("Causeway.AtalantaVictory"),TEXT("Causeway.KeianaVictory")};
    for(int32 I=0;I<4;++I)
    {
        auto S=Run(TEXT("MourningCauseway"),Characters[I]);S.Set(M::SurvivalSeconds,1800);S.Set(M::CausewayBraziers,3);S.Set(M::CausewayAlcoves,3);
        S.Set(M::CausewayGuardian,1);S.Set(M::CausewayChampions,4);S.Set(M::CausewayScrolls,6);S.Set(M::AcquiredPowers,6);S.Set(M::CausewaySparks,2);S.Set(M::DifficultyRanks,5);
        TestTrue(TEXT("Causeway checkpoint is accepted"),RogueQuests::ApplySnapshot(State,S,Done,Reward));
        TestFalse(TEXT("A checkpoint cannot imply boss victory"),RogueQuests::IsCompleted(State,Victories[I]));
        S.bFinished=true;S.Set(M::AeacusVictories,1);
        TestTrue(TEXT("Finished victory is recorded"),RogueQuests::ApplySnapshot(State,S,Done,Reward));
        TestTrue(TEXT("Victory credits the actual character"),RogueQuests::IsCompleted(State,Victories[I]));
        TestFalse(TEXT("A replayed result cannot grant rewards again"),RogueQuests::ApplySnapshot(State,S,Done,Reward));TestEqual(TEXT("Replay pays zero obols"),Reward,0);
    }
    for(FName Id:RogueQuests::Category(7))TestTrue(TEXT("All sixteen chapter objectives have an earnable tested path"),RogueQuests::IsCompleted(State,Id));
    TestTrue(TEXT("New metrics, receipts and board state validate"),RogueQuests::IsValidState(State));
    TestTrue(TEXT("Victory receipt uses the new stable map identity"),State.CompletedExpeditions.Contains(TEXT("MourningCauseway")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewayUnlockTest,"ProjectRogue.Causeway.Quests.DunesVictoryUnlock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewayUnlockTest::RunTest(const FString& Parameters)
{
    using M=ERogueQuestMetric;
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);
    TestFalse(TEXT("Fresh profiles cannot choose Chapter III"),P->IsExpeditionUnlocked(TEXT("MourningCauseway")));
    auto Shores=RogueCausewayQuestTests::Run(TEXT("ShoresOfStyx"));Shores.bFinished=true;Shores.Set(M::WardenVictories,1);
    TestTrue(TEXT("Shores win is accepted"),P->RecordQuestProgress(Shores,true));
    TestTrue(TEXT("Shores unlocks the desert"),P->IsExpeditionUnlocked(TEXT("AshenDunes")));
    TestFalse(TEXT("Shores victory alone cannot skip Chapter II"),P->IsExpeditionUnlocked(TEXT("MourningCauseway")));
    auto Dunes=RogueCausewayQuestTests::Run(TEXT("AshenDunes"));Dunes.bFinished=true;Dunes.Set(M::TalosVictories,1);
    TestTrue(TEXT("Dunes victory is accepted"),P->RecordQuestProgress(Dunes,true));
    TestTrue(TEXT("Dunes victory unlocks the new chapter account-wide"),P->IsExpeditionUnlocked(TEXT("MourningCauseway"))&&P->SelectCharacter(TEXT("Atalanta"))&&P->IsExpeditionUnlocked(TEXT("MourningCauseway")));
    FRogueQuestSaveData Historical;Historical.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    FRogueQuestProgress Talos;Talos.Id=TEXT("Ashen.Talos");Talos.Progress=1;Talos.bCompleted=Talos.bRewarded=true;Historical.Progress.Add(Talos);
    TestTrue(TEXT("Old valid victory quest receipts also establish the unlock"),RogueQuests::IsValidState(Historical)&&RogueQuests::HasExpeditionVictory(Historical,TEXT("AshenDunes")));
    TestFalse(TEXT("Unknown maps remain rejected"),P->IsExpeditionUnlocked(TEXT("Unknown")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCausewaySavedBoardsTest,"ProjectRogue.Causeway.Quests.SavedBoardMigrationIsPersisted",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueCausewaySavedBoardsTest::RunTest(const FString& Parameters)
{
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);
    const FString Slot=TEXT("ProjectRogue_CausewayBoards_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Backup=Slot+FString::Printf(TEXT("_v%d_backup_quest_boards_v1"),URogueSaveGame::CurrentVersion);
    ON_SCOPE_EXIT{UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(Backup,0);};
    P->SaveSlot=Slot;P->Obols=37;
    if(!TestTrue(TEXT("Create isolated profile without touching any player slot"),P->Save()))return false;
    auto* Old=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Read isolated profile"),Old))return false;
    const FGuid ItemId=Old->Account.Inventory[0].Id;
    Old->Quests.BoardRevision=1;Old->Quests.Boards.RemoveAll([](const auto& B){return B.BoardId==TEXT("Board.ChapterIII");});
    Old->Quests.CompletedExpeditions.Add(TEXT("AshenDunes"));const auto OldBoards=Old->Quests.Boards;
    TestTrue(TEXT("Legacy board profile validates before writing"),RogueQuests::IsValidState(Old->Quests));
    if(!TestTrue(TEXT("Write the isolated prior-release fixture"),UGameplayStatics::SaveGameToSlot(Old,Slot,0)))return false;
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
    if(!TestTrue(TEXT("Real profile loader migrates the old board set"),Reload->LoadProfile()))return false;
    TestTrue(TEXT("Load preserves currency, equipment identity and chapter unlock"),Reload->Obols==37&&Reload->Inventory[0].Id==ItemId&&Reload->IsExpeditionUnlocked(TEXT("MourningCauseway")));
    auto* Persisted=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Migrated save is readable"),Persisted))return false;
    TestEqual(TEXT("Added board is persisted immediately"),Persisted->Quests.BoardRevision,RogueQuests::CurrentBoardRevision);
    TestTrue(TEXT("Original board revision has an explicit backup"),UGameplayStatics::DoesSaveGameExist(Backup,0));
    const FString NewBoard=RogueCausewayQuestTests::BoardText(Persisted->Quests.Boards.Last());
    auto* Again=URogueProgression::CreateTransientProfile(GI);Again->SaveSlot=Slot;
    if(!TestTrue(TEXT("A second load succeeds"),Again->LoadProfile()))return false;
    TestEqual(TEXT("Reload cannot reroll Chapter III"),RogueCausewayQuestTests::BoardText(Again->GetQuestState().Boards.Last()),NewBoard);
    for(const auto& B:OldBoards)
    {
        const auto* After=Again->GetQuestState().Boards.FindByPredicate([&B](const auto& Entry){return Entry.BoardId==B.BoardId;});
        TestTrue(TEXT("Saved migration preserves every previous board exactly"),After&&RogueCausewayQuestTests::BoardText(*After)==RogueCausewayQuestTests::BoardText(B));
    }
    return true;
}
#endif
