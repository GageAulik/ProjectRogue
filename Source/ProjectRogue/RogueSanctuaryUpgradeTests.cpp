#if WITH_DEV_AUTOMATION_TESTS
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "RogueInventoryTestHelpers.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "RogueGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSanctuaryUpgradeTest,"ProjectRogue.Sanctuary.RefundableDifficultyPurchasesAndRollback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSanctuaryUpgradeTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_UpgradeTest_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI);
    P->SaveSlot=Slot; P->Obols=100000;
    const FName Active=P->GetActiveCharacterId(); const auto Equipment=P->Equipped;
    const int32 Price=P->GetDifficultyPurchaseCost(TEXT("EnemyHealth"));
    TestTrue(TEXT("Account difficulty rank purchases"),P->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Exact next-rank cost charged once"),P->Obols,100000-Price);
    TestEqual(TEXT("Purchase immediately enables its rank"),P->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
    TestFalse(TEXT("Cannot select unowned rank"),P->SelectDifficultyRank(TEXT("EnemyHealth"),2));
    TestTrue(TEXT("Compatibility selection accepts unchanged rank"),P->SelectDifficultyRank(TEXT("EnemyHealth"),1));
    const auto Snapshot=P->GetDifficultyEffects();
    TestTrue(TEXT("Selected health and rarity effects are real"),FMath::IsNearlyEqual(Snapshot.HealthMultiplier,1.2f)&&FMath::IsNearlyEqual(Snapshot.EquipmentRarityWeightBonus,.12f));
    TestFalse(TEXT("Free selection cannot bypass a refund transaction"),P->SelectDifficultyRank(TEXT("EnemyHealth"),0));
    TestEqual(TEXT("Actual paid cost is refundable"),P->GetDifficultyRefundAmount(TEXT("EnemyHealth")),Price);
    TestTrue(TEXT("Removing rank returns the full cost"),P->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Buy and refund conserve obols"),P->Obols,100000);
    TestEqual(TEXT("Refund removes active difficulty"),P->GetDifficultyEffects().HealthMultiplier,1.f);
    TestEqual(TEXT("Detached run snapshot does not change after refund"),Snapshot.HealthMultiplier,1.2f);
    TestFalse(TEXT("Zero rank cannot refund twice"),P->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestTrue(TEXT("Refunded rank can be purchased again"),P->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    TestTrue(TEXT("Inactive character receives permanent reroll capacity"),P->PurchaseBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingReroll")));
    TestEqual(TEXT("Only targeted character capacity increases"),P->GetBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingReroll")),1);
    TestEqual(TEXT("Active character capacity remains distinct"),P->GetBlessingCapacity(Active,TEXT("BlessingReroll")),0);
    TestTrue(TEXT("Browse purchase preserves active hero and equipment"),P->GetActiveCharacterId()==Active&&P->Equipped==Equipment);
    auto* View=P->CreateCharacterView(TEXT("StyxWolf"));
    TestTrue(TEXT("Read-only character view includes permanent capacity"),View&&View->GetBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingReroll"))==1);
    auto* Reload=URogueProgression::CreateTransientProfile(GI); Reload->SaveSlot=Slot;
    TestTrue(TEXT("Permanent upgrades reload"),Reload->LoadProfile());
    TestEqual(TEXT("Account rank persists"),Reload->GetDifficultyUnlockedRank(TEXT("EnemyHealth")),1);
    TestEqual(TEXT("Active purchased rank persists"),Reload->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
    TestEqual(TEXT("Actual paid price persists"),Reload->GetDifficultyRefundAmount(TEXT("EnemyHealth")),Price);
    TestEqual(TEXT("Inactive capacity persists"),Reload->GetBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingReroll")),1);
    TestTrue(TEXT("Character switching restores its purchased capacity"),Reload->SelectCharacter(TEXT("StyxWolf")));
    TestEqual(TEXT("Switched capacity is unchanged"),Reload->GetBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingReroll")),1);
    const int32 Bank=Reload->Obols; TArray<uint8> Before,After;
    UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
    const int32 OldItemLevel=Reload->Inventory[0].ItemLevel; Reload->Inventory[0].ItemLevel=0;
    TestFalse(TEXT("Save validation failure rejects difficulty purchase"),Reload->PurchaseDifficultyRank(TEXT("EnemyDamage")));
    TestEqual(TEXT("Failed account purchase restores obols"),Reload->Obols,Bank);
    TestEqual(TEXT("Failed account purchase restores rank"),Reload->GetDifficultyUnlockedRank(TEXT("EnemyDamage")),0);
    TestFalse(TEXT("Save failure rejects refund"),Reload->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Failed refund restores bank"),Reload->Obols,Bank);
    TestEqual(TEXT("Failed refund restores active rank"),Reload->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
    TestEqual(TEXT("Failed refund restores paid-price ledger"),Reload->GetDifficultyRefundAmount(TEXT("EnemyHealth")),Price);
    TestFalse(TEXT("Save failure rejects character capacity purchase"),Reload->PurchaseBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingLock")));
    TestEqual(TEXT("Failed character purchase restores obols"),Reload->Obols,Bank);
    TestEqual(TEXT("Failed character purchase restores capacity"),Reload->GetBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingLock")),0);
    TestFalse(TEXT("Failed inactive-character purchase rolls back"),Reload->PurchaseBlessingCapacity(TEXT("Hecate"),TEXT("BlessingBanish")));
    TestEqual(TEXT("Failed inactive purchase restores capacity"),Reload->GetBlessingCapacity(TEXT("Hecate"),TEXT("BlessingBanish")),0);
    TestEqual(TEXT("Failed inactive purchase restores bank"),Reload->Obols,Bank);
    TestEqual(TEXT("Failed inactive purchase preserves active character"),Reload->GetActiveCharacterId(),FName(TEXT("StyxWolf")));
    TestTrue(TEXT("Failed transactions never modify saved bytes"),UGameplayStatics::LoadDataFromSlot(After,Slot,0)&&Before==After);
    Reload->Inventory[0].ItemLevel=OldItemLevel;
#if PLATFORM_WINDOWS
    const FString CommitPath=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Slot+TEXT(".sav")));
    HANDLE CommitLock=CreateFileW(*CommitPath,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(!TestTrue(TEXT("Transaction fixture locks against atomic replacement"),CommitLock!=INVALID_HANDLE_VALUE)) return false;
    ON_SCOPE_EXIT { if(CommitLock!=INVALID_HANDLE_VALUE) CloseHandle(CommitLock); };
    TestFalse(TEXT("Real commit failure rolls back a valid purchase"),Reload->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    TestFalse(TEXT("Real commit failure rolls back a valid refund"),Reload->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Commit failure preserves balance"),Reload->Obols,Bank);
    TestEqual(TEXT("Commit failure preserves purchased active rank"),Reload->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
    TestEqual(TEXT("Commit failure preserves original paid price"),Reload->GetDifficultyRefundAmount(TEXT("EnemyHealth")),Price);
    TestTrue(TEXT("Atomic commit failures preserve exact saved bytes"),UGameplayStatics::LoadDataFromSlot(After,Slot,0)&&Before==After);
    CloseHandle(CommitLock); CommitLock=INVALID_HANDLE_VALUE;
#endif
    Reload->Obols=1000000000;
    TestFalse(TEXT("A refund cannot overflow the bank or lose part of its value"),Reload->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Overflow rejection retains rank"),Reload->GetDifficultyUnlockedRank(TEXT("EnemyHealth")),1);
    Reload->Obols=0;
    TestFalse(TEXT("Unaffordable purchase is rejected"),Reload->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    TestFalse(TEXT("Unknown upgrade is rejected"),Reload->PurchaseBlessingCapacity(TEXT("StyxWolf"),TEXT("Unknown")));
    TestFalse(TEXT("Unknown character is rejected"),Reload->PurchaseBlessingCapacity(TEXT("Unknown"),TEXT("BlessingLock")));
    TestFalse(TEXT("Unknown difficulty cannot be refunded"),Reload->RefundDifficultyRank(TEXT("Unknown")));
    // A legitimate earlier purchase can have a price different from today's catalog.
    Reload->DifficultyUpgrades[0].PaidCosts[0]=37;
    TestTrue(TEXT("Historical paid price saves independently of live catalog"),Reload->Save());
    auto* Historic=URogueProgression::CreateTransientProfile(GI); Historic->SaveSlot=Slot;
    TestTrue(TEXT("Historical price reloads"),Historic->LoadProfile());
    TestTrue(TEXT("Historical-price rank can be refunded"),Historic->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Refund uses actual paid price, never current price"),Historic->Obols,37);
    Reload->DifficultyUpgrades[0].PaidCosts[0]=Price;
    Reload->Obols=100000;
    for(const auto& Definition:RogueSanctuaryUpgrades::DifficultyCatalog())
    {
        while(Reload->GetDifficultyUnlockedRank(Definition.Id)<Definition.RankCosts.Num())
            if(!TestTrue(TEXT("Every catalog rank is purchasable"),Reload->PurchaseDifficultyRank(Definition.Id))) return false;
        TestFalse(TEXT("No purchase beyond catalog cap"),Reload->PurchaseDifficultyRank(Definition.Id));
        TestEqual(TEXT("Every purchased rank is already active"),Reload->GetDifficultySelectedRank(Definition.Id),Definition.RankCosts.Num());
    }
    const auto Full=Reload->GetDifficultyEffects();
    TestTrue(TEXT("All selected paths contribute actual effects"),Full.HealthMultiplier>1.f&&Full.DamageMultiplier>1.f&&Full.MoveSpeedMultiplier>1.f&&Full.EliteFrequencyMultiplier>1.f&&Full.ExtraProjectiles==3&&Full.EquipmentRarityWeightBonus>0.f);
    auto* SelectedReload=URogueProgression::CreateTransientProfile(GI); SelectedReload->SaveSlot=Slot;
    TestTrue(TEXT("Enabled selections reload"),SelectedReload->LoadProfile());
    TestEqual(TEXT("Enabled projectile selection persists"),SelectedReload->GetDifficultyEffects().ExtraProjectiles,3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDifficultyRefundMigrationTest,"ProjectRogue.Sanctuary.VersionSevenRefundMigrationIsAtomicAndOneTime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDifficultyRefundMigrationTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_RefundMigration_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Backup=Slot+TEXT("_v7_backup");
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); UGameplayStatics::DeleteGameInSlot(Backup,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI);
    P->Obols=10000; P->SelectCharacter(TEXT("StyxWolf"));
    P->PurchaseBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingLock")); P->StoreActiveCharacter();
    auto* Legacy=NewObject<URogueSaveGame>(); Legacy->Version=7; Legacy->ActiveCharacterId=P->GetActiveCharacterId();
    Legacy->Characters=P->CharacterProfiles; Legacy->Account.Obols=5432; Legacy->Account.RewardedRuns={FGuid::NewGuid()};
    RogueInventoryFixtures::PopulateLegacyInventories(*Legacy,P->Inventory);
    const auto AddLegacy=[&](FName Id,int32 Owned,int32 Active)
    { FRogueSanctuaryUpgradeRank R; R.UpgradeId=Id;R.Rank=Owned;R.SelectedRank=Active;Legacy->Account.DifficultyUpgrades.Add(R); };
    AddLegacy(TEXT("EnemyHealth"),3,1); AddLegacy(TEXT("EnemyDamage"),2,0); AddLegacy(TEXT("EnemySpeed"),2,2);
    TestTrue(TEXT("Write isolated genuine v7 fixture"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    TArray<uint8> Before,After,BackedUp; UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
#if PLATFORM_WINDOWS
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SaveGames")/(Slot+TEXT(".sav")));
    // Denying delete/replacement simulates a real commit failure after staging succeeds.
    HANDLE Locked=CreateFileW(*Path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(!TestTrue(TEXT("Migration fixture can be locked against replacement"),Locked!=INVALID_HANDLE_VALUE)) return false;
    ON_SCOPE_EXIT { if(Locked!=INVALID_HANDLE_VALUE) CloseHandle(Locked); };
    auto* Failed=URogueProgression::CreateTransientProfile(GI); Failed->SaveSlot=Slot;
    const int32 FailedBank=Failed->Obols;
    AddExpectedError(TEXT("ProjectRogue profile migration could not be saved safely"),EAutomationExpectedErrorFlags::Contains,1);
    TestFalse(TEXT("Failed atomic replacement rejects migration"),Failed->LoadProfile());
    TestEqual(TEXT("Failed migration never exposes an uncommitted refund"),Failed->Obols,FailedBank);
    TestFalse(TEXT("Failed migration blocks later writes"),Failed->Save());
    TestTrue(TEXT("Failed migration preserves original profile bytes"),UGameplayStatics::LoadDataFromSlot(After,Slot,0)&&Before==After);
    TestTrue(TEXT("Failed migration keeps exact v7 backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Before==BackedUp);
    CloseHandle(Locked); Locked=INVALID_HANDLE_VALUE;
#endif
    auto* Q=URogueProgression::CreateTransientProfile(GI); Q->SaveSlot=Slot;
    TestTrue(TEXT("Version-seven difficulty migrates after file is available"),Q->LoadProfile());
    TestEqual(TEXT("Only inactive purchased ranks are refunded at v7 prices"),Q->Obols,6532);
    TestEqual(TEXT("Previously selected health difficulty stays active"),Q->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
    TestEqual(TEXT("Unselected damage difficulty remains off"),Q->GetDifficultyUnlockedRank(TEXT("EnemyDamage")),0);
    TestEqual(TEXT("Fully selected speed ranks remain active"),Q->GetDifficultySelectedRank(TEXT("EnemySpeed")),2);
    TestEqual(TEXT("Retained health rank records its original paid price"),Q->GetDifficultyRefundAmount(TEXT("EnemyHealth")),100);
    TestEqual(TEXT("Retained speed rank records highest original paid price"),Q->GetDifficultyRefundAmount(TEXT("EnemySpeed")),350);
    TestEqual(TEXT("Character blessing capacity survives migration"),Q->GetBlessingCapacity(TEXT("StyxWolf"),TEXT("BlessingLock")),1);
    TestTrue(TEXT("Keiana and equipment identities survive migration"),Q->GetActiveCharacterId()==P->GetActiveCharacterId()&&Q->Equipped==P->Equipped);
    TestTrue(TEXT("Migration preserves exact original backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Before==BackedUp);
    auto* Saved=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Migrated save reads back"),Saved)) return false;
    TestEqual(TEXT("Migration persists schema eight"),Saved->Version,URogueSaveGame::CurrentVersion);
    TestTrue(TEXT("Reward receipts survive"),Saved->Account.RewardedRuns==Legacy->Account.RewardedRuns);
    TestTrue(TEXT("Repeated load succeeds without refunding again"),Q->LoadProfile());
    TestEqual(TEXT("Repeated load never duplicates the refund"),Q->Obols,6532);
    TestTrue(TEXT("New transactions remain possible after migration"),Q->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    TestTrue(TEXT("New rank refunds its actual purchase"),Q->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("Migration followed by buy/refund conserves bank"),Q->Obols,6532);
    Legacy->Account.Obols=1000000000;
    TestTrue(TEXT("Write isolated overflow migration fixture"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
    auto* Overflow=URogueProgression::CreateTransientProfile(GI); Overflow->SaveSlot=Slot;
    AddExpectedError(TEXT("ProjectRogue profile could not be read or has an unsupported version"),EAutomationExpectedErrorFlags::Contains,1);
    TestFalse(TEXT("Migration refuses a refund that would overflow instead of dropping obols"),Overflow->LoadProfile());
    TestTrue(TEXT("Overflow leaves original profile untouched"),UGameplayStatics::LoadDataFromSlot(After,Slot,0)&&Before==After);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDifficultyRunLockTest,"ProjectRogue.Sanctuary.DifficultyTransactionsRespectTheActiveRun",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDifficultyRunLockTest::RunTest(const FString& Parameters)
{
    if(!TestNotNull(TEXT("Engine for isolated game instance"),GEngine)) return false;
    auto* GI=NewObject<UGameInstance>(GEngine);
    // Give the real game-instance API a world while explicitly disabling every
    // persistent game-instance subsystem during initialization, including GUI test runs.
    const FString PreviousCommandLine=FCommandLine::Get();
    FCommandLine::Append(TEXT(" -RogueDifficultyAutomation"));
    GI->InitializeStandalone();
    FCommandLine::Set(*PreviousCommandLine);
    UWorld* World=GI->GetWorld();
    ON_SCOPE_EXIT { GI->Shutdown(); if(World){World->DestroyWorld(false);GEngine->DestroyWorldContext(World);} };
    if(!TestNotNull(TEXT("Isolated game world"),World)) return false;
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL())) return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    if(!TestNotNull(TEXT("Isolated authority game mode"),Mode)) return false;
    auto* P=URogueProgression::CreateTransientProfile(GI); P->Obols=10000;
    TestFalse(TEXT("Fixture cannot write a human profile"),P->IsPersistentProfile());
    Mode->Phase=ERoguePhase::Preparation;
    TestTrue(TEXT("Preparation permits a purchase"),P->PurchaseDifficultyRank(TEXT("EnemyHealth")));
    Mode->RunDifficulty=P->GetDifficultyEffects();
    const int32 Bank=P->Obols;
    for(ERoguePhase Phase:{ERoguePhase::Playing,ERoguePhase::ChoosingBoon,ERoguePhase::Defeat,ERoguePhase::Victory})
    {
        Mode->Phase=Phase;
        TestFalse(TEXT("Outside sanctuary a purchase is rejected"),P->PurchaseDifficultyRank(TEXT("EnemyDamage")));
        TestFalse(TEXT("Outside sanctuary a refund is rejected"),P->RefundDifficultyRank(TEXT("EnemyHealth")));
        TestEqual(TEXT("Blocked transactions conserve obols"),P->Obols,Bank);
        TestEqual(TEXT("Blocked transactions preserve current rank"),P->GetDifficultySelectedRank(TEXT("EnemyHealth")),1);
        TestEqual(TEXT("Run retains its starting health multiplier"),Mode->RunDifficulty.HealthMultiplier,1.2f);
    }
    Mode->Phase=ERoguePhase::Preparation;
    TestTrue(TEXT("Returning to sanctuary permits a refund"),P->RefundDifficultyRank(TEXT("EnemyHealth")));
    TestEqual(TEXT("New preparation settings no longer contain the rank"),P->GetDifficultyEffects().HealthMultiplier,1.f);
    TestEqual(TEXT("Already captured run settings are immutable"),Mode->RunDifficulty.HealthMultiplier,1.2f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSanctuaryUpgradeMigrationTest,"ProjectRogue.Sanctuary.VersionSixUpgradeMigrationPreservesProfile",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueSanctuaryUpgradeMigrationTest::RunTest(const FString& Parameters)
{
    const FString Slot=TEXT("ProjectRogue_UpgradeMigration_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Backup=Slot+TEXT("_v6_backup");
    ON_SCOPE_EXIT { UGameplayStatics::DeleteGameInSlot(Slot,0); UGameplayStatics::DeleteGameInSlot(Backup,0); };
    auto* GI=NewObject<UGameInstance>(); auto* P=URogueProgression::CreateTransientProfile(GI);
    P->Obols=5432; P->SelectCharacter(TEXT("StyxWolf")); P->StoreActiveCharacter();
    auto* Legacy=NewObject<URogueSaveGame>(); Legacy->Version=6; Legacy->ActiveCharacterId=P->GetActiveCharacterId();
    Legacy->Characters=P->CharacterProfiles; Legacy->Account.Obols=P->Obols; Legacy->Account.RewardedRuns={FGuid::NewGuid()};
    RogueInventoryFixtures::PopulateLegacyInventories(*Legacy,P->Inventory);
    TestTrue(TEXT("Write isolated v6 fixture"),UGameplayStatics::SaveGameToSlot(Legacy,Slot,0));
    TArray<uint8> Before,BackedUp; UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
    auto* Q=URogueProgression::CreateTransientProfile(GI); Q->SaveSlot=Slot;
    TestTrue(TEXT("Genuine v6 profile migrates"),Q->LoadProfile());
    TestTrue(TEXT("Version-six backup preserves exact bytes"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Before==BackedUp);
    TestEqual(TEXT("Migration preserves currency"),Q->Obols,5432);
    TestEqual(TEXT("Migration preserves active Keiana identity"),Q->GetActiveCharacterId(),FName(TEXT("StyxWolf")));
    TestTrue(TEXT("Migration preserves original equipment IDs"),Q->Equipped==P->Equipped);
    for(const auto& D:RogueSanctuaryUpgrades::DifficultyCatalog())
        TestTrue(TEXT("Migrated difficulty starts off with no purchases"),Q->GetDifficultyUnlockedRank(D.Id)==0&&Q->GetDifficultySelectedRank(D.Id)==0);
    for(const auto& D:RogueSanctuaryUpgrades::BlessingCatalog())
        TestEqual(TEXT("Migration uses configured starting capacity"),Q->GetBlessingCapacity(TEXT("StyxWolf"),D.Id),D.BaseCapacity);
    auto* Saved=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!TestNotNull(TEXT("Migrated profile reads back"),Saved)) return false;
    TestEqual(TEXT("Explicit new version is persisted"),Saved->Version,URogueSaveGame::CurrentVersion);
    TestTrue(TEXT("Reward receipts survive"),Saved->Account.RewardedRuns==Legacy->Account.RewardedRuns);
    TestTrue(TEXT("Repeated load is stable"),Q->LoadProfile());
    TestTrue(TEXT("Migration is not repeated over the backup"),UGameplayStatics::LoadDataFromSlot(BackedUp,Backup,0)&&Before==BackedUp);
    FRogueSanctuaryUpgradeRank Invalid; Invalid.UpgradeId=TEXT("EnemyHealth"); Invalid.Rank=1; Invalid.SelectedRank=2;
    Saved->Account.DifficultyUpgrades.Add(Invalid);
    TestTrue(TEXT("Write isolated invalid selection fixture"),UGameplayStatics::SaveGameToSlot(Saved,Slot,0));
    UGameplayStatics::LoadDataFromSlot(Before,Slot,0);
    auto* Blocked=URogueProgression::CreateTransientProfile(GI); Blocked->SaveSlot=Slot;
    AddExpectedError(TEXT("ProjectRogue profile could not be read or has an unsupported version"),EAutomationExpectedErrorFlags::Contains,1);
    TestFalse(TEXT("Selected rank above ownership is rejected"),Blocked->LoadProfile());
    TestFalse(TEXT("Invalid data cannot be overwritten"),Blocked->Save());
    TestTrue(TEXT("Rejected file stays byte-exact"),UGameplayStatics::LoadDataFromSlot(BackedUp,Slot,0)&&Before==BackedUp);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDifficultyLootTest,"ProjectRogue.Sanctuary.DifficultyRarityWeightsAndFloors",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDifficultyLootTest::RunTest(const FString& Parameters)
{
    auto* P=URogueProgression::CreateTransientProfile(NewObject<UGameInstance>());
    int32 BasicCommon=0,BoostedCommon=0;
    for(int32 Seed=1;Seed<=4096;++Seed)
    {
        FRandomStream Default(Seed),Zero(Seed),Boosted(Seed),Floor(Seed);
        const auto A=P->GenerateItem(Default,8);
        const auto B=P->GenerateItem(Zero,8,ERogueRarity::Common,0.f);
        const auto C=P->GenerateItem(Boosted,8,ERogueRarity::Common,2.f);
        bool bSameAffixes=A.Affixes.Num()==B.Affixes.Num();
        for(int32 Index=0;bSameAffixes&&Index<A.Affixes.Num();++Index)
            bSameAffixes=A.Affixes[Index].Type==B.Affixes[Index].Type&&A.Affixes[Index].Value==B.Affixes[Index].Value;
        TestTrue(TEXT("Zero bonus preserves rarity, base, affixes and RNG"),A.Rarity==B.Rarity&&A.BaseId==B.BaseId&&A.Name==B.Name&&bSameAffixes&&Default.GetCurrentSeed()==Zero.GetCurrentSeed());
        TestTrue(TEXT("Positive weight never lowers rarity for the same draw"),int(C.Rarity)>=int(A.Rarity));
        TestTrue(TEXT("Minimum-rarity floor remains authoritative"),P->GenerateItem(Floor,8,ERogueRarity::Rare,2.f).Rarity>=ERogueRarity::Rare);
        BasicCommon+=A.Rarity==ERogueRarity::Common?1:0; BoostedCommon+=C.Rarity==ERogueRarity::Common?1:0;
    }
    TestTrue(TEXT("Weight bonus materially reduces Common share"),BoostedCommon<BasicCommon*.7f);
    return true;
}
#endif
