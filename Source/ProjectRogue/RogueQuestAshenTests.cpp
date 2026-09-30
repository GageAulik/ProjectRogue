#if WITH_DEV_AUTOMATION_TESTS
#include "RogueQuests.h"
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAshenProgressionTest,"ProjectRogue.Ashen.UnlockAndSavedVictoryCompatibility",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAshenProgressionTest::RunTest(const FString& Parameters)
{
    auto* GI=NewObject<UGameInstance>();auto* P=URogueProgression::CreateTransientProfile(GI);
    TestTrue(TEXT("First expedition is always available"),P->IsExpeditionUnlocked(TEXT("ShoresOfStyx")));
    TestFalse(TEXT("Fresh profiles cannot select the desert"),P->IsExpeditionUnlocked(TEXT("AshenDunes")));
    TestFalse(TEXT("Unknown map is never unlocked"),P->IsExpeditionUnlocked(TEXT("Unknown")));
    const FString Slot=TEXT("ProjectRogue_AshenUnlock_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);};
    P->SaveSlot=Slot;P->Obols=37;
    TestTrue(TEXT("Create isolated current-version profile"),P->Save());
    auto* Legacy=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Read isolated profile"),Legacy))return false;
    const FGuid GearId=Legacy->Account.Inventory[0].Id;
    // A single historical win is valid proof even though today's quest asks for five.
    Legacy->Quests.CatalogRevision=RogueQuests::CurrentCatalogRevision;
    FRogueQuestProgress OneWin;OneWin.Id=TEXT("Shores.Warden");OneWin.Progress=1;Legacy->Quests.Progress.Add(OneWin);
    TestTrue(TEXT("Historical partial victory counter validates"),RogueQuests::IsValidState(Legacy->Quests));
    TestTrue(TEXT("Write old profile without the additive unlock receipt"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
    TestTrue(TEXT("Old first-map win unlocks the second expedition on load"),Reload->LoadProfile()&&Reload->IsExpeditionUnlocked(TEXT("AshenDunes")));
    TestTrue(TEXT("Unlock inference preserves account equipment and currency"),Reload->Obols==37&&Reload->Inventory[0].Id==GearId);
    TestTrue(TEXT("Unlock is account-wide after selecting another character"),Reload->SelectCharacter(TEXT("Atalanta"))&&Reload->IsExpeditionUnlocked(TEXT("AshenDunes")));
    TestTrue(TEXT("Explicit victory receipt saves"),Reload->RecordExpeditionVictory(TEXT("ShoresOfStyx")));
    const int32 Bank=Reload->Obols;
    TestTrue(TEXT("Duplicate victory cannot add receipt or currency"),Reload->RecordExpeditionVictory(TEXT("ShoresOfStyx"))&&Reload->GetQuestState().CompletedExpeditions.Num()==1&&Reload->Obols==Bank);
    auto* Final=URogueProgression::CreateTransientProfile(GI);Final->SaveSlot=Slot;
    TestTrue(TEXT("Receipt persists through reload"),Final->LoadProfile()&&Final->IsExpeditionUnlocked(TEXT("AshenDunes"))&&Final->GetQuestState().CompletedExpeditions.Num()==1);
    Final->bSaveBlocked=true;TestFalse(TEXT("Blocked profile cannot add a desert completion"),Final->RecordExpeditionVictory(TEXT("AshenDunes")));
    TestFalse(TEXT("Failed completion does not leave an in-memory receipt"),Final->GetQuestState().CompletedExpeditions.Contains(TEXT("AshenDunes")));
    FRogueQuestSaveData Old;FRogueQuestProgress Won;Won.Id=TEXT("Hecate.LastDoor");Won.Progress=1;Won.bCompleted=Won.bRewarded=true;Old.Progress.Add(Won);
    TestTrue(TEXT("Original catalog one-win achievements also unlock"),RogueQuests::IsValidState(Old)&&RogueQuests::HasExpeditionVictory(Old,TEXT("ShoresOfStyx")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAshenQuestScopeTest,"ProjectRogue.Ashen.AchievementScopeAndOneTimeRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueAshenQuestScopeTest::RunTest(const FString& Parameters)
{
    using M=ERogueQuestMetric;
    FRogueQuestSaveData State;TArray<FName> Done;int32 Reward=0;
    TestEqual(TEXT("Thirteen desert objectives occupy an appended category"),RogueQuests::Category(6).Num(),13);
    TestEqual(TEXT("Mastery keeps its original category"),RogueQuests::CategoryTitle(5),FString(TEXT("Mastery")));
    FRogueQuestRunSnapshot Shores;Shores.RunId=FGuid::NewGuid();Shores.MapId=TEXT("ShoresOfStyx");Shores.CharacterId=TEXT("Hecate");Shores.bFinished=true;Shores.bHasMasteryTelemetry=true;
    Shores.Set(M::WardenVictories,1);Shores.Set(M::TalosVictories,1);Shores.Set(M::DesertVaults,1);
    TestTrue(TEXT("First-map result is accepted"),RogueQuests::ApplySnapshot(State,Shores,Done,Reward));
    TestFalse(TEXT("First-map counters cannot complete any desert objective"),State.Progress.ContainsByPredicate([](const auto& P){return P.Id.ToString().StartsWith(TEXT("Ashen."));}));
    const auto* ShoresCounter=State.Progress.FindByPredicate([](const auto& P){return P.Id==TEXT("Shores.Warden");});
    const int64 PreviousShores=ShoresCounter?ShoresCounter->Progress:0;
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
    const FName Victories[]={TEXT("Ashen.HopliteVictory"),TEXT("Ashen.HecateVictory"),TEXT("Ashen.AtalantaVictory"),TEXT("Ashen.KeianaVictory")};
    for(int32 Index=0;Index<4;++Index)
    {
        FRogueQuestRunSnapshot S;S.RunId=FGuid::NewGuid();S.MapId=TEXT("AshenDunes");S.CharacterId=Characters[Index];S.bHasMasteryTelemetry=true;
        S.Set(M::DesertTreasuries,1);S.Set(M::DesertObelisks,3);S.Set(M::DesertVaults,1);S.Set(M::DesertOracles,1);S.Set(M::DesertChampions,4);S.Set(M::AcquiredPowers,6);
        S.Set(M::DifficultyRanks,5);S.Set(M::TalosHitsTaken,Index==0?1:0);
        TestTrue(TEXT("Desert checkpoint accepted"),RogueQuests::ApplySnapshot(State,S,Done,Reward));
        TestFalse(TEXT("No victory before actual final completion"),RogueQuests::IsCompleted(State,Victories[Index]));
        S.Set(M::TalosVictories,1);S.Set(M::WardenVictories,1);S.bFinished=true;
        TestTrue(TEXT("Actual desert victory accepted"),RogueQuests::ApplySnapshot(State,S,Done,Reward));
        TestTrue(TEXT("Only the correct character victory is earned"),RogueQuests::IsCompleted(State,Victories[Index]));
        if(Index==0)TestFalse(TEXT("A Talos hit disqualifies the clean-boss achievement"),RogueQuests::IsCompleted(State,TEXT("Ashen.UntouchedTalos")));
        for(int32 Later=Index+1;Later<4;++Later)TestFalse(TEXT("Another character's victory remains incomplete"),RogueQuests::IsCompleted(State,Victories[Later]));
        TestFalse(TEXT("Finished result cannot pay a second time"),RogueQuests::ApplySnapshot(State,S,Done,Reward));TestEqual(TEXT("Replay reward is zero"),Reward,0);
    }
    TestTrue(TEXT("Clean second fight and harder victory are credited"),RogueQuests::IsCompleted(State,TEXT("Ashen.UntouchedTalos"))&&RogueQuests::IsCompleted(State,TEXT("Ashen.BurdenFive")));
    for(FName Id:RogueQuests::Category(6))TestTrue(TEXT("All desert objective paths exercised"),RogueQuests::IsCompleted(State,Id));
    const auto* After=State.Progress.FindByPredicate([](const auto& P){return P.Id==TEXT("Shores.Warden");});
    TestEqual(TEXT("Desert wins never advance Shores victory counts"),After?After->Progress:0,PreviousShores);
    TestTrue(TEXT("All account receipts and map-scoped snapshots validate"),RogueQuests::IsValidState(State));
    TestTrue(TEXT("Each expedition has one completion receipt"),State.CompletedExpeditions.Num()==2);
    return true;
}
#endif
