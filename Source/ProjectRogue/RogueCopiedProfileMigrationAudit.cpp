#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Internationalization/Regex.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCopiedProfileMigrationAudit,"ProjectRogue.Progression.CopiedProfileMigrationAudit",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueCopiedProfileMigrationAudit::RunTest(const FString& Parameters)
{
    FString ManifestPath;
    if(!FParse::Value(FCommandLine::Get(),TEXT("RogueCopiedProfileManifest="),ManifestPath))
    {
        AddInfo(TEXT("Optional copied-profile audit skipped: no -RogueCopiedProfileManifest supplied."));
        return true;
    }
    ManifestPath=FPaths::ConvertRelativePathToFull(ManifestPath); FPaths::NormalizeFilename(ManifestPath);
    const FString ManifestDirectory=FPaths::GetPath(ManifestPath)+TEXT("/");
    FString Manifest;
    if(!TestTrue(TEXT("Read explicitly supplied backup manifest"),FFileHelper::LoadFileToString(Manifest,*ManifestPath))) return false;
    // The manifest writer emits ordinary escaped Windows paths. Only backup entries
    // beneath this explicitly supplied manifest are accepted, never its source paths.
    const FRegexPattern Pattern(TEXT("\"backup\"\\s*:\\s*\"([^\"]+)\""));
    FRegexMatcher Match(Pattern,Manifest);
    TArray<FString> Paths;
    while(Match.FindNext())
    {
        FString Path=Match.GetCaptureGroup(1).Replace(TEXT("\\\\"),TEXT("\\"));
        Path=FPaths::ConvertRelativePathToFull(Path); FPaths::NormalizeFilename(Path); FPaths::CollapseRelativeDirectories(Path);
        if(!TestTrue(TEXT("Audit input stays beneath the supplied backup manifest"),Path.StartsWith(ManifestDirectory,ESearchCase::IgnoreCase))) return false;
        Paths.AddUnique(Path);
    }
    if(!TestTrue(TEXT("Manifest contains copied profile fixtures"),!Paths.IsEmpty())) return false;
    const auto Quote=[](FString Value)
    { return TEXT("\"")+Value.Replace(TEXT("\\"),TEXT("\\\\")).Replace(TEXT("\""),TEXT("\\\""))+TEXT("\""); };
    const auto SameStruct=[](const UScriptStruct* Type,const void* Expected,const void* Actual)
    {
        FString ExpectedText,ActualText;
        Type->ExportText(ExpectedText,Expected,nullptr,nullptr,PPF_None,nullptr);
        Type->ExportText(ActualText,Actual,nullptr,nullptr,PPF_None,nullptr);
        return ExpectedText==ActualText;
    };
    const auto OldXPAtLevel=[](int32 Level)->int64
    {const int64 Steps=Level-1;return 100*Steps+25*Steps*(Steps-1)/2;};
    TArray<FString> Rows;
    bool AllPassed=true;
    for(const FString& Path:Paths)
    {
        TArray<uint8> OriginalBytes,AfterBytes;
        bool Passed=TestTrue(TEXT("Read copied profile bytes"),FFileHelper::LoadFileToArray(OriginalBytes,*Path));
        auto* Original=Passed?Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromMemory(OriginalBytes)):nullptr;
        Passed&=TestNotNull(TEXT("Deserialize copied profile through Unreal"),Original);
        if(!Original)
        {
            AllPassed=false; Rows.Add(TEXT("{\"input\":")+Quote(Path)+TEXT(",\"passed\":false}")); continue;
        }
        const int32 Version=Original->Version;
        if(!TestTrue(TEXT("Copied profile is a supported historical version"),Version>=5&&Version<URogueSaveGame::CurrentVersion))
        {AllPassed=false;Rows.Add(TEXT("{\"input\":")+Quote(Path)+TEXT(",\"passed\":false}"));continue;}
        const FString Slot=TEXT("ProjectRogue_CopiedMigration_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        const FString BackupSlot=Slot+FString::Printf(TEXT("_v%d_backup"),Version);
        ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); UGameplayStatics::DeleteGameInSlot(BackupSlot,0); };
        Passed&=TestTrue(TEXT("Write raw copied bytes only into an isolated test slot"),UGameplayStatics::SaveDataToSlot(OriginalBytes,Slot,0));
        int64 TalentRefund=0,DifficultyRefund=0;
        int32 InventoryCount=Original->Account.Inventory.Num(),TalentPurchases=0,BlessingRanks=0,PendingForges=0;
        auto ExpectedCharacters=Original->Characters;
        auto ExpectedAccount=Original->Account;
        for(auto& Character:ExpectedCharacters)
        {
            InventoryCount+=Character.Inventory.Num(); TalentPurchases+=Character.TalentPurchases.Num();
            PendingForges+=Character.PendingReroll.TransactionId.IsValid()?1:0;
            for(const auto& Rank:Character.BlessingUpgrades) BlessingRanks+=Rank.Rank;
            if(Version<=8)
            {
                for(const auto& Purchase:Character.TalentPurchases) TalentRefund+=Purchase.PaidCost;
                Character.TalentPurchases.Reset(); Character.CharacterExperience=0;
            }
            else if(Version<=12)
            {
                const int64 OldXP=Character.CharacterExperience;
                int32 Level=1;
                while(Level<50&&OldXP>=OldXPAtLevel(Level+1)) ++Level;
                const int64 NewFloor=URogueProgression::GetExperienceForCharacterLevel(Level);
                Character.CharacterExperience=NewFloor;
                if(Level<50) Character.CharacterExperience+=(OldXP-OldXPAtLevel(Level))*
                    (URogueProgression::GetExperienceForCharacterLevel(Level+1)-NewFloor)/
                    (OldXPAtLevel(Level+1)-OldXPAtLevel(Level));
            }
            if(Version<=9)
            {
                ExpectedAccount.Inventory.Append(Character.Inventory);
                Character.Inventory.Reset();
            }
            if(Version<=11) Character.Equipped.SetNum(URogueProgression::GetEquipmentSlotCount());
        }
        if(Version<=7)
        {
            TArray<FRogueSanctuaryUpgradeRank> Retained;
            for(const auto& Old:ExpectedAccount.DifficultyUpgrades)
            {
                const auto* Prices=RogueSanctuaryUpgrades::VersionSevenDifficultyPrices(Old.UpgradeId);
                if(!Prices||Old.SelectedRank<0||Old.Rank>Prices->Num()||Old.SelectedRank>Old.Rank) { Passed=false; break; }
                FRogueSanctuaryUpgradeRank New; New.UpgradeId=Old.UpgradeId; New.Rank=New.SelectedRank=Old.SelectedRank;
                for(int32 Rank=0;Rank<Old.Rank;++Rank)
                {
                    if(Rank<Old.SelectedRank) New.PaidCosts.Add((*Prices)[Rank]);
                    else DifficultyRefund+=(*Prices)[Rank];
                }
                if(New.Rank>0) Retained.Add(New);
            }
            ExpectedAccount.DifficultyUpgrades=Retained;
        }
        const int64 ExpectedBank=int64(Original->Account.Obols)+TalentRefund+DifficultyRefund;
        ExpectedAccount.Obols=static_cast<int32>(ExpectedBank);
        auto* GI=NewObject<UGameInstance>(); auto* Loaded=URogueProgression::CreateTransientProfile(GI); Loaded->SaveSlot=Slot;
        const bool Migrated=Loaded->LoadProfile(); Passed&=TestTrue(TEXT("Native progression migrates copied profile"),Migrated);
        bool RetainedExactly=false,BackupExact=false,ReloadExact=false,NewFeaturesEmpty=false;
        FRogueQuestSaveData FirstMigratedQuests;
        bool CapturedFirstMigration=false;
        if(Migrated)
        {
            Passed&=TestEqual(TEXT("Copied profile receives its exact total refund"),int64(Loaded->Obols),ExpectedBank);
            Passed&=TestEqual(TEXT("Character selection survives copied migration"),Loaded->GetActiveCharacterId(),Original->ActiveCharacterId);
            BackupExact=UGameplayStatics::LoadDataFromSlot(AfterBytes,BackupSlot,0)&&OriginalBytes==AfterBytes;
            Passed&=TestTrue(TEXT("Native migration backup is byte exact"),BackupExact);
            auto* Current=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
            if(TestNotNull(TEXT("Read migrated native save"),Current))
            {
                Passed&=TestEqual(TEXT("Copied migration commits the current profile version"),Current->Version,URogueSaveGame::CurrentVersion);
                // Validate deterministic migration changes independently, but take
                // new random boards from the actual committed migration. Running
                // MigrateState again would invent a different valid board oracle.
                FRogueQuestSaveData ExpectedQuests=Original->Quests;
                if(ExpectedQuests.BoardRevision==0)
                    for(const auto& Definition:RogueQuests::Catalog())
                        if(RogueQuests::IsRevealed(Original->Quests,Definition.Id))ExpectedQuests.LegacyRevealedQuests.AddUnique(Definition.Id);
                if(ExpectedQuests.CatalogRevision==0)
                {
                    for(auto& Progress:ExpectedQuests.Progress)
                        if(const auto* Definition=RogueQuests::Find(Progress.Id))
                            Progress.Progress=Progress.bCompleted?Definition->Target:FMath::Min(Progress.Progress,Definition->Target-1);
                    if(ExpectedQuests.ActiveRun.RunId.IsValid())ExpectedQuests.RecordedRuns.AddUnique(ExpectedQuests.ActiveRun.RunId);
                    ExpectedQuests.ActiveRun=FRogueQuestRunSnapshot();
                    ExpectedQuests.CatalogRevision=RogueQuests::CurrentCatalogRevision;
                }
                bool ExistingBoardsExact=true;
                for(const auto& Board:Original->Quests.Boards)
                {
                    const auto* Actual=Current->Quests.Boards.FindByPredicate([&](const auto& Candidate){return Candidate.BoardId==Board.BoardId;});
                    ExistingBoardsExact&=Actual&&SameStruct(FRogueQuestBoardState::StaticStruct(),&Board,Actual);
                }
                ExpectedQuests.Boards=Current->Quests.Boards;
                ExpectedQuests.BoardRevision=RogueQuests::CurrentBoardRevision;
                const FRogueDealerStock ExpectedDealer=Original->DealerStock;
                NewFeaturesEmpty=ExistingBoardsExact&&RogueQuests::IsValidState(Current->Quests)&&
                    SameStruct(FRogueQuestSaveData::StaticStruct(),&ExpectedQuests,&Current->Quests)&&
                    SameStruct(FRogueDealerStock::StaticStruct(),&ExpectedDealer,&Current->DealerStock);
                Passed&=TestTrue(TEXT("Migration preserves quests and dealer stock without repaying rewards or rerolling"),NewFeaturesEmpty);
                FirstMigratedQuests=Current->Quests;CapturedFirstMigration=true;
                FString ExpectedText,ActualText;
                FRogueAccountSaveData::StaticStruct()->ExportText(ExpectedText,&ExpectedAccount,nullptr,nullptr,PPF_None,nullptr);
                FRogueAccountSaveData::StaticStruct()->ExportText(ActualText,&Current->Account,nullptr,nullptr,PPF_None,nullptr);
                RetainedExactly=ExpectedText==ActualText&&ExpectedCharacters.Num()==Current->Characters.Num();
                for(const auto& Expected:ExpectedCharacters)
                {
                    const auto* Actual=Current->Characters.FindByPredicate([&](const FRogueCharacterSaveData& C){return C.CharacterId==Expected.CharacterId;});
                    if(!Actual) { RetainedExactly=false; continue; }
                    ExpectedText.Reset(); ActualText.Reset();
                    FRogueCharacterSaveData::StaticStruct()->ExportText(ExpectedText,&Expected,nullptr,nullptr,PPF_None,nullptr);
                    FRogueCharacterSaveData::StaticStruct()->ExportText(ActualText,Actual,nullptr,nullptr,PPF_None,nullptr);
                    RetainedExactly&=ExpectedText==ActualText;
                }
                Passed&=TestTrue(TEXT("All inventory, equipment, difficulty, charges, forge state and receipts are retained exactly"),RetainedExactly);
            }
            else Passed=false;
            auto* Again=URogueProgression::CreateTransientProfile(GI); Again->SaveSlot=Slot;
            ReloadExact=Again->LoadProfile()&&int64(Again->Obols)==ExpectedBank;
            for(const auto& Character:ExpectedCharacters)
            {
                int32 Spent=0;for(const auto& Purchase:Character.TalentPurchases)Spent+=Purchase.Rank;
                ReloadExact&=Again->GetCharacterExperience(Character.CharacterId)==Character.CharacterExperience&&Again->GetSpentTalentPoints(Character.CharacterId)==Spent;
            }
            ReloadExact&=Again->Inventory.Num()==InventoryCount;
            if(ReloadExact&&Again->Save())
            {
                const auto* RoundTrip=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
                ReloadExact=RoundTrip&&RoundTrip->ActiveCharacterId==Original->ActiveCharacterId&&
                    SameStruct(FRogueAccountSaveData::StaticStruct(),&ExpectedAccount,&RoundTrip->Account)&&
                    RoundTrip->Characters.Num()==ExpectedCharacters.Num();
                if(RoundTrip)
                {
                    for(const auto& Expected:ExpectedCharacters)
                    {
                        const auto* Actual=RoundTrip->Characters.FindByPredicate([&](const auto& C){return C.CharacterId==Expected.CharacterId;});
                        ReloadExact&=Actual&&SameStruct(FRogueCharacterSaveData::StaticStruct(),&Expected,Actual);
                    }
                    const FRogueDealerStock ExpectedDealer=Original->DealerStock;
                    ReloadExact&=CapturedFirstMigration&&SameStruct(FRogueQuestSaveData::StaticStruct(),&FirstMigratedQuests,&RoundTrip->Quests)&&
                        SameStruct(FRogueDealerStock::StaticStruct(),&ExpectedDealer,&RoundTrip->DealerStock);
                }
            }
            else ReloadExact=false;
            Passed&=TestTrue(TEXT("Current-version reload and save retain every account and character field without another refund"),ReloadExact);
        }
        const bool InputUnchanged=FFileHelper::LoadFileToArray(AfterBytes,*Path)&&OriginalBytes==AfterBytes;
        Passed&=TestTrue(TEXT("Input backup bytes are unchanged"),InputUnchanged);
        AllPassed&=Passed;
        Rows.Add(FString::Printf(TEXT("{\"input\":%s,\"version\":%d,\"characters\":%d,\"inventoryItems\":%d,\"oldTalentPurchases\":%d,\"talentRefund\":%lld,\"difficultyRefund\":%lld,\"obolsBefore\":%d,\"obolsAfter\":%d,\"difficultyRows\":%d,\"blessingRanks\":%d,\"pendingForges\":%d,\"rewardReceipts\":%d,\"retainedDataExact\":%s,\"backupExact\":%s,\"reloadExact\":%s,\"newFeaturesEmpty\":%s,\"inputUnchanged\":%s,\"passed\":%s}"),
            *Quote(Path),Version,Original->Characters.Num(),InventoryCount,TalentPurchases,TalentRefund,DifficultyRefund,Original->Account.Obols,Loaded->Obols,
            Original->Account.DifficultyUpgrades.Num(),BlessingRanks,PendingForges,Original->Account.RewardedRuns.Num(),
            RetainedExactly?TEXT("true"):TEXT("false"),BackupExact?TEXT("true"):TEXT("false"),ReloadExact?TEXT("true"):TEXT("false"),NewFeaturesEmpty?TEXT("true"):TEXT("false"),InputUnchanged?TEXT("true"):TEXT("false"),Passed?TEXT("true"):TEXT("false")));
        AddInfo(FString::Printf(TEXT("Copied v%d profile: %d characters, %d items, %d paid talents, exact talent refund %lld obols; passed=%d"),Version,Original->Characters.Num(),InventoryCount,TalentPurchases,TalentRefund,Passed));
    }
    FString ReportPath=FPaths::ProjectSavedDir()/TEXT("Validation/CopiedProfileMigration.json");
    FParse::Value(FCommandLine::Get(),TEXT("RogueCopiedProfileReport="),ReportPath);
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath),true);
    const FString Report=TEXT("{\"passed\":")+FString(AllPassed?TEXT("true"):TEXT("false"))+TEXT(",\"fixtures\":[\n")+FString::Join(Rows,TEXT(",\n"))+TEXT("\n]}\n");
    AllPassed&=TestTrue(TEXT("Write copied-profile verification evidence"),FFileHelper::SaveStringToFile(Report,*ReportPath));
    return AllPassed;
}
#endif
