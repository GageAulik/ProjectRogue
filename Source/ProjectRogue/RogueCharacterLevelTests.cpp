#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "RogueInventoryTestHelpers.h"
#include "RogueLegacyTalents.h"
#include "RogueCharacterDefinition.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCharacterLevelTest,"ProjectRogue.Progression.CharacterLevelRewards",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRankedTalentTest,"ProjectRogue.Progression.RankedTalentTransactions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTalentLevelMigrationTest,"ProjectRogue.Progression.VersionNineTalentMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCharacterExperienceMigrationTest,"ProjectRogue.Progression.VersionTwelveCharacterExperienceMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRunCharacterExperienceTest,"ProjectRogue.Progression.RunCharacterExperienceOutcomes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueCharacterLevelTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_CharacterXP_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI); P->SaveSlot=Slot;
    TestEqual(TEXT("New character begins at permanent level one"),P->GetCharacterLevel(),1);
    TestEqual(TEXT("Level one grants one talent point"),P->GetAvailableTalentPoints(),1);
    TestEqual(TEXT("First permanent level costs two hundred XP"),P->GetExperienceForCharacterLevel(2),int64(200));
    TestEqual(TEXT("Level fifty takes roughly twice the original total XP"),P->GetExperienceForCharacterLevel(50),int64(68633));
    int64 PreviousCost=0;
    for(int32 Level=2;Level<=P->GetCharacterLevelLimit();++Level)
    {
        const int64 Threshold=P->GetExperienceForCharacterLevel(Level);
        const int64 Cost=Threshold-P->GetExperienceForCharacterLevel(Level-1);
        TestEqual(TEXT("Every exact threshold grants its matching level"),P->CharacterLevelFromExperience(Threshold),Level);
        TestEqual(TEXT("One XP below a threshold stays at the earlier level"),P->CharacterLevelFromExperience(Threshold-1),Level-1);
        if(PreviousCost>0) TestTrue(TEXT("Successive costs grow gently near 6.7 percent"),double(Cost)/PreviousCost>1.062&&double(Cost)/PreviousCost<1.072);
        PreviousCost=Cost;
    }
    const int64 FirstThreshold=P->GetExperienceForCharacterLevel(2);
    TestTrue(TEXT("XP below the next threshold is retained"),P->AwardRun(FGuid::NewGuid(),0,{},FirstThreshold-1));
    TestEqual(TEXT("Level stays one before the threshold"),P->GetCharacterLevel(),1);
    const FGuid Boundary=FGuid::NewGuid();
    TestTrue(TEXT("Crossing a threshold awards one level"),P->AwardRun(Boundary,7,{},1));
    TestEqual(TEXT("The exact threshold reaches level two"),P->GetCharacterLevel(),2);
    TestEqual(TEXT("The second point is immediately available"),P->GetAvailableTalentPoints(),2);
    TestFalse(TEXT("A repeated run receipt cannot grant XP twice"),P->AwardRun(Boundary,7,{},10000));
    TestEqual(TEXT("Repeated receipt retains exact XP"),P->GetCharacterExperience(),FirstThreshold);
    TestTrue(TEXT("Other character can be inspected independently"),P->SelectCharacter(TEXT("Hecate")));
    TestEqual(TEXT("Hecate does not inherit another character's XP"),P->GetCharacterLevel(),1);
    TestTrue(TEXT("A late reward credits the character who played"),P->AwardRun(FGuid::NewGuid(),0,{},1000,TEXT("FallenHoplite")));
    TestEqual(TEXT("Crediting another character does not change selection"),P->GetActiveCharacterId(),FName(TEXT("Hecate")));
    TestEqual(TEXT("Other character receives the exact additional XP"),P->GetCharacterExperience(TEXT("FallenHoplite")),FirstThreshold+1000);
    TestEqual(TEXT("Current character remains at zero XP"),P->GetCharacterExperience(),int64(0));
    const FGuid CapReceipt=FGuid::NewGuid();
    TestTrue(TEXT("Large earned XP safely reaches the permanent cap"),P->AwardRun(CapReceipt,0,{},MAX_int64));
    TestEqual(TEXT("Permanent level caps at fifty"),P->GetCharacterLevel(),50);
    TestEqual(TEXT("Permanent XP caps without overflowing"),P->GetCharacterExperience(),P->GetExperienceForCharacterLevel(50));
    TestEqual(TEXT("Fifty is the total lifetime point budget"),P->GetEarnedTalentPoints(),50);
    TestFalse(TEXT("Negative XP is rejected"),P->AwardRun(FGuid::NewGuid(),0,{},-1));
    auto* Q=URogueProgression::CreateTransientProfile(GI); Q->SaveSlot=Slot;
    TestTrue(TEXT("Both characters' permanent XP reloads"),Q->LoadProfile());
    TestEqual(TEXT("Off-character XP survives save"),Q->GetCharacterExperience(TEXT("FallenHoplite")),FirstThreshold+1000);
    TestFalse(TEXT("Reloaded receipt still rejects duplicate XP"),Q->AwardRun(CapReceipt,0,{},100));
    TestEqual(TEXT("Reloaded earned point budget remains fifty"),Q->GetAvailableTalentPoints(),50);
    return true;
}

bool FRogueRankedTalentTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_RankedTalents_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI); P->SaveSlot=Slot;
    P->AwardRun(FGuid::NewGuid(),200,{},P->GetExperienceForCharacterLevel(12));
    const int32 Root=P->FindTalentIndex(TEXT("Hoplite.BronzeDiscipline"));
    if(!TestTrue(TEXT("Representative five-rank talent exists"),Root!=INDEX_NONE&&P->GetTalents()[Root].MaxRank==5)) return false;
    const auto BasicDamage=[&](){const FRogueStats Stats=P->CalculateStats({});return Stats.Damage*Stats.BasicAttackDamageMultiplier;};
    const float BaseDamage=BasicDamage();
    TestTrue(TEXT("Rank one purchases"),P->BuyTalent(Root));
    const float OneRankGain=BasicDamage()-BaseDamage;
    TestTrue(TEXT("The first rank increases actual basic attack damage"),OneRankGain>0.f);
    for(int32 Rank=2;Rank<=5;++Rank) TestTrue(TEXT("One click purchases the next rank"),P->BuyTalent(Root));
    TestTrue(TEXT("Five ranks apply five times the actual stat gain"),FMath::IsNearlyEqual(BasicDamage()-BaseDamage,5*OneRankGain,.001f));
    TestTrue(TEXT("HasTalent remains true above rank one"),P->HasTalent(TEXT("Hoplite.BronzeDiscipline")));
    TestEqual(TEXT("Five ranks in one node count as five earlier-tier points"),P->GetEarlierTierSpentPoints(1),5);
    TestEqual(TEXT("Available and earned values remain independent"),P->GetAvailableTalentPoints(),7);
    TestEqual(TEXT("Earned counter remains twelve"),P->GetEarnedTalentPoints(),12);
    TestEqual(TEXT("Rank purchases retain the entire obol wallet"),P->Obols,200);
    TestFalse(TEXT("A maxed rank cannot spend another point"),P->BuyTalent(Root));
    auto* Reload=URogueProgression::CreateTransientProfile(GI); Reload->SaveSlot=Slot;
    TestTrue(TEXT("Rank five survives native serialization"),Reload->LoadProfile()&&Reload->GetTalentRank(TEXT("Hoplite.BronzeDiscipline"))==5);
    const auto OriginalXP=P->GetCharacterExperience(); const int32 OriginalBank=P->Obols;
    TArray<uint8> Before,After; UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
    const FString ItemName=P->Inventory[0].Name; P->Inventory[0].Name.Empty();
    TestFalse(TEXT("Invalid durable save rolls reset back"),P->RespecTalents());
    TestEqual(TEXT("Failed reset retains every rank"),P->GetTalentRank(TEXT("Hoplite.BronzeDiscipline")),5);
    TestEqual(TEXT("Failed reset retains the exact bank"),P->Obols,OriginalBank);
    TestTrue(TEXT("Failed reset leaves on-disk data byte exact"),UGameplayStatics::LoadDataFromSlot(After,Slot,0)&&Before==After);
    P->Inventory[0].Name=ItemName;
    TestTrue(TEXT("Valid reset charges and persists atomically"),P->RespecTalents());
    TestEqual(TEXT("Reset costs ten obols per allocated rank"),P->Obols,150);
    TestEqual(TEXT("Reset preserves character XP"),P->GetCharacterExperience(),OriginalXP);
    TestEqual(TEXT("Reset restores all twelve earned points"),P->GetAvailableTalentPoints(),12);
    Reload=URogueProgression::CreateTransientProfile(GI); Reload->SaveSlot=Slot;
    TestTrue(TEXT("Reset wallet and allocations reload together"),Reload->LoadProfile()&&Reload->Obols==150&&Reload->GetSpentTalentPoints()==0);
    TestTrue(TEXT("An inspected character buys through its owner"),P->BuyCharacterTalent(TEXT("Hecate"),P->FindTalentIndex(TEXT("Hecate.FirstFlame"))));
    TestEqual(TEXT("Inspected purchase does not switch selected character"),P->GetActiveCharacterId(),FName(TEXT("FallenHoplite")));
    TestEqual(TEXT("Inspected character alone spends its point"),P->GetSpentTalentPoints(TEXT("Hecate")),1);
    TestTrue(TEXT("Inspected character resets through its owner"),P->RespecCharacterTalents(TEXT("Hecate")));
    TestEqual(TEXT("Inspected reset charges the shared bank"),P->Obols,140);
    TestEqual(TEXT("Selected character's earned points remain untouched"),P->GetAvailableTalentPoints(),12);
    return true;
}

bool FRogueTalentLevelMigrationTest::RunTest(const FString& Parameters)
{
    for(int32 Version:{5,6,7,8})
    {
        const FString Slot=TEXT("ProjectRogue_V9Migration_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        const FString Backup=Slot+FString::Printf(TEXT("_v%d_backup"),Version);
        ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); UGameplayStatics::DeleteGameInSlot(Backup,0); };
        auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI); P->Obols=10000;
        for(const auto* D:P->GetAvailableCharacters()) P->SelectCharacter(D->CharacterId);
        P->SelectCharacter(TEXT("Hecate"));
        P->PurchaseBlessingCapacity(TEXT("Hecate"),RogueSanctuaryUpgrades::BlessingCatalog()[0].Id);
        if(Version==8) P->PurchaseDifficultyRank(RogueSanctuaryUpgrades::DifficultyCatalog()[0].Id);
        FRandomStream Random(159); const auto Relic=P->GenerateNamedItem(Random,8,TEXT("HecatesJudgment"));
        P->Inventory.Add(Relic); P->BeginReroll(P->FindItemIndex(Relic.Id),0);
        const FGuid Receipt=FGuid::NewGuid(); P->AwardRun(Receipt,19,{});
        P->StoreActiveCharacter();
        auto* Legacy=NewObject<URogueSaveGame>(); Legacy->Version=Version; Legacy->ActiveCharacterId=P->GetActiveCharacterId();
        Legacy->Characters=P->CharacterProfiles; Legacy->Account.Obols=P->Obols;
        RogueInventoryFixtures::PopulateLegacyInventories(*Legacy,P->Inventory);
        Legacy->Account.RewardedRuns=P->RewardedRuns.Array(); Legacy->Account.DifficultyUpgrades=P->DifficultyUpgrades;
        int32 Refund=0;
        for(auto& Character:Legacy->Characters)
        {
            if(Version==5) Character.Equipped.SetNum(4);
            const int32 Start=RogueLegacyTalents::Ids().IndexOfByPredicate([&](FName Id)
            { return RogueLegacyTalents::CharacterForIndex(RogueLegacyTalents::Ids().IndexOfByKey(Id))==Character.CharacterId; });
            for(int32 Offset:{0,1})
            {
                FRogueTalentPurchase Paid; Paid.TalentId=RogueLegacyTalents::Ids()[Start+Offset]; Paid.PaidCost=37+Offset*52;
                Character.TalentPurchases.Add(Paid); Refund+=Paid.PaidCost;
            }
        }
        const int32 Bank=Legacy->Account.Obols; const auto OriginalCharacters=Legacy->Characters;
        TestTrue(TEXT("Historical fixture writes to isolated slot"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
        TArray<uint8> Original,BackedUp; UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
        auto* Q=URogueProgression::CreateTransientProfile(GI); Q->SaveSlot=Slot;
        if(!TestTrue(TEXT("Supported historical profile migrates to ranked talents"),Q->LoadProfile())) continue;
        TestEqual(TEXT("Every recorded historical price refunds exactly once"),Q->Obols,Bank+Refund);
        TestTrue(TEXT("Migration creates a byte-exact original backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Original==BackedUp);
        auto* NewData=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if(!TestNotNull(TEXT("Migrated profile is readable"),NewData)) continue;
        TestEqual(TEXT("Migration commits the current schema"),NewData->Version,URogueSaveGame::CurrentVersion);
        TestTrue(TEXT("Old run receipt remains protected"),NewData->Account.RewardedRuns.Contains(Receipt));
        for(auto Expected:OriginalCharacters)
        {
            Expected.TalentPurchases.Reset(); Expected.Equipped.SetNum(P->GetEquipmentSlotCount());
            for(const auto& Item:Expected.Inventory)
                TestTrue(TEXT("Migrated shared inventory retains each legacy item"),NewData->Account.Inventory.ContainsByPredicate([&](const FRogueItem& I){return I.Id==Item.Id;}));
            Expected.Inventory.Reset();
            const auto* Actual=NewData->Characters.FindByPredicate([&](const auto& C){return C.CharacterId==Expected.CharacterId;});
            if(!TestNotNull(TEXT("Every character survives migration"),Actual)) continue;
            FString A,B; FRogueCharacterSaveData::StaticStruct()->ExportText(A,&Expected,nullptr,nullptr,PPF_None,nullptr);
            FRogueCharacterSaveData::StaticStruct()->ExportText(B,Actual,nullptr,nullptr,PPF_None,nullptr);
            TestEqual(TEXT("Inventory, equipment, forge state and blessing purchases stay exact"),B,A);
            TestEqual(TEXT("Migration starts permanent XP at its known baseline"),Q->GetCharacterLevel(Expected.CharacterId),1);
            TestEqual(TEXT("Legacy obol allocations do not mint extra earned points"),Q->GetAvailableTalentPoints(Expected.CharacterId),1);
        }
        auto* Again=URogueProgression::CreateTransientProfile(GI); Again->SaveSlot=Slot;
        TestTrue(TEXT("Migrated file loads without migrating again"),Again->LoadProfile());
        TestEqual(TEXT("Reload cannot refund old purchases twice"),Again->Obols,Bank+Refund);
        TestFalse(TEXT("Historical receipt remains idempotent after migration"),Again->AwardRun(Receipt,19,{},500));
        // An impossible full refund must protect the original instead of clipping currency.
        Legacy->Account.Obols=1000000000;
        TestTrue(TEXT("Overflow fixture writes"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
        UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
        auto* Rejected=URogueProgression::CreateTransientProfile(GI); Rejected->SaveSlot=Slot;
        AddExpectedError(TEXT("ProjectRogue profile could not be read or has an unsupported version"),EAutomationExpectedErrorFlags::Contains,1);
        TestFalse(TEXT("Migration refuses to lose any part of a refund"),Rejected->LoadProfile());
        TestFalse(TEXT("Failed migration cannot overwrite the old profile"),Rejected->Save());
        TestTrue(TEXT("Rejected migration remains byte exact"),UGameplayStatics::LoadDataFromSlot(BackedUp,Slot,0)&&Original==BackedUp);
    }
    return true;
}

bool FRogueCharacterExperienceMigrationTest::RunTest(const FString& Parameters)
{
    const auto OldThreshold=[](int32 Level)->int64
    {const int64 Steps=Level-1;return 100*Steps+25*Steps*(Steps-1)/2;};
    const FName Characters[]={TEXT("FallenHoplite"),TEXT("Hecate"),TEXT("Atalanta"),TEXT("StyxWolf")};
    const int32 Levels[]={5,12,49,50};
    const int64 OldXP[]={OldThreshold(5),OldThreshold(12)+187,OldThreshold(50)-1,OldThreshold(50)};
    for(int32 Version:{9,10,11,12})
    {
        const FString Slot=TEXT("ProjectRogue_XPCurveMigration_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        const FString Backup=Slot+FString::Printf(TEXT("_v%d_backup"),Version);
        ON_SCOPE_EXIT {UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(Backup,0);};
        auto* GI=NewObject<UGameInstance>();auto* Seed=URogueProgression::CreateTransientProfile(GI);Seed->SaveSlot=Slot;
        for(FName Character:Characters) Seed->SelectCharacter(Character);
        Seed->SelectCharacter(Characters[0]);
        const FGuid Receipt=FGuid::NewGuid();
        Seed->AwardRun(Receipt,29,{},Seed->GetExperienceForCharacterLevel(5));
        const int32 Talent=Seed->FindTalentIndex(TEXT("Hoplite.BronzeDiscipline"));
        for(int32 Rank=0;Rank<5;++Rank)
            if(!TestTrue(TEXT("Fixture spends every earned talent point"),Seed->BuyTalent(Talent))) return false;
        if(!TestTrue(TEXT("Current profile shell saves"),Seed->Save())) return false;
        auto* Legacy=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if(!TestNotNull(TEXT("Migration fixture shell loads"),Legacy)) return false;
        const auto ExpectedAccount=Legacy->Account;
        Legacy->Version=Version;
        TArray<int64> ExpectedXP;
        for(int32 Index=0;Index<UE_ARRAY_COUNT(Characters);++Index)
        {
            auto* Character=Legacy->Characters.FindByPredicate([&](const auto& C){return C.CharacterId==Characters[Index];});
            if(!TestNotNull(TEXT("All four saved characters exist"),Character)) return false;
            Character->CharacterExperience=OldXP[Index];
            const int64 NewFloor=Seed->GetExperienceForCharacterLevel(Levels[Index]);
            int64 Progress=0;
            if(Levels[Index]<50)
                Progress=(OldXP[Index]-OldThreshold(Levels[Index]))*
                    (Seed->GetExperienceForCharacterLevel(Levels[Index]+1)-NewFloor)/
                    (OldThreshold(Levels[Index]+1)-OldThreshold(Levels[Index]));
            ExpectedXP.Add(NewFloor+Progress);
        }
        if(Version<=11) for(auto& Character:Legacy->Characters) Character.Equipped.SetNum(8);
        if(Version==9) RogueInventoryFixtures::PopulateLegacyInventories(*Legacy,ExpectedAccount.Inventory);
        if(!TestTrue(TEXT("Historical XP fixture writes"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0))) return false;
        TArray<uint8> Original,BackedUp;UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
        auto* Migrated=URogueProgression::CreateTransientProfile(GI);Migrated->SaveSlot=Slot;
        if(!TestTrue(TEXT("Each supported XP schema migrates successfully"),Migrated->LoadProfile())) continue;
        TestTrue(TEXT("Original profile backup remains byte exact"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&BackedUp==Original);
        auto* Current=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if(!TestNotNull(TEXT("Migrated native profile is readable"),Current)) return false;
        TestEqual(TEXT("Migration writes the current schema"),Current->Version,URogueSaveGame::CurrentVersion);
        TestEqual(TEXT("Selected character is preserved"),Current->ActiveCharacterId,Legacy->ActiveCharacterId);
        auto ExpectedAccountComparison=ExpectedAccount,ActualAccountComparison=Current->Account;
        if(Version==9)
        {
            // Consolidating per-character inventories can change collection order.
            const auto BySavedId=[](const FRogueItem& A,const FRogueItem& B)
            {return A.Id.ToString(EGuidFormats::Digits)<B.Id.ToString(EGuidFormats::Digits);};
            ExpectedAccountComparison.Inventory.Sort(BySavedId);
            ActualAccountComparison.Inventory.Sort(BySavedId);
        }
        FString ExpectedText,ActualText;
        FRogueAccountSaveData::StaticStruct()->ExportText(ExpectedText,&ExpectedAccountComparison,nullptr,nullptr,PPF_None,nullptr);
        FRogueAccountSaveData::StaticStruct()->ExportText(ActualText,&ActualAccountComparison,nullptr,nullptr,PPF_None,nullptr);
        TestEqual(TEXT("Currency, equipment and run receipts remain exact"),ActualText,ExpectedText);
        for(int32 Index=0;Index<UE_ARRAY_COUNT(Characters);++Index)
        {
            TestEqual(TEXT("Migration preserves every permanent level"),Migrated->GetCharacterLevel(Characters[Index]),Levels[Index]);
            TestEqual(TEXT("Migration preserves fractional progress to the nearest lower XP"),Migrated->GetCharacterExperience(Characters[Index]),ExpectedXP[Index]);
            const auto* Before=Legacy->Characters.FindByPredicate([&](const auto& C){return C.CharacterId==Characters[Index];});
            const auto* After=Current->Characters.FindByPredicate([&](const auto& C){return C.CharacterId==Characters[Index];});
            if(!TestNotNull(TEXT("Migrated character keeps its saved identity"),After)) continue;
            auto Expected=*Before;Expected.CharacterExperience=ExpectedXP[Index];Expected.Inventory.Reset();Expected.Equipped.SetNum(9);
            ExpectedText.Reset();ActualText.Reset();
            FRogueCharacterSaveData::StaticStruct()->ExportText(ExpectedText,&Expected,nullptr,nullptr,PPF_None,nullptr);
            FRogueCharacterSaveData::StaticStruct()->ExportText(ActualText,After,nullptr,nullptr,PPF_None,nullptr);
            TestEqual(TEXT("Only XP and earlier schema changes affect each character"),ActualText,ExpectedText);
        }
        TestEqual(TEXT("A fully spent talent allocation survives the new curve"),Migrated->GetTalentRank(TEXT("Hoplite.BronzeDiscipline")),5);
        TestEqual(TEXT("Migration cannot grant extra available talent points"),Migrated->GetAvailableTalentPoints(),0);
        auto* Reload=URogueProgression::CreateTransientProfile(GI);Reload->SaveSlot=Slot;
        if(!TestTrue(TEXT("Migrated profile reloads without another conversion"),Reload->LoadProfile())) return false;
        for(int32 Index=0;Index<UE_ARRAY_COUNT(Characters);++Index)
            TestEqual(TEXT("Current schema never rescales XP twice"),Reload->GetCharacterExperience(Characters[Index]),ExpectedXP[Index]);
        TestFalse(TEXT("Old run receipt cannot award XP again"),Reload->AwardRun(Receipt,29,{},999));
        TestTrue(TEXT("Reload leaves the historical backup unchanged"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&BackedUp==Original);
        for(int64 InvalidXP:{int64(-1),OldThreshold(50)+1,int64(MAX_int64)})
        {
            Legacy->Characters[0].CharacterExperience=InvalidXP;
            if(!TestTrue(TEXT("Invalid historical XP fixture writes"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0))) return false;
            UGameplayStatics::LoadDataFromSlot(Original,Slot,0);
            auto* Rejected=URogueProgression::CreateTransientProfile(GI);Rejected->SaveSlot=Slot;
            AddExpectedError(TEXT("ProjectRogue profile could not be read or has an unsupported version"),EAutomationExpectedErrorFlags::Contains,1);
            TestFalse(TEXT("Invalid old XP is rejected before conversion"),Rejected->LoadProfile());
            TestFalse(TEXT("Rejected old XP cannot be overwritten"),Rejected->Save());
            TestTrue(TEXT("Rejected source bytes remain intact"),UGameplayStatics::LoadDataFromSlot(BackedUp,Slot,0)&&BackedUp==Original);
        }
    }
    return true;
}

bool FRogueRunCharacterExperienceTest::RunTest(const FString& Parameters)
{
    if(!GEngine) return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Isolated run world exists"),World)) return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    auto* GI=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=GI; World->SetGameInstance(GI);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Mode=World->SpawnActor<ARogueGameMode>(); auto* Hero=World->SpawnActor<ARogueHero>();
    if(!TestNotNull(TEXT("Run fixture spawns"),Mode)||!Hero) return false;
    Mode->Hero=Hero; Mode->Progression=URogueProgression::CreateTransientProfile(GI);
    for(int32 Outcome=0;Outcome<3;++Outcome)
    {
        Mode->Phase=ERoguePhase::Playing; Mode->RunId=FGuid::NewGuid(); Mode->RunCharacterId=TEXT("FallenHoplite");
        Mode->RunTime=60; Mode->Kills=20; Mode->RunObols=0; Mode->RunLoot.Reset(); Mode->Level=7; Mode->Experience=4;
        Hero->Health=Outcome==0?0.f:100.f;
        const auto Before=Mode->Progression->GetCharacterExperience();
        Mode->EndRun(Outcome==2);
        const int64 Expected=Outcome==2?276:26;
        TestEqual(TEXT("Defeat, retreat and victory award their earned permanent XP"),Mode->Progression->GetCharacterExperience()-Before,Expected);
        TestEqual(TEXT("Permanent XP does not consume the run's XP remainder"),Mode->Experience,int64(4));
        TestEqual(TEXT("Permanent levels do not replace run levels"),Mode->Level,7);
        Mode->EndRun(Outcome==2);
        TestEqual(TEXT("Repeated run ending cannot award permanent XP again"),Mode->Progression->GetCharacterExperience()-Before,Expected);
    }
    return true;
}
#endif
