#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueScrollChoicesTests
{
struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Phase=ERoguePhase::Preparation;
        Mode->Progression->SelectCharacter(TEXT("Hecate"));Mode->Progression->Obols=100000;
        for(const auto& Upgrade:RogueSanctuaryUpgrades::BlessingCatalog())for(int32 Rank=0;Rank<4;++Rank)
            Mode->Progression->PurchaseBlessingCapacity(TEXT("Hecate"),Upgrade.Id);
        Mode->StartRun();Mode->RunRandom.Initialize(84612);Mode->Level=15;
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerScrollChoicesTest,"ProjectRogue.PowerScrolls.ChoiceSeparationDraftsLocksAndBanishReachability",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerScrollChoicesTest::RunTest(const FString& Parameters)
{
    RogueScrollChoicesTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();const auto& Definitions=D->GetDefinitions();
    TestEqual(TEXT("The run begins without an independent power"),D->GetAcquiredPowerCount(),0);
    const ERogueWeapon OriginalWeapon=M->Hero->GetActiveWeapon();
    const int32 Staff=D->FindPower(TEXT("Staff.RunicFocus"));
    const int32 Ember=D->FindPower(TEXT("EmberFan"));
    const int32 Passive=D->FindPower(TEXT("FleetFoot"));
    D->GenerateChoices();M->Phase=ERoguePhase::ChoosingBoon;
    M->BoonChoices={Ember};M->BoonChoiceRarities={ERogueRarity::Common};
    TestFalse(TEXT("A forged level-up card cannot acquire a new independent power"),D->AcquireChoice(0));
    TestFalse(TEXT("Level-up action paths reject the same forged power"),D->LockChoice(0)||D->BanishChoice(0));
    M->BoonChoices={Staff};M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("The free weapon can advance before any scroll"),D->AcquireChoice(0));
    TestEqual(TEXT("Weapon advancement does not fill a power slot"),D->GetAcquiredPowerCount(),0);

    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.Scroll.A"));
    bool bSummon=false;
    for(int32 Index:M->BoonChoices)
    {
        TestTrue(TEXT("The acquisition draft contains only eligible unowned independent powers"),D->IsEligibleForChoice(Index,ERogueChoiceSource::PowerScroll));
        bSummon|=Definitions[Index].Id==TEXT("AsphodelLegion")||Definitions[Index].Id==TEXT("ShadesOfStyx");
    }
    TestTrue(TEXT("Hecate's first scroll reserves an optional summon foundation"),bSummon);
    TestEqual(TEXT("Scroll offers remain distinct"),TSet<int32>(M->BoonChoices).Num(),M->BoonChoices.Num());
    const auto Initial=M->BoonChoices;const auto InitialRarities=M->BoonChoiceRarities;const int32 Seed=M->RunRandom.GetCurrentSeed();
    D->SuspendChoices();
    TestTrue(TEXT("Dismissing the draft acquires nothing and removes displayed cards"),M->BoonChoices.IsEmpty()&&D->GetAcquiredPowerCount()==0);
    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.Scroll.A"));
    TestTrue(TEXT("Reopening preserves exact offers and rarities"),Initial==M->BoonChoices&&InitialRarities==M->BoonChoiceRarities);
    TestEqual(TEXT("Reopening does not reroll the random stream"),M->RunRandom.GetCurrentSeed(),Seed);
    TestTrue(TEXT("Scroll rerolls use the existing shared budget"),D->RerollChoices());
    const auto Rerolled=M->BoonChoices;const auto RerolledRarities=M->BoonChoiceRarities;
    TestEqual(TEXT("A real reroll spends one charge"),D->GetChoiceCharges(TEXT("BlessingReroll")),3);
    D->SuspendChoices();D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.Scroll.A"));
    TestTrue(TEXT("The paid rerolled draft is retained after dismissal"),Rerolled==M->BoonChoices&&RerolledRarities==M->BoonChoiceRarities);
    const int32 ScrollLock=M->BoonChoices[0];const ERogueRarity ScrollRarity=M->BoonChoiceRarities[0];
    TestTrue(TEXT("A scroll offer can be locked for the next scroll"),D->LockChoice(0));
    TestTrue(TEXT("Another scroll power can be acquired"),D->AcquireChoice(1));
    TestEqual(TEXT("The first acquisition fills one slot"),D->GetAcquiredPowerCount(),1);

    D->GenerateChoices();
    TestTrue(TEXT("A level-up offer can have its own lock"),D->LockChoice(0));
    TestTrue(TEXT("A different level-up upgrade is selectable"),D->AcquireChoice(1));
    for(int32 Round=0;Round<12;++Round)
    {
        D->GenerateChoices();
        for(int32 Index:M->BoonChoices)TestTrue(TEXT("All normal and fallback level offers exclude unowned powers"),D->IsEligibleForChoice(Index,ERogueChoiceSource::LevelUp));
    }
    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.Scroll.B"));
    const int32 CarriedSlot=M->BoonChoices.IndexOfByKey(ScrollLock);
    TestTrue(TEXT("Many intervening levels cannot expire a scroll lock"),CarriedSlot>=0&&D->IsChoiceLocked(CarriedSlot)&&M->BoonChoiceRarities[CarriedSlot]==ScrollRarity);
    TestTrue(TEXT("The carried scroll offer is acquired normally"),CarriedSlot>=0&&D->AcquireChoice(CarriedSlot));

    // A fresh pair specifically checks the opposite direction without advancing
    // the level generation enough to intentionally expire its own lock.
    D->GenerateChoices();const int32 ProtectedLevel=M->BoonChoices[0];const ERogueRarity ProtectedRarity=M->BoonChoiceRarities[0];
    TestTrue(TEXT("Another independent level lock can be placed"),D->LockChoice(0));
    TestTrue(TEXT("A different level offer is acquired"),D->AcquireChoice(1));
    for(int32 Acquisition=2;Acquisition<6;++Acquisition)
    {
        D->GenerateChoices(ERogueChoiceSource::PowerScroll,FName(*FString::Printf(TEXT("Test.Scroll.%d"),Acquisition)));
        TestTrue(TEXT("Each of six acquisition opportunities offers a new power"),!M->BoonChoices.IsEmpty());
        for(int32 Index:M->BoonChoices)TestTrue(TEXT("No weapon, passive, owned rank or attached upgrade appears on a scroll"),D->GetCategory(Definitions[Index].Id)==ERoguePowerCategory::Power&&M->BoonRank(Index)==0);
        if(Acquisition==5)
        {
            const int32 Charges=D->GetChoiceCharges(TEXT("BlessingLock"));
            TestFalse(TEXT("The last scroll cannot spend a useless lock"),D->LockChoice(0));
            TestEqual(TEXT("No future-scroll lock preserves its charge"),D->GetChoiceCharges(TEXT("BlessingLock")),Charges);
        }
        TestTrue(TEXT("Each acquisition succeeds once"),D->AcquireChoice(0));
        TestFalse(TEXT("The consumed card cannot grant twice"),D->AcquireChoice(0));
    }
    TestEqual(TEXT("Exactly six distinct powers are acquired"),D->GetAcquiredPowerIds().Num(),6);
    TestEqual(TEXT("Power acquisition retains the selected weapon"),int(M->Hero->GetActiveWeapon()),int(OriginalWeapon));
    TestTrue(TEXT("Weapon progression survives all scroll acquisitions"),D->GetRank(TEXT("Staff.RunicFocus"))>=1);
    D->GenerateChoices();
    const int32 ProtectedSlot=M->BoonChoices.IndexOfByKey(ProtectedLevel);
    TestTrue(TEXT("Scroll drafts do not expire or replace a level lock"),ProtectedSlot>=0&&D->IsChoiceLocked(ProtectedSlot)&&M->BoonChoiceRarities[ProtectedSlot]==ProtectedRarity);
    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.InvalidSeventh"));
    TestTrue(TEXT("A seventh draft never falls back to upgrades or passives"),M->BoonChoices.IsEmpty());

    D->StartRunChoices();M->BoonRanks.Init(0,Definitions.Num());M->BoonRarities.Init(ERogueRarity::Common,Definitions.Num());
    // A raw count would allow banishing Thunderbolt because its unowned
    // Legendary dependent still has a catalog ID, despite becoming unreachable.
    const TSet<FName> Allowed={TEXT("Thunderbolt"),TEXT("OlympianTempest"),TEXT("EmberFan"),TEXT("CinderTrail"),TEXT("FaultLine"),TEXT("GraniteRing"),TEXT("MoonScythe")};
    for(const auto& Def:Definitions)if(D->GetCategory(Def.Id)==ERoguePowerCategory::Power&&!Allowed.Contains(Def.Id))D->BanishedPowers.Add(Def.Id);
    D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.BanishDependencies"));
    M->BoonChoices={D->FindPower(TEXT("Thunderbolt"))};M->BoonChoiceRarities={ERogueRarity::Common};
    TestFalse(TEXT("Banish counts powers made unreachable by a missing foundation"),D->BanishChoice(0));
    TestEqual(TEXT("Rejected dependency-breaking banish spends nothing"),D->GetChoiceCharges(TEXT("BlessingBanish")),4);
    M->BoonChoices={Ember};M->BoonChoiceRarities={ERogueRarity::Common};
    TestTrue(TEXT("A different banish preserves a valid six-power acquisition sequence"),D->BanishChoice(0));
    TestTrue(TEXT("Accepted banish really excludes its power"),D->IsPowerBanished(TEXT("EmberFan")));
    D->SuspendChoices();D->GenerateChoices(ERogueChoiceSource::PowerScroll,TEXT("Test.BanishDependencies"));
    TestFalse(TEXT("Reopening cannot restore a banished offer"),M->BoonChoices.Contains(Ember));
    M->BoonChoices={Passive};M->BoonChoiceRarities={ERogueRarity::Common};
    TestFalse(TEXT("A forged passive on a scroll cannot be selected"),D->AcquireChoice(0));
    M->BoonChoices={Staff};M->BoonChoiceRarities={ERogueRarity::Common};
    TestFalse(TEXT("A forged weapon upgrade on a scroll cannot be selected"),D->AcquireChoice(0));
    D->StartRunChoices();
    TestTrue(TEXT("New run clears drafts, bans, locks and both generation histories"),D->ScrollChoiceDrafts.IsEmpty()&&D->LockedOffers.IsEmpty()&&D->BanishedPowers.IsEmpty()&&D->SourceGenerations[0]==0&&D->SourceGenerations[1]==0);
    TestEqual(TEXT("Only the new run refills shared charges"),D->GetChoiceCharges(TEXT("BlessingReroll")),4);

    M->BoonRanks.Init(0,Definitions.Num());M->BoonRarities.Init(ERogueRarity::Common,Definitions.Num());
    const int32 Thunder=D->FindPower(TEXT("Thunderbolt"));const int32 Tempest=D->FindPower(TEXT("OlympianTempest"));
    M->BoonRanks[Thunder]=1;M->BoonRanks[D->FindPower(TEXT("HighVoltage"))]=1;M->Level=9;
    TestFalse(TEXT("The scroll path retains the Legendary run-level prerequisite"),D->IsEligibleForChoice(Tempest,ERogueChoiceSource::PowerScroll));
    M->Level=15;bool bSawLegendary=false;
    for(int32 Attempt=0;Attempt<128;++Attempt)
    {
        M->RunRandom.Initialize(Attempt);D->GenerateChoices(ERogueChoiceSource::PowerScroll);
        const int32 Slot=M->BoonChoices.IndexOfByKey(Tempest);
        if(Slot>=0)
        {
            bSawLegendary=true;
            TestEqual(TEXT("Standalone Legendary acquisition uses Legendary rarity"),int(M->BoonChoiceRarities[Slot]),int(ERogueRarity::Legendary));
        }
    }
    TestTrue(TEXT("Eligible Legendary powers receive meaningful access in later scroll drafts"),bSawLegendary);
    M->BoonChoices={Tempest};M->BoonChoiceRarities={ERogueRarity::Common};
    TestFalse(TEXT("A forged low-rarity Legendary card is rejected"),D->AcquireChoice(0));
    M->BoonChoiceRarities={ERogueRarity::Legendary};
    TestTrue(TEXT("An eligible standalone Legendary consumes an acquisition slot"),D->AcquireChoice(0));
    TestEqual(TEXT("The Legendary remains independent from its prerequisite power"),D->GetAcquiredPowerCount(),2);
    D->GenerateChoices();M->BoonChoices={Thunder};M->BoonChoiceRarities={ERogueRarity::Legendary};
    TestTrue(TEXT("An owned power can rank up and promote at an ordinary level"),D->AcquireChoice(0));
    TestEqual(TEXT("Owned rank and rarity upgrades do not consume another slot"),D->GetAcquiredPowerCount(),2);
    TestEqual(TEXT("The ordinary level applies the actual next power rank"),D->GetRank(TEXT("Thunderbolt")),2);
    return true;
}
#endif
