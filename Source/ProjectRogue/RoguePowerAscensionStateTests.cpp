#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerAscension.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RoguePickup.h"
#include "RogueHUD.h"
#include "RogueProgression.h"
#include "RoguePowerScrolls.h"
#include "RogueExpedition.h"
#include "RogueMaps.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueAscensionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    bool Initialize()
    {
        if(!GEngine)return false;
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World)return false;
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();if(!World->SetGameMode(FURL()))return false;
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();
        if(!Mode||!Hero||!Arena)return false;
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->ActiveMapId=RogueMaps::Dunes();Arena->SetExpeditionMap(Mode->ActiveMapId);Arena->SetSanctuary(false);
        Mode->Divinity->Reset();Mode->Divinity->StartRunChoices();Mode->Divinity->StartDivineSpark();
        Mode->MaximumEnemies=0;Mode->LootChance=Mode->EliteLootChance=0;Mode->Level=20;
        return Mode->Divinity!=nullptr;
    }
    bool Buy(FName Id,ERogueRarity Quality=ERogueRarity::Common,ERogueChoiceSource Source=ERogueChoiceSource::LevelUp)
    {
        auto* D=Mode->Divinity.Get();Mode->bRunOverviewOpen=false;Mode->Phase=ERoguePhase::ChoosingBoon;
        D->GenerateChoices(Source,Source==ERogueChoiceSource::PowerScroll?FName(TEXT("Test.Scroll")):NAME_None);
        Mode->BoonChoices={D->FindPower(Id)};Mode->BoonChoiceRarities={Quality};return D->AcquireChoice(0);
    }
    void Give(FName Id,int32 Rank=1)
    {Mode->BoonRanks[URogueDivinity::FindPower(Id)]=Rank;}
    ~FWorld()
    {if(World){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);if(GEngine)GEngine->DestroyWorldContext(World);}}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerAscensionStateTest,"ProjectRogue.Evolutions.ThreeCommittedImprovementsAndTransactionalSelection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerAscensionStateTest::RunTest(const FString& Parameters)
{
    RogueAscensionTests::FWorld W;if(!TestTrue(TEXT("Evolution isolated fixture"),W.Initialize()))return false;
    auto* D=W.Mode->Divinity.Get();auto* M=W.Mode;
    const FName Moon(TEXT("MoonScythe")),Volley(TEXT("PowerEvolution.MoonScythe.TwinMoons"));
    TestTrue(TEXT("Scroll acquisition uses the existing successful path"),W.Buy(Moon,ERogueRarity::Common,ERogueChoiceSource::PowerScroll));
    TestEqual(TEXT("Acquiring the power is zero improvements"),D->GetEvolutionImprovementCount(Moon),0);
    D->EvolutionNotices.Add(TEXT("Divine Spark collected."));D->EvolutionNoticeRemaining=4.f;
    for(int32 I=1;I<=3;++I)
    {
        TestTrue(TEXT("Repeatable Lunar Volley is a meaningful committed purchase"),W.Buy(Volley));
        TestEqual(TEXT("Each committed selection adds exactly one improvement"),D->GetEvolutionImprovementCount(Moon),I);
        TestEqual(TEXT("Third upgrade alone establishes eligibility"),D->IsEvolutionEligible(Moon),I==3);
        TestFalse(TEXT("The same stale choice cannot be acquired twice"),D->AcquireChoice(0));
    }
    TestEqual(TEXT("Parent may remain Rank 1"),D->GetRank(Moon),1);
    TestTrue(TEXT("Third purchase reports readiness without a Spark"),D->GetEvolutionNotice().Contains(TEXT("can now evolve"))&&D->GetEvolutionNotice().Contains(TEXT("Find a Divine Spark")));
    TestEqual(TEXT("One eligibility notice precedes the retained generic message"),D->EvolutionNotices.Num(),2);
    TestEqual(TEXT("Newly visible readiness receives its full reading time"),D->EvolutionNoticeRemaining,8.f);
    TestTrue(TEXT("Fourth ordinary upgrade remains available"),W.Buy(Volley));
    TestEqual(TEXT("Further selections do not duplicate the notice"),D->EvolutionNotices.Num(),2);
    const auto Branches=RoguePowerAscension::ForParent(Moon);if(!TestEqual(TEXT("Two Moon branches"),Branches.Num(),2))return false;
    M->bRunOverviewOpen=true;M->Phase=ERoguePhase::Paused;
    TestFalse(TEXT("Eligibility cannot invent a Spark"),D->TryAscend(Branches[0]->Id));
    D->DivineSparkCount=1;
    TestFalse(TEXT("Invalid branch preserves the Spark"),D->TryAscend(TEXT("Missing.Evolution")));
    TestEqual(TEXT("Opening/cancelling does not spend"),D->GetDivineSparkCount(),1);
    TestTrue(TEXT("Valid paused overview transaction evolves"),D->TryAscend(Branches[0]->Id));
    TestEqual(TEXT("Exactly one Spark spent"),D->GetDivineSparkCount(),0);
    TestEqual(TEXT("Branch is source-keyed"),D->GetAscensionBranch(Moon),1);
    TestFalse(TEXT("Repeated input cannot switch branches"),D->TryAscend(Branches[1]->Id));
    TestEqual(TEXT("All learned Lunar Volley upgrades survive"),D->GetRank(Volley),4);
    TestEqual(TEXT("Evolution still owns a single power slot"),D->GetAcquiredPowerCount(),1);

    D->Reset();D->StartRunChoices();M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    TestEqual(TEXT("New run clears improvements"),D->GetEvolutionImprovementCount(Moon),0);
    TestTrue(TEXT("New run clears branches and notifications"),D->GetAscensionId(Moon).IsNone()&&D->GetEvolutionNotice().IsEmpty());
    W.Give(TEXT("Thunderbolt"));
    TestTrue(TEXT("Combined parent rank and rarity promotion"),W.Buy(TEXT("Thunderbolt"),ERogueRarity::Rare));
    TestEqual(TEXT("Combined promotion counts once"),D->GetEvolutionImprovementCount(TEXT("Thunderbolt")),1);
    TestTrue(TEXT("Different attached upgrade counts for its parent"),W.Buy(TEXT("Stormchain")));
    W.Give(TEXT("Thunderbolt"),3);
    TestTrue(TEXT("Meaningful rarity-only promotion counts"),W.Buy(TEXT("Thunderbolt"),ERogueRarity::Legendary));
    TestTrue(TEXT("Ordinary Legendary-rarity parent can evolve"),D->IsEvolutionEligible(TEXT("Thunderbolt")));
    TestEqual(TEXT("Moon counter remains independent"),D->GetEvolutionImprovementCount(Moon),0);
    W.Give(TEXT("StoneWard"));W.Give(TEXT("AlphaPack"));
    TestTrue(TEXT("Shared Wild Growth passive can be bought"),W.Buy(TEXT("WildGrowth")));
    TestTrue(TEXT("Shared Pack Bond passive can be bought"),W.Buy(TEXT("PackBond")));
    TestEqual(TEXT("Shared passives do not advance Stone Ward"),D->GetEvolutionImprovementCount(TEXT("StoneWard")),0);
    TestEqual(TEXT("Shared passives do not advance Alpha"),D->GetEvolutionImprovementCount(TEXT("AlphaPack")),0);
    for(FName Id:{FName(TEXT("OlympianTempest")),FName(TEXT("WrathOfAres")),FName(TEXT("EternalWinter")),FName(TEXT("Deluge")),
        FName(TEXT("UnbrokenOath")),FName(TEXT("WildHunt")),FName(TEXT("ArmyOfForgotten")),FName(TEXT("ProcessionOfStyx")),FName(TEXT("StolenTime"))})
    {W.Give(Id);D->EvolutionImprovements.Add(Id,3);TestFalse(TEXT("Legendary-only powers remain deferred"),D->IsEvolutionEligible(Id));}
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerAscensionWorldTest,"ProjectRogue.Evolutions.DivineSparkRouteStreamingBankingAndRebase",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePowerAscensionWorldTest::RunTest(const FString& Parameters)
{
    RogueAscensionTests::FWorld W;if(!TestTrue(TEXT("Spark isolated world"),W.Initialize()))return false;
    auto* D=W.Mode->Divinity.Get();auto* M=W.Mode;
    TestEqual(TEXT("First map has no evolution reward"),RogueMaps::EvolutionOpportunities(RogueMaps::Shores()),0);
    TestEqual(TEXT("Second map initially has one evolution reward"),RogueMaps::EvolutionOpportunities(RogueMaps::Dunes()),1);
    FVector Position;TestTrue(TEXT("Spark initially has an uncollected marker"),D->GetDivineSparkMarker(Position));
    const int64 Id=D->GetDivineSparkRewardId();D->StartDivineSpark();
    TestEqual(TEXT("Starting twice keeps one reward identity"),D->GetDivineSparkRewardId(),Id);
    TestTrue(TEXT("Destination is three times the former minimum distance"),Position.Size2D()>=21.f*ARogueArena::ChunkSize);
    TArray<FVector> Route;TestTrue(TEXT("Spark has an explicitly checked route"),D->GetDivineSparkRoute(Route));
    for(int32 I=1;I<Route.Num();++I)TestTrue(TEXT("Every Spark route segment is reachable"),M->PowerScrolls->IsGroundSegmentClear(Route[I-1],Route[I]));
    for(int32 I=0;I<2;++I)TestTrue(TEXT("Spark is separate from each Power Scroll"),
        FVector::Dist2D(Position,M->PowerScrolls->GetLocalPosition(M->PowerScrolls->GetExplorationRewardId(I)))>=ARogueArena::ChunkSize*2.f);
    W.Hero->SetActorLocation(Position+FVector(300,0,0));W.Arena->RefreshStreaming(W.Hero->GetActorLocation(),true);D->TickDivineSpark(1.f);
    auto* Pickup=D->GetDivineSparkActor();if(!TestNotNull(TEXT("Approaching streams in the Spark actor"),Pickup))return false;
    TestEqual(TEXT("Failed defender spawning remains pending"),D->GetDivineSparkDefendersRemaining(),5);
    W.Hero->SetActorLocation(Pickup->GetActorLocation());
    TestFalse(TEXT("A sealed Spark cannot be collected even at its feet"),Pickup->TryCollect());
    M->MaximumEnemies=8;D->TickDivineSpark(1.f);
    int32 Defenders=0;const auto GuardActors=M->Enemies;
    for(ARogueEnemy* Enemy:GuardActors)if(D->IsDivineSparkGuard(Enemy))
    {
        ++Defenders;TestFalse(TEXT("Objective guardians cannot enter pursuit relocation"),Enemy->CanRelocateForPursuit());
        for(int32 Hit=0;Hit<3&&!Enemy->bDead;++Hit)Enemy->TakeHit(Enemy->MaxHealth*1000.f,false);
    }
    TestEqual(TEXT("A later retry creates every defender exactly once"),Defenders,5);
    TestTrue(TEXT("Five real defeats unseal the Spark"),D->IsDivineSparkUnsealed());
    W.Hero->SetActorLocation(Position+FVector(300,0,0));
    Pickup->AttractGlobally();M->Expedition->ActivateMagnet();
    TestFalse(TEXT("Victory/XP attraction cannot collect a Spark"),Pickup->IsAttracted()||Pickup->IsGloballyAttracted());
    TestFalse(TEXT("Remote collection is rejected"),Pickup->TryCollect());
    const FVector Shift(24000,-16000,0);D->ApplyDivineSparkWorldOffset(Shift,true);W.Hero->ApplyWorldOffset(Shift,true);Pickup->ApplyWorldOffset(Shift,true);
    FVector Shifted;D->GetDivineSparkMarker(Shifted);TestTrue(TEXT("Marker respects engine world rebase"),Shifted.Equals(Position+Shift,.01));
    W.Hero->SetActorLocation(Pickup->GetActorLocation());
    TestFalse(TEXT("An unsealed Spark still rejects a player with no eligible power"),Pickup->TryCollect());
    TestTrue(TEXT("Ineligible reward remains shielded and marked"),Pickup->IsDivineSparkShielded()&&D->GetDivineSparkMarker(Shifted));
    TestEqual(TEXT("Rejected collection awards no currency"),D->GetDivineSparkCount(),0);
    W.Give(TEXT("MoonScythe"));D->EvolutionImprovements.Add(TEXT("MoonScythe"),2);
    D->RecordEvolutionImprovement(TEXT("MoonScythe"),1);
    TestFalse(TEXT("Third improvement drops the eligibility shield immediately"),Pickup->IsDivineSparkShielded());
    D->DivineSparkCount=1;D->RefreshDivineSparkAvailability();
    TestTrue(TEXT("Already funded eligible power restores the shield"),Pickup->IsDivineSparkShielded());
    TestFalse(TEXT("Legacy banked currency cannot claim a surplus Spark"),Pickup->TryCollect());
    D->DivineSparkCount=0;D->RefreshDivineSparkAvailability();
    TestFalse(TEXT("Unfunded eligibility drops the shield again"),Pickup->IsDivineSparkShielded());
    TestTrue(TEXT("Eligible Spark collects"),Pickup->TryCollect());
    TestFalse(TEXT("Collected Spark cannot be collected twice"),Pickup->TryCollect());
    TestFalse(TEXT("Collected Spark marker is removed"),D->GetDivineSparkMarker(Shifted));
    TestEqual(TEXT("Choice holds exactly one unspent Spark"),D->GetDivineSparkCount(),1);
    TestTrue(TEXT("Pickup immediately pauses in the mandatory Evolution choice"),M->Phase==ERoguePhase::Paused&&M->bRunOverviewOpen&&D->IsEvolutionChoiceRequired());
    auto* HUD=W.World->SpawnActor<ARogueHUD>();
    for(int32 Attempt=0;Attempt<3;++Attempt)
    {
        M->TogglePause();M->ToggleRunOverview();HUD->NavigateRunOverviewBack();
        HUD->NotifyHitBoxClick(TEXT("EvolutionBack"));HUD->NotifyHitBoxClick(TEXT("CloseOverview"));
        HUD->NotifyHitBoxClick(TEXT("Resume"));HUD->NotifyHitBoxClick(TEXT("OverviewTab1"));
        TestFalse(TEXT("Invalid selection is not a dismissal"),D->TryAscend(TEXT("Missing.Evolution")));
        TestTrue(TEXT("Escape, Tab, stale clicks and invalid choices cannot resume or spend"),M->Phase==ERoguePhase::Paused&&M->bRunOverviewOpen&&D->IsEvolutionChoiceRequired()&&D->GetDivineSparkCount()==1);
    }
    const auto Branches=RoguePowerAscension::ForParent(TEXT("MoonScythe"));
    TestTrue(TEXT("One valid choice resolves the mandatory transaction"),D->TryAscend(Branches[0]->Id));
    TestTrue(TEXT("Successful choice immediately returns to gameplay"),M->Phase==ERoguePhase::Playing&&!M->bRunOverviewOpen&&!D->IsEvolutionChoiceRequired());
    TestEqual(TEXT("Successful choice spends exactly one Spark"),D->GetDivineSparkCount(),0);
    TestFalse(TEXT("Repeated choice cannot spend again"),D->TryAscend(Branches[0]->Id));
    TestEqual(TEXT("Six power-acquisition rewards remain separate"),M->PowerScrolls->GetRecordCount(),6);
    TestEqual(TEXT("Spark adds no independent power beyond the owned eligible parent"),D->GetAcquiredPowerCount(),1);
    D->TickDivineSpark(1.f);TestNull(TEXT("Consumed Spark does not respawn"),D->GetDivineSparkActor());
    D->Reset();W.Hero->SetActorLocation(FVector::ZeroVector);D->StartDivineSpark();
    TestEqual(TEXT("New run clears banked Spark"),D->GetDivineSparkCount(),0);
    TestTrue(TEXT("New run has a new stale-callback-safe identity"),D->GetDivineSparkRewardId()!=Id);
    D->Reset();M->ActiveMapId=RogueMaps::Shores();W.Arena->SetExpeditionMap(M->ActiveMapId);D->StartDivineSpark();
    TestEqual(TEXT("Shores creates no Spark records"),D->GetDivineSparkRewardCount(),0);
    TestFalse(TEXT("Shores creates no Spark edge marker"),D->GetDivineSparkMarker(Position));
    TestNull(TEXT("Shores creates no Spark actor"),D->GetDivineSparkActor());
    W.Give(TEXT("MoonScythe"));D->EvolutionImprovements.Add(TEXT("MoonScythe"),2);
    D->RecordEvolutionImprovement(TEXT("MoonScythe"),1);
    TestTrue(TEXT("Shores does not instruct players to find an impossible Spark"),D->GetEvolutionNotice().IsEmpty());
    TestTrue(TEXT("Shores does not advertise Evolution progress"),D->GetEvolutionProgressText(TEXT("MoonScythe")).IsEmpty());
    return true;
}
#endif
