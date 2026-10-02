#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueSaveGame.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Internationalization/Regex.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

namespace RogueFullAuditProgression
{
// The same isolated, transient-profile world used by the Power Scroll choice
// tests. Public draft arrays fix the offers so these regressions do not depend
// on random overlap between two three-card drafts.
struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;

    bool Initialize(int32 LockCapacity=1)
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
        Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();
        if(!Mode||!Hero)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->Phase=ERoguePhase::Preparation;Mode->Progression->Obols=100000;
        for(int32 Rank=0;Rank<LockCapacity;++Rank)
            if(!Mode->Progression->PurchaseBlessingCapacity(Mode->Progression->GetActiveCharacterId(),TEXT("BlessingLock")))return false;
        Mode->StartRun();Mode->RunRandom.Initialize(9466);Mode->Level=15;
        return Mode->Phase==ERoguePhase::Playing&&Mode->Divinity&&Mode->Divinity->GetChoiceCharges(TEXT("BlessingLock"))>0;
    }

    void Open(FName RewardId)
    {
        Mode->Divinity->GenerateChoices(ERogueChoiceSource::PowerScroll,RewardId);
        Mode->Phase=ERoguePhase::ChoosingBoon;
    }

    void SetOffers(FName First,FName Second,FName Third)
    {
        Mode->BoonChoices={URogueDivinity::FindPower(First),URogueDivinity::FindPower(Second),URogueDivinity::FindPower(Third)};
        Mode->BoonChoiceRarities={ERogueRarity::Unique,ERogueRarity::Common,ERogueRarity::Common};
    }

    void Suspend()
    {
        Mode->Divinity->SuspendChoices();Mode->Phase=ERoguePhase::Playing;
    }

    ~FWorld()
    {
        if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditCachedScrollLockTest,
    "ProjectRogue.FullAudit.Progression.CachedNextScrollHonorsLock",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFullAuditCachedScrollLockTest::RunTest(const FString& Parameters)
{
    RogueFullAuditProgression::FWorld W;
    if(!TestTrue(TEXT("An isolated run has a purchased lock charge"),W.Initialize()))return false;
    auto* D=W.Mode->Divinity.Get();
    W.Open(TEXT("FullAudit.Scroll.B"));
    W.SetOffers(TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"));W.Suspend();
    W.Open(TEXT("FullAudit.Scroll.A"));
    W.SetOffers(TEXT("MoonScythe"),TEXT("GraniteRing"),TEXT("Thornlash"));
    const int32 LockedPower=W.Mode->BoonChoices[0];
    if(!TestTrue(TEXT("A power absent from the cached scroll can be locked"),D->LockChoice(0)))return false;
    if(!TestTrue(TEXT("Selecting a different power retains the reservation"),D->AcquireChoice(1)))return false;
    const int32 Seed=W.Mode->RunRandom.GetCurrentSeed();
    W.Open(TEXT("FullAudit.Scroll.B"));
    const int32 Slot=W.Mode->BoonChoices.IndexOfByKey(LockedPower);
    TestTrue(TEXT("The next Power Scroll must carry the reserved offer even when its draft was cached earlier"),Slot!=INDEX_NONE&&D->IsChoiceLocked(Slot));
    if(Slot!=INDEX_NONE)TestEqual(TEXT("The carried reservation retains its exact rarity"),int(W.Mode->BoonChoiceRarities[Slot]),int(ERogueRarity::Unique));
    TestEqual(TEXT("Reconciling a cached reservation does not advance the random stream"),W.Mode->RunRandom.GetCurrentSeed(),Seed);
    TestEqual(TEXT("The first unrelated cached card stays in place"),W.Mode->BoonChoices[0],URogueDivinity::FindPower(TEXT("EmberFan")));
    TestEqual(TEXT("The second unrelated cached card stays in place"),W.Mode->BoonChoices[1],URogueDivinity::FindPower(TEXT("CinderTrail")));
    TestEqual(TEXT("The first unaffected cached rarity remains exact"),int(W.Mode->BoonChoiceRarities[0]),int(ERogueRarity::Unique));
    TestEqual(TEXT("Reconciliation keeps three distinct offers"),TSet<int32>(W.Mode->BoonChoices).Num(),3);
    if(!TestTrue(TEXT("A different cached offer can be selected"),D->AcquireChoice(0)))return false;
    W.Open(TEXT("FullAudit.Scroll.C"));
    for(int32 Card=0;Card<W.Mode->BoonChoices.Num();++Card)
        TestFalse(TEXT("The promised cached selection consumes the unrenewed reservation"),D->IsChoiceLocked(Card));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditOldScrollLockGenerationTest,
    "ProjectRogue.FullAudit.Progression.LockOnOlderDraftSurvivesNextScroll",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFullAuditOldScrollLockGenerationTest::RunTest(const FString& Parameters)
{
    RogueFullAuditProgression::FWorld W;
    if(!TestTrue(TEXT("An isolated run has a purchased lock charge"),W.Initialize()))return false;
    auto* D=W.Mode->Divinity.Get();
    W.Open(TEXT("FullAudit.Scroll.A"));
    W.SetOffers(TEXT("MoonScythe"),TEXT("GraniteRing"),TEXT("Thornlash"));W.Suspend();
    W.Open(TEXT("FullAudit.Scroll.B"));
    W.SetOffers(TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"));
    if(!TestTrue(TEXT("A newer draft commits an acquisition before the old draft returns"),D->AcquireChoice(1)))return false;
    W.Open(TEXT("FullAudit.Scroll.A"));
    const int32 LockedPower=W.Mode->BoonChoices[0];
    if(!TestTrue(TEXT("Reopening an older draft still allows a paid lock"),D->LockChoice(0)))return false;
    if(!TestTrue(TEXT("A different power is acquired from the older draft"),D->AcquireChoice(1)))return false;
    W.Open(TEXT("FullAudit.Scroll.C"));
    const int32 Slot=W.Mode->BoonChoices.IndexOfByKey(LockedPower);
    TestTrue(TEXT("A newly purchased lock cannot expire before the next fresh scroll because its originating draft is older"),Slot!=INDEX_NONE&&D->IsChoiceLocked(Slot));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditCachedScrollRenewalTest,
    "ProjectRogue.FullAudit.Progression.CachedScrollReservationsRenewExpireAndStaySourceIsolated",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFullAuditCachedScrollRenewalTest::RunTest(const FString& Parameters)
{
    RogueFullAuditProgression::FWorld W;
    if(!TestTrue(TEXT("An isolated run has four purchased locks"),W.Initialize(4)))return false;
    auto* D=W.Mode->Divinity.Get();
    W.Open(TEXT("FullAudit.Renewal.B"));
    W.SetOffers(TEXT("MoonScythe"),TEXT("EmberFan"),TEXT("CinderTrail"));
    W.Mode->BoonChoiceRarities[0]=ERogueRarity::Common;W.Suspend();
    W.Open(TEXT("FullAudit.Renewal.A"));
    W.SetOffers(TEXT("MoonScythe"),TEXT("GraniteRing"),TEXT("Thornlash"));
    if(!TestTrue(TEXT("Two distinct offers can be reserved together"),D->LockChoice(0)&&D->LockChoice(1)))return false;
    W.Suspend();
    // Merely browsing fresh and cached scrolls cannot consume a paid lifetime.
    for(int32 Browse=0;Browse<4;++Browse)
    {W.Open(FName(*FString::Printf(TEXT("FullAudit.Browse.%d"),Browse)));W.Suspend();}
    W.Open(TEXT("FullAudit.Renewal.A"));
    TestTrue(TEXT("The original scroll retains both locks through cancelled browsing"),D->IsChoiceLocked(0)&&D->IsChoiceLocked(1));
    if(!TestTrue(TEXT("A different power commits the original scroll"),D->AcquireChoice(2)))return false;
    const int32 Seed=W.Mode->RunRandom.GetCurrentSeed();
    W.Open(TEXT("FullAudit.Renewal.B"));
    const int32 Moon=URogueDivinity::FindPower(TEXT("MoonScythe")),Granite=URogueDivinity::FindPower(TEXT("GraniteRing"));
    int32 MoonSlot=W.Mode->BoonChoices.IndexOfByKey(Moon),GraniteSlot=W.Mode->BoonChoices.IndexOfByKey(Granite);
    if(!TestTrue(TEXT("Cached same-power and absent-power reservations both reconcile"),MoonSlot!=INDEX_NONE&&GraniteSlot!=INDEX_NONE&&D->IsChoiceLocked(MoonSlot)&&D->IsChoiceLocked(GraniteSlot)))return false;
    TestEqual(TEXT("The paid rarity replaces a stale cached rarity"),int(W.Mode->BoonChoiceRarities[MoonSlot]),int(ERogueRarity::Unique));
    TestEqual(TEXT("Multiple reservations do not reroll cached randomness"),W.Mode->RunRandom.GetCurrentSeed(),Seed);
    if(!TestTrue(TEXT("The promised cached appearance can renew one lock"),D->LockChoice(MoonSlot)))return false;
    TestFalse(TEXT("Repeated renewal on the same selection cannot spend another charge"),D->LockChoice(MoonSlot));
    TestEqual(TEXT("Two reservations and one renewal spend exactly three charges"),D->GetChoiceCharges(TEXT("BlessingLock")),1);
    const auto CachedChoices=W.Mode->BoonChoices;const auto CachedRarities=W.Mode->BoonChoiceRarities;
    W.Suspend();D->GenerateChoices();W.Mode->Phase=ERoguePhase::ChoosingBoon;
    const int32 LevelPower=W.Mode->BoonChoices[0];const ERogueRarity LevelRarity=W.Mode->BoonChoiceRarities[0];
    if(!TestTrue(TEXT("A level-up has a separate paid reservation"),D->LockChoice(0)&&D->AcquireChoice(1)))return false;
    const int32 ReopenSeed=W.Mode->RunRandom.GetCurrentSeed();W.Open(TEXT("FullAudit.Renewal.B"));
    TestTrue(TEXT("Intervening level-ups preserve the exact cached scroll"),W.Mode->BoonChoices==CachedChoices&&W.Mode->BoonChoiceRarities==CachedRarities);
    TestEqual(TEXT("Reopening the reconciled cache consumes no randomness"),W.Mode->RunRandom.GetCurrentSeed(),ReopenSeed);
    if(!TestTrue(TEXT("The unlocked cached card is selectable"),D->AcquireChoice(W.Mode->BoonChoices.IndexOfByKey(URogueDivinity::FindPower(TEXT("EmberFan"))))))return false;
    W.Open(TEXT("FullAudit.Renewal.C"));
    MoonSlot=W.Mode->BoonChoices.IndexOfByKey(Moon);GraniteSlot=W.Mode->BoonChoices.IndexOfByKey(Granite);
    TestTrue(TEXT("The renewed reservation survives exactly one additional acquisition"),MoonSlot!=INDEX_NONE&&D->IsChoiceLocked(MoonSlot));
    TestFalse(TEXT("The other unrenewed reservation expires independently"),GraniteSlot!=INDEX_NONE&&D->IsChoiceLocked(GraniteSlot));
    W.Suspend();D->GenerateChoices();W.Mode->Phase=ERoguePhase::ChoosingBoon;
    const int32 LevelSlot=W.Mode->BoonChoices.IndexOfByKey(LevelPower);
    TestTrue(TEXT("Scroll selections do not expire the level-up reservation"),LevelSlot!=INDEX_NONE&&D->IsChoiceLocked(LevelSlot)&&W.Mode->BoonChoiceRarities[LevelSlot]==LevelRarity);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditCopiedProfileRoundTripTest,
    "ProjectRogue.FullAudit.Progression.CopiedProfilesPreserveFirstMigrationOnReload",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueFullAuditCopiedProfileRoundTripTest::RunTest(const FString& Parameters)
{
    FString ManifestPath;
    if(!FParse::Value(FCommandLine::Get(),TEXT("RogueCopiedProfileManifest="),ManifestPath))
    {
        AddInfo(TEXT("Copied-profile roundtrip audit skipped: no explicitly supplied manifest."));
        return true;
    }
    ManifestPath=FPaths::ConvertRelativePathToFull(ManifestPath);FPaths::NormalizeFilename(ManifestPath);
    const FString ManifestDirectory=FPaths::GetPath(ManifestPath)+TEXT("/");
    FString Manifest;
    if(!TestTrue(TEXT("Read the explicitly supplied copied-profile manifest"),FFileHelper::LoadFileToString(Manifest,*ManifestPath)))return false;
    const FRegexPattern Pattern(TEXT("\"backup\"\\s*:\\s*\"([^\"]+)\""));
    FRegexMatcher Match(Pattern,Manifest);TArray<FString> Paths;
    while(Match.FindNext())
    {
        FString Path=Match.GetCaptureGroup(1).Replace(TEXT("\\\\"),TEXT("\\"));
        Path=FPaths::ConvertRelativePathToFull(Path);FPaths::NormalizeFilename(Path);FPaths::CollapseRelativeDirectories(Path);
        if(!TestTrue(TEXT("Every fixture remains beneath the supplied backup manifest"),Path.StartsWith(ManifestDirectory,ESearchCase::IgnoreCase)))return false;
        Paths.AddUnique(Path);
    }
    if(!TestTrue(TEXT("The manifest supplies copied profile fixtures"),!Paths.IsEmpty()))return false;
    const auto SameStruct=[](const UScriptStruct* Type,const void* Before,const void* After)
    {
        FString BeforeText,AfterText;
        Type->ExportText(BeforeText,Before,nullptr,nullptr,PPF_None,nullptr);
        Type->ExportText(AfterText,After,nullptr,nullptr,PPF_None,nullptr);
        return BeforeText==AfterText;
    };
    const auto Hash=[](const TArray<uint8>& Bytes)
    {
        FSHAHash Digest;FSHA1::HashBuffer(Bytes.GetData(),Bytes.Num(),Digest.Hash);return Digest.ToString();
    };
    bool Passed=true;
    for(const FString& Path:Paths)
    {
        TArray<uint8> OriginalBytes;
        if(!TestTrue(TEXT("Read historical fixture without changing it"),FFileHelper::LoadFileToArray(OriginalBytes,*Path)))
        {Passed=false;continue;}
        const FString OriginalHash=Hash(OriginalBytes);
        auto* Original=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromMemory(OriginalBytes));
        if(!TestNotNull(TEXT("Deserialize the supplied historical profile"),Original)){Passed=false;continue;}
        const int32 Version=Original->Version;
        if(!TestTrue(TEXT("Fixture uses a supported historical version"),Version>=5&&Version<URogueSaveGame::CurrentVersion))
        {Passed=false;continue;}
        const FString Slot=TEXT("ProjectRogue_FullAuditRoundTrip_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        const FString BackupSlot=Slot+FString::Printf(TEXT("_v%d_backup"),Version);
        ON_SCOPE_EXIT
        {
            TArray<uint8> AfterBytes;
            const bool Unchanged=FFileHelper::LoadFileToArray(AfterBytes,*Path)&&AfterBytes==OriginalBytes&&Hash(AfterBytes)==OriginalHash;
            Passed&=TestTrue(TEXT("Original copied fixture bytes and hash remain unchanged"),Unchanged);
            AddInfo(FString::Printf(TEXT("Copied v%d fixture SHA1=%s unchanged=%d"),Version,*OriginalHash,Unchanged));
            UGameplayStatics::DeleteGameInSlot(Slot,0);UGameplayStatics::DeleteGameInSlot(BackupSlot,0);
        };
        TArray<FRogueItem> ExpectedItems=Original->Account.Inventory;
        int64 ExpectedBank=Original->Account.Obols;
        for(const auto& Character:Original->Characters)
        {
            ExpectedItems.Append(Character.Inventory);
            if(Version<=8)for(const auto& Purchase:Character.TalentPurchases)ExpectedBank+=Purchase.PaidCost;
        }
        if(Version<=7)for(const auto& Upgrade:Original->Account.DifficultyUpgrades)
        {
            const auto* Prices=RogueSanctuaryUpgrades::VersionSevenDifficultyPrices(Upgrade.UpgradeId);
            if(Prices)for(int32 Rank=Upgrade.SelectedRank;Rank<Upgrade.Rank;++Rank)
                if(Prices->IsValidIndex(Rank))ExpectedBank+=(*Prices)[Rank];
        }
        if(!TestTrue(TEXT("Seed only a random isolated test slot"),UGameplayStatics::SaveDataToSlot(OriginalBytes,Slot,0)))
        {Passed=false;continue;}
        auto* Instance=NewObject<UGameInstance>();
        auto* Loaded=URogueProgression::CreateTransientProfile(Instance);Loaded->SaveSlot=Slot;
        if(!TestTrue(TEXT("Native progression migrates the isolated historical profile"),Loaded->LoadProfile()))
        {Passed=false;continue;}
        auto* First=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if(!TestNotNull(TEXT("Read the actual first migrated save"),First)){Passed=false;continue;}
        Passed&=TestEqual(TEXT("First migration commits the current version"),First->Version,URogueSaveGame::CurrentVersion);
        Passed&=TestEqual(TEXT("First migration grants only the recorded legacy refunds"),int64(First->Account.Obols),ExpectedBank);
        Passed&=TestEqual(TEXT("Migration retains the active character"),First->ActiveCharacterId,Original->ActiveCharacterId);
        Passed&=TestEqual(TEXT("Migration retains the complete item count"),First->Account.Inventory.Num(),ExpectedItems.Num());
        for(const auto& Item:ExpectedItems)
        {
            const auto* Actual=First->Account.Inventory.FindByPredicate([&](const auto& Candidate){return Candidate.Id==Item.Id;});
            Passed&=TestTrue(TEXT("Migration preserves each original item exactly"),Actual&&SameStruct(FRogueItem::StaticStruct(),&Item,Actual));
        }
        Passed&=TestTrue(TEXT("The migrated quest boards are valid"),RogueQuests::IsValidState(First->Quests));
        TArray<uint8> BackupBytes;
        Passed&=TestTrue(TEXT("Native migration backup equals the original fixture bytes"),UGameplayStatics::LoadDataFromSlot(BackupBytes,BackupSlot,0)&&BackupBytes==OriginalBytes);
        // Capture the actual committed random board selection. Re-migrating the
        // old empty state here would create a different valid random board.
        const auto FirstAccount=First->Account;
        const auto FirstCharacters=First->Characters;
        const auto FirstQuests=First->Quests;
        const auto FirstDealer=First->DealerStock;
        auto* Reloaded=URogueProgression::CreateTransientProfile(Instance);Reloaded->SaveSlot=Slot;
        if(!TestTrue(TEXT("Native progression reloads the first committed migration"),Reloaded->LoadProfile()))
        {Passed=false;continue;}
        Passed&=TestEqual(TEXT("Reload does not grant any refund again"),Reloaded->Obols,FirstAccount.Obols);
        Passed&=TestTrue(TEXT("Reload retains exact persisted quest seeds, starters, tiles and receipts"),SameStruct(FRogueQuestSaveData::StaticStruct(),&FirstQuests,&Reloaded->GetQuestState()));
        if(!TestTrue(TEXT("The reloaded profile saves to its isolated slot"),Reloaded->Save())){Passed=false;continue;}
        const auto* RoundTrip=Cast<URogueSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if(!TestNotNull(TEXT("Read the native roundtrip save"),RoundTrip)){Passed=false;continue;}
        Passed&=TestEqual(TEXT("Roundtrip retains active character"),RoundTrip->ActiveCharacterId,Original->ActiveCharacterId);
        Passed&=TestTrue(TEXT("Roundtrip preserves every account field"),SameStruct(FRogueAccountSaveData::StaticStruct(),&FirstAccount,&RoundTrip->Account));
        Passed&=TestEqual(TEXT("Roundtrip retains all character profiles"),RoundTrip->Characters.Num(),FirstCharacters.Num());
        for(const auto& Character:FirstCharacters)
        {
            const auto* Actual=RoundTrip->Characters.FindByPredicate([&](const auto& Candidate){return Candidate.CharacterId==Character.CharacterId;});
            Passed&=TestTrue(TEXT("Roundtrip preserves every character field"),Actual&&SameStruct(FRogueCharacterSaveData::StaticStruct(),&Character,Actual));
        }
        Passed&=TestTrue(TEXT("Roundtrip preserves the first migrated quest state exactly"),SameStruct(FRogueQuestSaveData::StaticStruct(),&FirstQuests,&RoundTrip->Quests));
        Passed&=TestTrue(TEXT("Roundtrip preserves dealer stock exactly"),SameStruct(FRogueDealerStock::StaticStruct(),&FirstDealer,&RoundTrip->DealerStock));
        AddInfo(FString::Printf(TEXT("Native copied v%d roundtrip checked: %d items, %d characters, %d obols, %d quest boards"),
            Version,FirstAccount.Inventory.Num(),FirstCharacters.Num(),FirstAccount.Obols,FirstQuests.Boards.Num()));
    }
    return Passed;
}
#endif
