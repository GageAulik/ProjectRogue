#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RoguePowerUpgrades.h"
#include "RogueNumberFormatting.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueCadenceTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->Phase=ERoguePhase::Preparation;
        Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();Mode->MaximumEnemies=0;Mode->Level=20;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();Mode->Hero->Stats=FRogueStats();Mode->Phase=ERoguePhase::Playing;
    }
    void Give(FName Id,int32 Rank=1,ERogueRarity Quality=ERogueRarity::Common)
    {const int32 I=URogueDivinity::FindPower(Id);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Quality;}
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerCadencePreviewTest,"ProjectRogue.Divinity.CadencePreviewAndRealTiming",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerCadencePreviewTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FName Thunder=TEXT("Thunderbolt"),Swift=TEXT("PowerUpgrade.Thunderbolt.Cadence");
    W.Give(Thunder);M->Hero->Stats.CooldownMultiplier=.7f;
    M->BoonChoices={D->FindPower(Swift)};M->BoonChoiceRarities={ERogueRarity::Rare};
    const auto Ranks=M->BoonRanks;const auto Rarities=M->BoonRarities;const int32 Seed=M->RunRandom.GetCurrentSeed();
    const float Next=D->GetPowerCadenceSeconds(Thunder,Swift,1,ERogueRarity::Rare);
    const FString Preview=D->DescribeChoice(0);
    TestTrue(TEXT("Preview exposes the actual frequency improvement with useful precision"),Preview.Contains(TEXT("Time between casts: 2.1s → 1.834s")));
    TestTrue(TEXT("Preview never mutates owned ranks, rarities or draft randomness"),Ranks==M->BoonRanks&&Rarities==M->BoonRarities&&Seed==M->RunRandom.GetCurrentSeed());
    TestEqual(TEXT("Preview leaves live cadence unchanged"),D->GetPowerCadenceSeconds(Thunder),2.1f);
    M->Phase=ERoguePhase::ChoosingBoon;TestTrue(TEXT("Previewed offer is actually acquired"),D->AcquireChoice(0));
    M->Phase=ERoguePhase::Playing;D->Tick(.01f);
    TestTrue(TEXT("Actual automatic-cast timer matches the preview"),FMath::IsNearlyEqual(D->GetCooldownRemaining(Thunder),Next,.0001f));
    W.Give(Thunder,3,ERogueRarity::Legendary);
    TestTrue(TEXT("Damage ranks and rarity do not secretly accelerate the parent"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Thunder),Next,.0001f));
    for(int32 Rank=1;Rank<=3;++Rank)for(int32 Q=0;Q<5;++Q)
    {
        const auto Quality=static_cast<ERogueRarity>(Q);
        const float Hypothetical=D->GetPowerCadenceSeconds(Thunder,Swift,Rank,Quality);
        W.Give(Swift,Rank,Quality);
        TestTrue(TEXT("Every numerical speed rank/rarity preview equals its live timing"),FMath::IsNearlyEqual(Hypothetical,D->GetPowerCadenceSeconds(Thunder),.00001f));
    }
    W.Give(TEXT("CinderTrail"));
    const float Cinder=D->GetPowerCadenceSeconds(TEXT("CinderTrail"),TEXT("CinderTrail"),3,ERogueRarity::Rare);
    TestTrue(TEXT("Rank-aware periodic-damage profile uses the same preview"),FMath::IsNearlyEqual(Cinder,D->GetCinderTrailProfile(3,ERogueRarity::Rare).TickInterval,.00001f));
    W.Give(TEXT("BirdSwarm"));W.Give(TEXT("PowerUpgrade.BirdSwarm.Cadence"),2,ERogueRarity::Rare);
    TestTrue(TEXT("Bird pulses retain their separate interval"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(TEXT("BirdSwarm")),1.f/1.29f,.00001f));
    W.Give(TEXT("AsphodelLegion"));M->Hero->Stats.SummonAttackSpeedMultiplier=1.5f;D->Tick(.81f);M->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
    ARogueSummon* Warrior=nullptr;
    for(TActorIterator<ARogueSummon> It(W.World);It;++It)if(It->IsActive()&&It->GetSourceId()==TEXT("AsphodelLegion")){Warrior=*It;break;}
    if(TestNotNull(TEXT("Live maintained summon exists"),Warrior))
    {
        const FName Upgrade=TEXT("PowerUpgrade.AsphodelLegion.Cadence");
        const float Expected=D->GetPowerCadenceSeconds(TEXT("AsphodelLegion"),Upgrade,2,ERogueRarity::Rare);
        W.Give(Upgrade,2,ERogueRarity::Rare);D->Tick(.81f);M->Summons->TickComponent(.81f,LEVELTICK_All,nullptr);
        TestTrue(TEXT("Summon preview applies its real live upgrade and global attack speed exactly once"),FMath::IsNearlyEqual(Warrior->GetBaseRequest().AttackInterval/1.5f,Expected,.0001f));
    }
    TestTrue(TEXT("Small cadence improvements cannot disappear through one-decimal rounding"),RogueNumberFormatting::SecondsComparison(.301f,.299f).Contains(TEXT("0.301s → 0.299s")));
    W.Give(TEXT("FleetFoot"));W.Give(TEXT("QuickHands"));M->Hero->RefreshStats();
    const FName Stolen=TEXT("StolenTime");const float StolenNext=D->GetPowerCadenceSeconds(Stolen,Stolen,1,ERogueRarity::Legendary);
    M->Phase=ERoguePhase::ChoosingBoon;D->GenerateChoices(ERogueChoiceSource::PowerScroll);M->BoonChoices={D->FindPower(Stolen)};M->BoonChoiceRarities={ERogueRarity::Legendary};
    TestTrue(TEXT("Stolen Time's acquisition preview includes its own new global cooldown grant"),D->DescribeChoice(0).Contains(TEXT("rift every ")+RogueNumberFormatting::Seconds(StolenNext)));
    TestTrue(TEXT("Stolen Time is acquired through its real offer"),D->AcquireChoice(0));M->Hero->RefreshStats();
    TestTrue(TEXT("Global cooldown acquisition preview matches the refreshed hero without double application"),FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Stolen),StolenNext,.00001f)&&
        FMath::IsNearlyEqual(D->GetPowerCadenceSeconds(Stolen,Stolen,1,ERogueRarity::Legendary),StolenNext,.00001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerCadenceChoicesTest,"ProjectRogue.Divinity.CadenceMeaningfulOffersAndControls",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerCadenceChoicesTest::RunTest(const FString& Parameters)
{
    RogueCadenceTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    const FName Parent=TEXT("Thunderbolt"),Upgrade=TEXT("PowerUpgrade.Thunderbolt.Cadence");const int32 I=D->FindPower(Upgrade);
    W.Give(Parent);M->Phase=ERoguePhase::ChoosingBoon;D->ChoiceCharges.Add(TEXT("BlessingLock"),4);D->ChoiceCharges.Add(TEXT("BlessingReroll"),4);
    M->BoonChoices={I};M->BoonChoiceRarities={ERogueRarity::Common};TestTrue(TEXT("Meaningful speed offer can be locked"),D->LockChoice(0));
    M->Hero->Stats.CooldownMultiplier=.01f;
    TestFalse(TEXT("An unchanged real interval is no longer an eligible speed upgrade"),D->IsEligible(I));
    TestFalse(TEXT("A stale locked speed card cannot be acquired at the floor"),D->AcquireChoice(0));
    TestFalse(TEXT("A stale lock is no longer considered valid"),D->IsChoiceLocked(0));
    D->GenerateChoices();TestFalse(TEXT("Choice regeneration discards the stale locked offer"),M->BoonChoices.Contains(I));
    W.Give(TEXT("FrostNova"));
    TestTrue(TEXT("Damage-only upgrade remains legal when attack timing cannot improve"),D->HasMeaningfulUpgrade(D->FindPower(TEXT("PowerUpgrade.FrostNova.Strength")),ERogueRarity::Common));
    W.Give(TEXT("TidalWave"));const int32 Trade=D->FindPower(TEXT("PowerUpgrade.TidalWave.Agony"));
    TestFalse(TEXT("Losing damage alone cannot count as an upgrade at the timing floor"),D->HasMeaningfulUpgrade(Trade,ERogueRarity::Common));
    M->Hero->Stats.CooldownMultiplier=1.f;M->BoonChoices={Trade};M->BoonChoiceRarities={ERogueRarity::Rare};
    TestTrue(TEXT("Frequency tradeoff remains useful away from the floor"),D->HasMeaningfulUpgrade(Trade,ERogueRarity::Rare));
    const FString TradeText=D->DescribeChoice(0);
    TestTrue(TEXT("Frequency preview preserves its signed damage drawback"),TradeText.Contains(TEXT("Direct hit damage -29"))&&TradeText.Contains(TEXT("Time between casts:")));
    M->Hero->Stats.CooldownMultiplier=.01f;
    // Isolate the fallback and reroll pools, leaving one damage offer and one
    // apparent speed offer whose runtime value is already at the floor.
    const int32 Damage=D->FindPower(TEXT("PowerUpgrade.FrostNova.Strength"));
    for(const auto& Def:D->GetDefinitions())if(Def.Id!=Upgrade&&D->FindPower(Def.Id)!=Damage)D->BanishedPowers.Add(Def.Id);
    D->GenerateChoices();TestEqual(TEXT("Exhausted fallback never fabricates an ineffective speed card"),M->BoonChoices.Num(),1);
    if(M->BoonChoices.Num()==1)TestEqual(TEXT("Useful damage choice survives the timing floor"),M->BoonChoices[0],Damage);
    if(D->RerollChoices())for(int32 Slot=0;Slot<M->BoonChoices.Num();++Slot)
        TestTrue(TEXT("Reroll alternatives pass the same offered-rarity predicate"),D->HasMeaningfulUpgrade(M->BoonChoices[Slot],M->BoonChoiceRarities[Slot]));
    W.Give(TEXT("PowerUpgrade.FrostNova.Strength"),3,ERogueRarity::Legendary);
    D->GenerateChoices();TestTrue(TEXT("An exhausted draft remains empty when only no-op speed choices remain"),M->BoonChoices.IsEmpty());
    return true;
}
#endif
