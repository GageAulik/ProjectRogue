#if WITH_DEV_AUTOMATION_TESTS
#include "RogueBossHealthBalance.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueEncounterDirector.h"
#include "RoguePassageBalance.h"
#include "RogueCausewaySchedule.h"
#include "RogueCausewayCombat.h"
#include "RogueSanctuaryUpgrades.h"
#include "RogueEvolutionDamageAudit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Dom/JsonObject.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueBossHealthBalanceTest,
    "ProjectRogue.BossHealth.AuthoredArrivalScalingAndFractionalDamage",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueBossHealthBalanceTest::RunTest(const FString& Parameters)
{
    if(!TestNotNull(TEXT("Engine"),GEngine))return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Isolated boss health world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Mode=World->SpawnActor<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    if(!TestNotNull(TEXT("Mode"),Mode)||!TestNotNull(TEXT("Hero"),Hero))return false;
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
    Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Mode->RunId=FGuid::NewGuid();
    Mode->RunReport=NewObject<URogueRunReport>(Mode);
    const auto Enemy=[&](int32 Kind)
    {auto* E=World->SpawnActor<ARogueEnemy>();E->Mode=Mode;E->Initialize(Kind,1.f);return E;};

    TestEqual(TEXT("Chapter I authored Warden health is unchanged"),Mode->EnemyArchetypes[5].BaseHealth,27000.f);
    TestEqual(TEXT("Chapter II miniboss authored health is unchanged"),Mode->EnemyArchetypes[ARogueEnemy::ScorpionMinibossKind].BaseHealth,3400.f);
    TestEqual(TEXT("Chapter III ordinary enemy health is unchanged"),Mode->EnemyArchetypes[ARogueEnemy::OathboundHopliteKind].BaseHealth,72.f);
    TestEqual(TEXT("Chapter III champion health is unchanged"),Mode->EnemyArchetypes[ARogueEnemy::CerberanGatekeeperKind].BaseHealth,2300.f);
    TestEqual(TEXT("Talos uses fixed authored health"),Mode->EnemyArchetypes[ARogueEnemy::TalosKind].BaseHealth,RogueBossHealthBalance::TalosBaseHealth);
    TestEqual(TEXT("Aeacus catalog agrees with the standalone archetype"),Mode->EnemyArchetypes[ARogueEnemy::AeacusKind].BaseHealth,RogueCausewayCombat::Archetype(ARogueEnemy::AeacusKind).BaseHealth);

    const auto* HealthDifficulty=RogueSanctuaryUpgrades::FindDifficulty(TEXT("EnemyHealth"));
    if(!TestNotNull(TEXT("Existing health difficulty"),HealthDifficulty))return false;
    for(int32 Kind:{ARogueEnemy::TalosKind,ARogueEnemy::AeacusKind})
    {
        const bool Causeway=Kind==ARogueEnemy::AeacusKind;
        Mode->ActiveMapId=Causeway?TEXT("MourningCauseway"):TEXT("AshenDunes");
        Mode->RunTime=Mode->RunDuration=Causeway?1800.f:1200.f;Mode->EnemyHealthMultiplier=1.f;
        const float SpawnScale=(1.f+900.f/650.f)*(Causeway?RogueCausewaySchedule::Health(Mode->RunTime):1.f);
        const float Factor=SpawnScale*RoguePassageBalance::HealthGrowth(Mode->ActiveMapId,1.f)*RogueEncounterDirector::DurabilityForStage(Kind,1.f);
        TestTrue(TEXT("Normal arrival factor retains existing chapter and stage scaling"),
            FMath::IsNearlyEqual(Factor,Causeway?41.5495384615f:13.2346153846f,.00002f));
        auto* Boss=Enemy(Kind);
        for(int32 DifficultyRank:{0,HealthDifficulty->RankCosts.Num()})
        {
            Mode->RunDifficulty=FRogueDifficultyEffects();
            RogueSanctuaryUpgrades::AddDifficultyRank(Mode->RunDifficulty,*HealthDifficulty,DifficultyRank);
            Boss->Initialize(Kind,SpawnScale);
            const float Expected=Mode->EnemyArchetypes[Kind].BaseHealth*Factor*Mode->RunDifficulty.HealthMultiplier;
            TestTrue(TEXT("Arrival health keeps existing difficulty multiplication exactly once"),FMath::IsNearlyEqual(Boss->MaxHealth,Expected,8.f));
            TestTrue(TEXT("Fresh high-health boss starts full and finite"),FMath::IsFinite(Boss->Health)&&Boss->Health==Boss->MaxHealth&&Boss->GetPreciseHealth()==double(Boss->Health));
            const float BeforeChangingBuild=Boss->MaxHealth;
            Hero->Stats.Damage=100000000.f;Hero->Stats.AttackInterval=.001f;
            Boss->Initialize(Kind,SpawnScale);
            TestEqual(TEXT("Authored health never adapts to player damage"),Boss->MaxHealth,BeforeChangingBuild);
        }

        // Actual fractional DoT contacts must remove health and be reported
        // immediately, even before the float presentation pool changes by one ULP.
        Mode->RunReport->BeginRun(Mode);Hero->Stats=FRogueStats();
        const double Starting=Boss->GetPreciseHealth();double Observed=0.;
        auto PreviousObserver=MoveTemp(RogueEvolutionDamageAudit::Observer);
        RogueEvolutionDamageAudit::Observer=[&](const auto& Event){if(Event.Enemy==Boss)Observed+=Event.ActualHpLost;};
        ON_SCOPE_EXIT {RogueEvolutionDamageAudit::Observer=MoveTemp(PreviousObserver);};
        FRogueDamageHit Tick;Tick.Amount=.125f;Tick.Type=ERogueDamageType::Magic;
        Tick.SourceId=TEXT("Power.BossHealthTick");Tick.Delivery=ERogueDamageDelivery::DamageOverTime;
        Tick.bAllowEquipmentProcs=Tick.bAllowStatus=false;
        Boss->TakeTypedHit(Tick);
        TestEqual(TEXT("A sub-ULP boss tick removes its exact amount immediately"),Starting-Boss->GetPreciseHealth(),.125);
        TestEqual(TEXT("Immediate report records sub-ULP health loss"),Mode->RunReport->GetSummary().TotalDamage,.125);
        for(int32 I=1;I<1000;++I)Boss->TakeTypedHit(Tick);
        TestEqual(TEXT("Repeated tiny ticks accumulate without being rounded away"),Starting-Boss->GetPreciseHealth(),125.);
        TestEqual(TEXT("Reported damage equals exact health lost"),Mode->RunReport->GetSummary().TotalDamage,125.);
        TestEqual(TEXT("Audit observer agrees with precise damage and reporting"),Observed,125.);
        Mode->RunReport->BeginRun(Mode);
        Boss->ApplyDamageToPools(.125f,TEXT("Power.PrimaryFraction"),false,TEXT("Power.SecondaryFraction"),.2f);
        double SplitTotal=0.;for(const auto& Entry:Mode->RunReport->GetSummary().Damage)SplitTotal+=Entry.Damage;
        TestEqual(TEXT("Fractional primary and secondary attribution exactly partition one hit"),SplitTotal,.125);
        TestEqual(TEXT("Split attribution credits health once in the report total"),Mode->RunReport->GetSummary().TotalDamage,.125);
        const double ExactFraction=Boss->GetPreciseHealth()/double(Boss->MaxHealth);
        const float DisplayFraction=Boss->Health/FMath::Max(1.f,Boss->MaxHealth);
        TestTrue(TEXT("High-health UI ratio remains finite, bounded and accurate"),FMath::IsFinite(DisplayFraction)&&DisplayFraction>=0.f&&DisplayFraction<=1.f&&FMath::Abs(double(DisplayFraction)-ExactFraction)<.000001);

        // Changes made by healing or fixture overrides discard an obsolete
        // rounding remainder; reinitialization also starts a completely fresh pool.
        Boss->TakeTypedHit(Tick);Boss->Health+=32.f;
        const double Restored=double(Boss->Health);Boss->TakeTypedHit(Tick);
        TestEqual(TEXT("External healing synchronizes before the next tiny hit"),Restored-Boss->GetPreciseHealth(),.125);
        Boss->Health=Boss->MaxHealth*.8f;const double Assigned=double(Boss->Health);
        Boss->TakeTypedHit(Tick);TestEqual(TEXT("External health assignment discards the old remainder"),Assigned-Boss->GetPreciseHealth(),.125);
        // Changing only the maximum must be isolated from a newly raised phase
        // floor. Complete the final phase without changing the current pool.
        if(Causeway){Boss->CausewayPhase=3;Boss->bCausewayPhaseComplete=true;}
        else {Boss->DunesPhase=3;Boss->bDunesPhasePatternComplete=true;}
        Boss->MaxHealth*=2.f;const double BeforeNewMaximum=double(Boss->Health);
        Boss->TakeTypedHit(Tick);TestEqual(TEXT("An external maximum-health change resynchronizes the precise pool"),BeforeNewMaximum-Boss->GetPreciseHealth(),.125);
        Boss->Initialize(Kind,SpawnScale);TestEqual(TEXT("Reinitializing clears fractional damage state"),Boss->GetPreciseHealth(),double(Boss->MaxHealth));

        Mode->RunReport->BeginRun(Mode);Observed=0.;
        const double PhaseStarting=Boss->GetPreciseHealth();
        Boss->ApplyDamageToPools(.125f,TEXT("Power.BossHealthTick"));
        Boss->ApplyDamageToPools(100000000.f,TEXT("Power.BossHealthBurst"));
        const double FirstFloor=double(Boss->MaxHealth*.66f);
        TestEqual(TEXT("Opening burst stops at the existing 66-percent boundary"),Boss->GetPreciseHealth(),FirstFloor);
        TestEqual(TEXT("Clipped floor hit plus fractional tick exactly partitions health loss"),Mode->RunReport->GetSummary().TotalDamage,PhaseStarting-FirstFloor);
        TestEqual(TEXT("Observer retains fractional precision through a large clipped floor hit"),Observed,PhaseStarting-FirstFloor);
        const double DamageAtFloor=Mode->RunReport->GetSummary().TotalDamage;
        for(int32 I=0;I<128;++I)Boss->ApplyDamageToPools(.125f,TEXT("Power.BossHealthTick"));
        TestEqual(TEXT("Blocked floor damage has no health loss"),Boss->GetPreciseHealth(),FirstFloor);
        TestEqual(TEXT("Blocked damage is neither credited nor banked"),Mode->RunReport->GetSummary().TotalDamage,DamageAtFloor);
        if(Causeway)Boss->bCausewayPhaseComplete=true;else Boss->bDunesPhasePatternComplete=true;
        Boss->ApplyDamageToPools(.125f,TEXT("Power.BossHealthTick"));
        TestEqual(TEXT("Opening the next threshold cannot release discarded damage"),FirstFloor-Boss->GetPreciseHealth(),.125);
        Boss->ApplyDamageToPools(100000000.f,TEXT("Power.BossHealthBurst"));
        const double SecondFloor=double(Boss->MaxHealth*.33f);
        TestEqual(TEXT("Completed phase one keeps phase two's existing boundary"),Boss->GetPreciseHealth(),SecondFloor);
        if(Causeway){Boss->CausewayPhase=2;Boss->bCausewayPhaseComplete=true;}
        else {Boss->DunesPhase=2;Boss->bDunesPhasePatternComplete=true;}
        Boss->ApplyDamageToPools(100000000.f,TEXT("Power.BossHealthBurst"));
        TestEqual(TEXT("The final required pattern still protects one Life"),Boss->GetPreciseHealth(),1.);
        if(Causeway){Boss->CausewayPhase=3;Boss->bCausewayPhaseComplete=false;}
        else {Boss->DunesPhase=3;Boss->bDunesPhasePatternComplete=false;}
        Boss->ApplyDamageToPools(.125f,TEXT("Power.BossHealthTick"));
        TestEqual(TEXT("An incomplete final phase cannot be killed by a fractional tick"),Boss->GetPreciseHealth(),1.);
        if(Causeway)Boss->bCausewayPhaseComplete=true;else Boss->bDunesPhasePatternComplete=true;
        Boss->ApplyDamageToPools(.25f,TEXT("Power.BossHealthTick"));
        Boss->ApplyDamageToPools(100.f,TEXT("Power.BossHealthBurst"));
        TestEqual(TEXT("A completed final phase allows normal lethal damage"),Boss->Health,0.f);
        TestEqual(TEXT("A full boss pool is counted exactly once across all floors"),Mode->RunReport->GetSummary().TotalDamage,PhaseStarting);
        TestEqual(TEXT("All precision events partition the full boss pool"),Observed,PhaseStarting);
        const double BeforeInvalid=Mode->RunReport->GetSummary().TotalDamage;
        Boss->ApplyDamageToPools(-100.f,TEXT("Power.Invalid"));Boss->ApplyDamageToPools(0.f,TEXT("Power.Invalid"));
        TestTrue(TEXT("Invalid or negative damage cannot heal or credit a boss"),Boss->Health==0.f&&Mode->RunReport->GetSummary().TotalDamage==BeforeInvalid);
        Boss->Destroy();
    }

    // Ordinary enemies retain their existing pool/overkill and shield behavior.
    Mode->RunDifficulty=FRogueDifficultyEffects();Mode->RunReport->BeginRun(Mode);
    auto* Ordinary=Enemy(0);Ordinary->Health=Ordinary->MaxHealth=1000.f;Ordinary->Shield=20.f;
    Ordinary->ApplyDamageToPools(100.f,TEXT("Test.Shield"));
    TestTrue(TEXT("A shield-breaking hit still has no Life spill or damage credit"),Ordinary->Shield==0.f&&Ordinary->Health==1000.f&&Mode->RunReport->GetSummary().TotalDamage==0.);
    Ordinary->ApplyDamageToPools(1250.f,TEXT("Test.Ordinary"));
    TestTrue(TEXT("Ordinary overkill retains actual Life loss"),Ordinary->Health==0.f&&Mode->RunReport->GetSummary().TotalDamage==1000.);

    // The existing Ashen Heel trigger requires a direct spear hit that actually
    // removed Life from a target below 50%. Tiny boss contacts still qualify;
    // shield-only and blocked phase-floor contacts retain their exclusions.
    Mode->Phase=ERoguePhase::Preparation;Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));
    FRandomStream ItemRandom(810238);
    const int32 HeelIndex=Mode->Progression->Inventory.Add(Mode->Progression->GenerateNamedItem(ItemRandom,1,TEXT("AshenHeel")));
    TestTrue(TEXT("Transient named-item fixture equips through normal rules"),Mode->Progression->EquipItem(HeelIndex));
    Mode->Phase=ERoguePhase::Playing;Hero->NamedItemState.Reset();Hero->NamedItemState.Refresh(Mode);
    TestTrue(TEXT("Actual equipped Ashen Heel supplies the existing post-hit trigger"),Hero->NamedItemState.Has(TEXT("AshenHeel")));
    for(int32 Kind:{ARogueEnemy::TalosKind,ARogueEnemy::AeacusKind})
    {
        auto* Boss=Enemy(Kind);Boss->MaxHealth=24000000.f;Boss->Health=Boss->MaxHealth*.4f;
        if(Kind==ARogueEnemy::AeacusKind)Boss->CausewayPhase=2;else Boss->DunesPhase=2;
        FRogueDamageHit Direct;Direct.Amount=.125f;Direct.Type=ERogueDamageType::Magic;
        Direct.SourceId=URogueRunReport::WeaponSource(ERogueWeapon::Spear);
        Direct.Delivery=ERogueDamageDelivery::Weapon|ERogueDamageDelivery::Melee;Direct.bAllowStatus=false;
        Boss->Shield=20.f;Boss->TakeTypedHit(Direct);
        TestEqual(TEXT("A shield-only direct boss hit cannot activate the health-loss item gate"),Boss->GetSlowRemaining(),0.f);
        Boss->Shield=0.f;Boss->Health=Boss->MaxHealth*.33f;Boss->TakeTypedHit(Direct);
        TestEqual(TEXT("A phase-floor-blocked direct boss hit cannot activate the health-loss item gate"),Boss->GetSlowRemaining(),0.f);
        Boss->Health=Boss->MaxHealth*.4f;const float DisplayBefore=Boss->Health;const double ExactBefore=Boss->GetPreciseHealth();
        Boss->TakeTypedHit(Direct);
        TestEqual(TEXT("The direct test contact is genuinely below the float health ULP"),Boss->Health,DisplayBefore);
        TestEqual(TEXT("A sub-ULP direct contact still removes actual boss Life"),ExactBefore-Boss->GetPreciseHealth(),.125);
        TestTrue(TEXT("A real fractional health hit satisfies the existing post-hit trigger"),Boss->GetSlowRemaining()>0.f&&Boss->GetSlowFraction()==.2f);
        Boss->Destroy();
    }

    // The unchanged JSON schema carries fractional Life without a float cast.
    FRogueTelemetryRecording Recording;Recording.Damage(1.f,TEXT("Test.Precise"),4000000.125,ERogueDamageType::Magic,ERogueDamageDelivery::Area);
    Recording.CloseWindows(2.f);FJsonObject Json;Recording.WriteJson(Json);
    const auto& Windows=Json.GetArrayField(TEXT("combat_windows"));
    TestEqual(TEXT("A precise telemetry impact creates one existing-format window"),Windows.Num(),1);
    if(Windows.Num())TestEqual(TEXT("Telemetry JSON preserves fractional Life after a large clipped hit"),Windows[0]->AsObject()->GetNumberField(TEXT("damage")),4000000.125);
    return true;
}
#endif
