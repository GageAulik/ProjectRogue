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

namespace RogueBlessingTests
{
    struct FWorld
    {
        UWorld* World=nullptr;
        ARogueGameMode* Mode=nullptr;
        FWorld()
        {
            const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
            World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
            FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
            auto* GI=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=GI; World->SetGameInstance(GI);
            World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass(); World->SetGameMode(FURL()); Mode=World->GetAuthGameMode<ARogueGameMode>();
            auto* Hero=World->SpawnActor<ARogueHero>(); World->InitializeActorsForPlay(FURL()); World->BeginPlay(); Mode->Hero=Hero;
            Mode->Progression=URogueProgression::CreateTransientProfile(GI); Mode->Progression->Obols=100000;
            Mode->Phase=ERoguePhase::Preparation;
            for(const auto& Upgrade:RogueSanctuaryUpgrades::BlessingCatalog())
                for(int32 Rank=0;Rank<4;++Rank) Mode->Progression->PurchaseBlessingCapacity(Mode->Progression->GetActiveCharacterId(),Upgrade.Id);
            Mode->StartRun(); Mode->RunRandom.Initialize(31459);
        }
        ~FWorld() { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueBlessingChoicesTest,"ProjectRogue.Sanctuary.BlessingChargesBanishAndExactLockLifetime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueBlessingChoicesTest::RunTest(const FString& Parameters)
{
    RogueBlessingTests::FWorld W; auto* M=W.Mode; auto* D=M->Divinity.Get();
    TestEqual(TEXT("Run snapshots permanent reroll capacity"),D->GetChoiceCharges(TEXT("BlessingReroll")),4);
    const int32 Bank=M->Progression->Obols;
    TestFalse(TEXT("Actions cannot spend outside a blessing choice"),D->RerollChoices());
    M->Level=8; D->GenerateChoices(); M->Phase=ERoguePhase::ChoosingBoon;
    TestFalse(TEXT("Invalid card does not lock"),D->LockChoice(99));
    TestFalse(TEXT("Invalid card does not banish"),D->BanishChoice(-1));
    TestEqual(TEXT("Invalid lock leaves charges intact"),D->GetChoiceCharges(TEXT("BlessingLock")),4);
    const int32 LockedIndex=M->BoonChoices[0]; const int32 LockedRank=D->GetOfferedRank(0);
    M->BoonChoiceRarities[0]=ERogueRarity::Unique;
    TestTrue(TEXT("Valid lock spends exactly one charge"),D->LockChoice(0));
    TestEqual(TEXT("One lock spent"),D->GetChoiceCharges(TEXT("BlessingLock")),3);
    TestFalse(TEXT("Already locked card cannot spend another charge"),D->LockChoice(0));
    TestFalse(TEXT("Locked card cannot be banished"),D->BanishChoice(0));
    TestTrue(TEXT("Reroll replaces unlocked offers"),D->RerollChoices());
    int32 LockedSlot=M->BoonChoices.IndexOfByKey(LockedIndex);
    TestTrue(TEXT("Reroll preserves exact locked power, rank and rarity"),LockedSlot>=0&&D->IsChoiceLocked(LockedSlot)&&D->GetOfferedRank(LockedSlot)==LockedRank&&M->BoonChoiceRarities[LockedSlot]==ERogueRarity::Unique);
    TestEqual(TEXT("One reroll spent"),D->GetChoiceCharges(TEXT("BlessingReroll")),3);
    M->bRunOverviewOpen=true;
    TestFalse(TEXT("Build overview prevents accidental reroll spending"),D->RerollChoices()); M->bRunOverviewOpen=false;
    const int32 OtherSlot=LockedSlot==0?1:0;
    TestTrue(TEXT("A different blessing can be accepted"),D->AcquireChoice(OtherSlot));
    ++M->Level; D->GenerateChoices();
    LockedSlot=M->BoonChoices.IndexOfByKey(LockedIndex);
    TestTrue(TEXT("Exact lock survives to the next level once"),LockedSlot>=0&&D->IsChoiceLocked(LockedSlot)&&D->GetOfferedRank(LockedSlot)==LockedRank&&M->BoonChoiceRarities[LockedSlot]==ERogueRarity::Unique);
    TestTrue(TEXT("Carried lock remains fixed through next-level rerolls"),D->RerollChoices());
    LockedSlot=M->BoonChoices.IndexOfByKey(LockedIndex);
    TestTrue(TEXT("Carried offer keeps rarity after second reroll"),LockedSlot>=0&&M->BoonChoiceRarities[LockedSlot]==ERogueRarity::Unique);
    TestTrue(TEXT("Next selection consumes the lock lifetime"),D->AcquireChoice(LockedSlot==0?1:0));
    TestTrue(TEXT("Unchosen carried lock expires after that selection"),D->LockedOffers.IsEmpty());
    ++M->Level; D->GenerateChoices();
    for(int32 Slot=0;Slot<M->BoonChoices.Num();++Slot) TestFalse(TEXT("Later levels have no stale lock badge"),D->IsChoiceLocked(Slot));
    TestEqual(TEXT("Levels do not refill rerolls"),D->GetChoiceCharges(TEXT("BlessingReroll")),2);

    const int32 Fleet=D->FindPower(TEXT("FleetFoot")); M->BoonRanks[Fleet]=1; M->BoonRarities[Fleet]=ERogueRarity::Magic;
    M->BoonChoices={Fleet,D->FindPower(TEXT("Rend")),D->FindPower(TEXT("QuickHands"))};
    M->BoonChoiceRarities={ERogueRarity::Rare,ERogueRarity::Rare,ERogueRarity::Rare};
    const float ExistingValue=D->GetValue(TEXT("FleetFoot"));
    TestTrue(TEXT("Acquired power can be banished from future offers"),D->BanishChoice(0));
    TestTrue(TEXT("Banish excludes the same power this run"),D->IsPowerBanished(TEXT("FleetFoot"))&&!D->IsEligible(Fleet)&&!M->BoonChoices.Contains(Fleet));
    TestEqual(TEXT("Banish preserves already-acquired effect strength"),D->GetValue(TEXT("FleetFoot")),ExistingValue);
    TestEqual(TEXT("Banish spends one charge"),D->GetChoiceCharges(TEXT("BlessingBanish")),3);
    for(int32 Generation=0;Generation<20;++Generation)
    { ++M->Level; D->GenerateChoices(); TestFalse(TEXT("Banished power stays excluded across levels"),M->BoonChoices.Contains(Fleet)); }
    TestEqual(TEXT("Choices never spend permanent obols"),M->Progression->Obols,Bank);
    D->Reset();
    TestEqual(TEXT("Effect reset cannot refill spent rerolls"),D->GetChoiceCharges(TEXT("BlessingReroll")),2);
    TestEqual(TEXT("Effect reset cannot refill spent banishes"),D->GetChoiceCharges(TEXT("BlessingBanish")),3);
    D->StartRunChoices();
    TestEqual(TEXT("New run refills purchased capacity"),D->GetChoiceCharges(TEXT("BlessingReroll")),4);
    TestFalse(TEXT("New run clears banishment"),D->IsPowerBanished(TEXT("FleetFoot")));
    D->GenerateChoices();
    for(int32 Slot=0;Slot<M->BoonChoices.Num();++Slot) TestTrue(TEXT("Every current card can be locked once"),D->LockChoice(Slot));
    const int32 BeforeAllLocked=D->GetChoiceCharges(TEXT("BlessingReroll"));
    TestFalse(TEXT("All-locked offers cannot spend a reroll"),D->RerollChoices());
    TestEqual(TEXT("All-locked no-op preserves charges"),D->GetChoiceCharges(TEXT("BlessingReroll")),BeforeAllLocked);
    TestTrue(TEXT("Locked offer can still be accepted normally"),D->AcquireChoice(0));
    D->StartRunChoices();

    M->BoonRanks.Init(0,D->GetDefinitions().Num()); M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    for(const auto& Definition:D->GetDefinitions()) if(Definition.Id!=TEXT("FleetFoot")) D->BanishedPowers.Add(Definition.Id);
    M->BoonRanks[Fleet]=D->GetDefinitions()[Fleet].MaxRank; M->BoonRarities[Fleet]=ERogueRarity::Unique;
    D->GenerateChoices();
    TestEqual(TEXT("Small eligible pool still creates its final upgrade"),M->BoonChoices.Num(),1);
    if(M->BoonChoices.Num()!=1) return false;
    TestEqual(TEXT("Fallback upgrades capped power to Legendary"),int(M->BoonChoiceRarities[0]),int(ERogueRarity::Legendary));
    TestFalse(TEXT("Cannot banish the final available choice"),D->BanishChoice(0));
    TestEqual(TEXT("Last-choice rejection costs no banish"),D->GetChoiceCharges(TEXT("BlessingBanish")),4);
    const int32 Seed=M->RunRandom.GetCurrentSeed();
    TestFalse(TEXT("Identical reroll is a no-op"),D->RerollChoices());
    TestEqual(TEXT("No-op does not consume reroll"),D->GetChoiceCharges(TEXT("BlessingReroll")),4);
    TestEqual(TEXT("No-op preserves random stream"),M->RunRandom.GetCurrentSeed(),Seed);
    TestTrue(TEXT("Last available blessing is still selectable"),D->AcquireChoice(0));
    D->GenerateChoices(); TestTrue(TEXT("Exhausted pool returns no cards for normal level fallback"),M->BoonChoices.IsEmpty());

    D->StartRunChoices(); D->GenerateChoices();
    const int32 RenewedIndex=M->BoonChoices[0]; const int32 RenewedRank=D->GetOfferedRank(0);
    const ERogueRarity RenewedRarity=M->BoonChoiceRarities[0];
    TestTrue(TEXT("A fresh offer can be locked"),D->LockChoice(0));
    TestTrue(TEXT("Choose another offer before its promised appearance"),D->AcquireChoice(1));
    ++M->Level; D->GenerateChoices();
    int32 RenewedSlot=M->BoonChoices.IndexOfByKey(RenewedIndex);
    TestTrue(TEXT("The promised appearance permits renewal"),RenewedSlot>=0&&D->GetLockChoiceReason(RenewedSlot).IsEmpty());
    TestTrue(TEXT("Renewing spends one more lock"),D->LockChoice(RenewedSlot));
    TestEqual(TEXT("Renewal has exactly one stored offer"),D->LockedOffers.Num(),1);
    TestEqual(TEXT("Fresh lock plus renewal spend two charges"),D->GetChoiceCharges(TEXT("BlessingLock")),2);
    TestFalse(TEXT("Renewed offer cannot be renewed twice on the same screen"),D->LockChoice(RenewedSlot));
    TestFalse(TEXT("Renewal never permits banishing the held offer"),D->BanishChoice(RenewedSlot));
    TestTrue(TEXT("Another blessing may be chosen after renewal"),D->AcquireChoice(RenewedSlot==0?1:0));
    ++M->Level; D->GenerateChoices(); RenewedSlot=M->BoonChoices.IndexOfByKey(RenewedIndex);
    TestTrue(TEXT("Renewed offer survives one further level exactly"),RenewedSlot>=0&&D->IsChoiceLocked(RenewedSlot)&&D->GetOfferedRank(RenewedSlot)==RenewedRank&&M->BoonChoiceRarities[RenewedSlot]==RenewedRarity);
    TestTrue(TEXT("Choosing the renewed offer releases it"),D->AcquireChoice(RenewedSlot));
    TestTrue(TEXT("Accepted renewed lock is removed"),D->LockedOffers.IsEmpty());

    D->StartRunChoices(); M->BoonRanks.Init(0,D->GetDefinitions().Num()); M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    for(const auto& Definition:D->GetDefinitions()) if(Definition.Id!=TEXT("FleetFoot")) D->BanishedPowers.Add(Definition.Id);
    M->BoonChoices={Fleet}; M->BoonChoiceRarities={ERogueRarity::Common};
    int32 DuplicateSeed=1;
    for(;DuplicateSeed<1000;++DuplicateSeed) { FRandomStream Probe(DuplicateSeed); if(Probe.RandRange(0,999)<600) break; }
    M->RunRandom.Initialize(DuplicateSeed);
    TestTrue(TEXT("A possible alternative keeps reroll available"),D->GetRerollChoicesReason().IsEmpty());
    TestTrue(TEXT("Duplicate random offer falls back to a real alternative"),D->RerollChoices());
    TestEqual(TEXT("Small-pool fallback retains the only legal power"),M->BoonChoices[0],Fleet);
    TestEqual(TEXT("Deterministic fallback changes Common to Magic"),int(M->BoonChoiceRarities[0]),int(ERogueRarity::Magic));
    TestEqual(TEXT("Only the actual changed offer costs a reroll"),D->GetChoiceCharges(TEXT("BlessingReroll")),3);
    TestEqual(TEXT("Reroll never acquires the power"),M->BoonRank(Fleet),0);
    return true;
}
#endif
