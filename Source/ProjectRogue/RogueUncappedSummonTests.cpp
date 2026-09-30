#if WITH_DEV_AUTOMATION_TESTS

#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUncappedSummonPopulationTest,
    "ProjectRogue.Combat.UncappedSummonPopulation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePassiveSummonIntegrationTest,
    "ProjectRogue.Combat.PassiveSummonsRequireInvestmentWithoutPopulationCaps",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueUncappedSummonPopulationTest::RunTest(const FString& Parameters)
{
    if(!TestNotNull(TEXT("Engine for uncapped summon validation"),GEngine))return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Transient uncapped-summon world"),World))return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};

    ARogueGameMode* Mode=World->SpawnActor<ARogueGameMode>();
    ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    if(!Mode||!Hero)return false;
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
    Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Hero->SetActorLocation(FVector::ZeroVector);
    URogueSummonDirector* Director=Mode->Summons;
    if(!TestNotNull(TEXT("Summon director"),Director))return false;

    // Old population controls are intentionally inert. This fixture asks for far more
    // bodies than both the former global pool of 24 and the former two-wolf override.
    Director->SetBaseCapacity(1);Hero->Stats.WolfLimitOverride=2;
    FRogueSummonRequest Ghost;Ghost.Kind=ERogueSummonKind::Ghost;Ghost.SourceId=TEXT("SharedGhostSource");Ghost.MaxHealth=20.f;Ghost.Duration=120.f;
    FRogueSummonRequest Wolf=Ghost;Wolf.Kind=ERogueSummonKind::AlphaWolf;Wolf.SourceId=TEXT("UnboundedWolves");
    Director->Maintain(Ghost.SourceId,Ghost,30);
    Director->Maintain(Wolf.SourceId,Wolf,10);
    for(int32 Frame=0;Frame<8;++Frame)Director->TickComponent(.1f,LEVELTICK_All,nullptr);
    FRogueSummonSnapshot Snapshot=Director->GetSnapshot();
    TestTrue(TEXT("Independent maintained sources reach every requested body above the old pool ceiling"),
        Snapshot.ActiveCount==40&&Snapshot.Ghosts==30&&Snapshot.Wolves==10&&Snapshot.PoolCount>=40);
    TestEqual(TEXT("Exactly one visible Alpha leads an uncapped wolf population"),Snapshot.AlphaLeaders,1);
    TestEqual(TEXT("Compatibility capacity no longer limits admission"),Director->GetCapacity(),Snapshot.ActiveCount);
    TestEqual(TEXT("The legacy wolf-limit query reports no gameplay limit"),Director->GetWolfLimit(),MAX_int32);

    // A temporary army with the same source identity must coexist with, rather than be
    // mistaken for, the maintained formation or displaced by it.
    TestEqual(TEXT("A 32-body burst is fully accepted"),Director->SummonBurst(Ghost,32),32);
    for(int32 Frame=0;Frame<4;++Frame)Director->TickComponent(.1f,LEVELTICK_All,nullptr);
    Snapshot=Director->GetSnapshot();
    TestTrue(TEXT("Staged bursts eventually coexist at full count with maintained armies"),
        Snapshot.ActiveCount==72&&Snapshot.Ghosts==62&&Snapshot.Wolves==10&&Snapshot.PoolCount>=72);
    Director->RemoveFormation(Ghost.SourceId);
    Snapshot=Director->GetSnapshot();
    TestTrue(TEXT("Removing a maintained source leaves same-source temporary summons intact"),
        Snapshot.ActiveCount==42&&Snapshot.Ghosts==32&&Snapshot.Wolves==10);

    // Maintained casualties reform after a meaningful delay rather than rebuilding the
    // whole army on the director's next maintenance pulse.
    ARogueSummon* Casualty=nullptr;
    for(ARogueSummon* Ally:Director->GetPool())
        if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf){Casualty=Ally;break;}
    if(!TestNotNull(TEXT("Living maintained wolf casualty"),Casualty))return false;
    Casualty->ReceiveDamage(10000.f);
    Director->TickComponent(.1f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("A killed maintained summon is not replaced immediately"),Director->GetSnapshot().Wolves,9);
    Director->TickComponent(3.8f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("Reformation remains pending before four seconds"),Director->GetSnapshot().Wolves,9);
    Director->TickComponent(.3f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("The missing maintained body reforms after about four seconds"),Director->GetSnapshot().Wolves,10);
    return true;
}

bool FRoguePassiveSummonIntegrationTest::RunTest(const FString& Parameters)
{
    if(!TestNotNull(TEXT("Engine for passive-summon integration"),GEngine))return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Transient passive-summon world"),World))return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    ARogueGameMode* Mode=World->GetAuthGameMode<ARogueGameMode>();ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Mode||!Hero)return false;
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->StartRun();
    URogueDivinity* Divinity=Mode->Divinity;URogueSummonDirector* Director=Mode->Summons;
    if(!Divinity||!Director)return false;
    const auto Give=[&](FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {const int32 Index=URogueDivinity::FindPower(Id);Mode->BoonRanks[Index]=Rank;Mode->BoonRarities[Index]=Rarity;};
    const auto ClearPowers=[&]()
    {
        Director->Reset();Divinity->Reset();
        Mode->BoonRanks.Init(0,URogueProgression::GetBoons().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Hero->RefreshStats();
    };
    const auto Synchronize=[&]()
    {
        Divinity->Tick(.81f);
        for(int32 Frame=0;Frame<4;++Frame)Director->TickComponent(.1f,LEVELTICK_All,nullptr);
    };
    const auto CountSource=[&](FName Source)
    {
        int32 Count=0;for(const ARogueSummon* Ally:Director->GetPool())
            if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==Source)++Count;
        return Count;
    };
    const auto FindSource=[&](FName Source)
    {
        for(ARogueSummon* Ally:Director->GetPool())
            if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetSourceId()==Source)return Ally;
        return static_cast<ARogueSummon*>(nullptr);
    };

    ClearPowers();const FRogueStats WithoutPact=Hero->Stats;
    Give(TEXT("GravePact"),3,ERogueRarity::Legendary);Hero->RefreshStats();
    constexpr float LegendaryPactValue=6.3f;
    TestTrue(TEXT("Grave Pact applies +10% summon damage and +3% speed per effective value"),
        FMath::IsNearlyEqual(Hero->Stats.SummonDamageMultiplier,WithoutPact.SummonDamageMultiplier+.10f*LegendaryPactValue,.001f)&&
        FMath::IsNearlyEqual(Hero->Stats.SummonAttackSpeedMultiplier,WithoutPact.SummonAttackSpeedMultiplier+.03f*LegendaryPactValue,.001f));
    TestEqual(TEXT("Each Grave Pact rank records one passive Bound Shade"),Hero->Stats.SummonCapacityBonus-WithoutPact.SummonCapacityBonus,3);
    Synchronize();
    TestEqual(TEXT("Three Grave Pact ranks maintain three real Bound Shades"),CountSource(TEXT("PassiveBoundShades")),3);
    ARogueSummon* BoundShade=FindSource(TEXT("PassiveBoundShades"));
    if(!TestNotNull(TEXT("A real Bound Shade exposes its formation request"),BoundShade))return false;
    TestTrue(TEXT("Bound Shade applies the committed summon multiplier exactly once"),
        FMath::IsNearlyEqual(BoundShade->GetAttackDamage(),BoundShade->GetBaseRequest().Damage*Hero->Stats.SummonDamageMultiplier,.01f)&&
        FMath::IsNearlyEqual(BoundShade->GetBaseRequest().AttackInterval,1.25f,.001f));

    ClearPowers();Give(TEXT("ArmyOfForgotten"));Give(TEXT("ProcessionOfStyx"));Hero->RefreshStats();Synchronize();
    TestEqual(TEXT("Legendary formations no longer add redundant passive-summon points"),Hero->Stats.SummonCapacityBonus,0);
    TestTrue(TEXT("Army and Procession retain their six authored bodies apiece without bonus Shades"),
        CountSource(TEXT("ArmyOfForgotten"))==6&&CountSource(TEXT("ProcessionOfStyx"))==6&&CountSource(TEXT("PassiveBoundShades"))==0);

    ClearPowers();Hero->Stats.SummonCapacityBonus=5;Synchronize();
    TestEqual(TEXT("The aggregate former-capacity stat manifests every point as a real Bound Shade"),CountSource(TEXT("PassiveBoundShades")),5);

    ClearPowers();Give(TEXT("AsphodelLegion"));Hero->RefreshStats();Synchronize();
    ARogueSummon* Warrior=FindSource(TEXT("AsphodelLegion"));if(!TestNotNull(TEXT("Asphodel formation member"),Warrior))return false;
    const float FormationDamage=Warrior->GetBaseRequest().Damage;
    Hero->Stats.IndependentPowerDamageBonus=2.f;
    Divinity->Tick(.81f);Director->TickComponent(.81f,LEVELTICK_All,nullptr);
    Warrior=FindSource(TEXT("AsphodelLegion"));
    TestTrue(TEXT("Independent Power Damage does not multiply a summon formation request"),Warrior&&FMath::IsNearlyEqual(Warrior->GetBaseRequest().Damage,FormationDamage,.001f));

    Mode->EndRun(false);Mode->ReturnToPreparation();
    URogueProgression* Profile=Mode->Progression;
    TestTrue(TEXT("Pack integration selects Keiana's stable character identity"),Profile->SelectCharacter(TEXT("StyxWolf")));
    Profile->TalentRanks.Init(0,Profile->GetTalents().Num());
    const int32 PackOath=Profile->FindTalentIndex(TEXT("StyxWolf.PackOath"));
    if(!TestTrue(TEXT("Pack Oath keeps its stable talent identity"),Profile->TalentRanks.IsValidIndex(PackOath)))return false;
    Profile->TalentRanks[PackOath]=1;
    FRandomStream Random(91173);const int32 BondIndex=Profile->Inventory.Add(Profile->GenerateNamedItem(Random,1,TEXT("PackwardensBond")));
    TestTrue(TEXT("Packwarden's Bond equips before the pack run"),Profile->EquipItem(BondIndex,3));
    Mode->StartRun();Give(TEXT("AlphaPack"),3);Hero->RefreshStats();Synchronize();
    TestTrue(TEXT("Packwarden, Pack Oath and Alpha Pack all add their full wolf populations"),
        CountSource(TEXT("PackwardensBond"))==2&&CountSource(TEXT("Talent.PackOath"))==2&&CountSource(TEXT("AlphaPack"))==4&&Director->GetSnapshot().Wolves==8);
    int32 Bonded=0,OtherWolves=0;
    for(const ARogueSummon* Ally:Director->GetPool())if(IsValid(Ally)&&Ally->IsActive()&&Ally->GetKind()==ERogueSummonKind::AlphaWolf)
    {if(Ally->IsPackwardenBound())++Bonded;else ++OtherWolves;}
    TestTrue(TEXT("Only the necklace's pair is bonded while every additional wolf remains active"),Bonded==2&&OtherWolves==6);
    return true;
}

#endif
