#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArena.h"
#include "RogueCausewaySchedule.h"
#include "RogueCausewayCorpses.h"
#include "RogueCausewayWorld.h"
#include "RogueEnemy.h"
#include "RogueExpedition.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueObolLedger.h"
#include "RoguePowerScrolls.h"
#include "RoguePickup.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditProcessionGapTest,
    "ProjectRogue.FullAudit.World.ProcessionCrossesAuthoredGapAcrossFrameRates",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueFullAuditProcessionGapTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Isolated production-terrain audit world"), World)) return false;
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* GameInstance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = GameInstance;
    World->SetGameInstance(GameInstance);
    World->GetWorldSettings()->DefaultGameMode = ARogueGameMode::StaticClass();
    if (!World->SetGameMode(FURL())) return false;
    auto* Mode = World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero = World->SpawnActor<ARogueHero>();
    auto* Arena = World->SpawnActor<ARogueArena>();
    if (!Mode || !Hero || !Arena) return false;
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    Mode->Hero = Hero;
    Mode->Progression = URogueProgression::CreateTransientProfile(GameInstance);
    TestFalse(TEXT("Regression never writes a player profile"), Mode->Progression->IsPersistentProfile());
    if (!Mode->Progression->RecordExpeditionVictory(TEXT("AshenDunes")) ||
        !Mode->SelectExpedition(TEXT("MourningCauseway"))) return false;
    FVector ReferenceEnd = FVector::ZeroVector;
    for (int32 Frequency : {30, 60, 120})
    {
        // Each sample starts with the real director's permanent slots. Only
        // the observed bodies tick, with the hero far from their terrain route.
        Mode->Phase = ERoguePhase::Preparation;
        Mode->StartRun();
        Mode->LootChance = Mode->HeartDropChance = Mode->MagnetDropChance = Mode->OdynLightningDropChance = 0.f;
        Mode->RunTime = RogueCausewaySchedule::ProcessionTime;
        Mode->Tick(0.f);
        ARogueEnemy* Outer = nullptr;
        ARogueEnemy* Center = nullptr;
        ARogueEnemy* Casualty = nullptr;
        int32 ProcessionCount = 0;
        for (ARogueEnemy* Enemy : Mode->Enemies)
        {
            if (!IsValid(Enemy) || !Enemy->IsFuneralProcessionMember()) continue;
            ++ProcessionCount;
            const auto Formation = Enemy->GetFormationSnapshot();
            if (Formation.GroupId != 7001) continue;
            if (Formation.Slot == RogueCausewaySchedule::ProcessionColumns - 1) Outer = Enemy;
            if (Formation.Slot == RogueCausewaySchedule::ProcessionColumns / 2) Center = Enemy;
            if (Formation.Slot == RogueCausewaySchedule::ProcessionColumns / 2 - 1) Casualty = Enemy;
        }
        TestEqual(TEXT("Both complete production processions were delivered"), ProcessionCount,
            RogueCausewaySchedule::ProcessionMembers * 2);
        if (!TestNotNull(TEXT("Production positive-side outer slot"), Outer) ||
            !TestNotNull(TEXT("Production center slot control"), Center) ||
            !TestNotNull(TEXT("Production neighboring casualty slot"), Casualty)) return false;
        TestTrue(TEXT("The outer actor starts in the authored slot"),
            Arena->ToLogicalPosition(Outer->GetActorLocation()).Equals(FVector(23000, 858, 0), .01f));
        Casualty->TakeHit(100000000.f, false);
        if (!TestTrue(TEXT("The neighboring member is actually defeated"), Casualty->bDead)) return false;
        const int32 KillsAfterCasualty = Mode->Kills;
        const int64 EarnedExperience = Mode->Experience + Mode->Expedition->GetOutstandingExperience();
        TestEqual(TEXT("A real casualty grants exactly one kill"), KillsAfterCasualty, 1);
        TestTrue(TEXT("The casualty earns its ordinary experience reward"), EarnedExperience > 0);

        const float DeltaSeconds = 1.f / Frequency;
        bool StayedOnFloor = true, BoundedMotion = true;
        for (int32 Frame = 1; Frame <= 240 * Frequency; ++Frame)
        {
            Mode->RunTime = RogueCausewaySchedule::ProcessionTime + float(Frame) / Frequency;
            const FVector Before = Outer->GetActorLocation();
            Outer->Tick(DeltaSeconds);
            Center->Tick(DeltaSeconds);
            StayedOnFloor &= RogueCausewayWorld::IsWalkable(
                Arena->ToLogicalPosition(Outer->GetActorLocation()), Outer->CollisionRadius);
            BoundedMotion &= FVector::Dist2D(Before, Outer->GetActorLocation()) <= 15.625 * DeltaSeconds + .002;
        }
        const FVector OuterEnd = Arena->ToLogicalPosition(Outer->GetActorLocation());
        const FVector CenterEnd = Arena->ToLogicalPosition(Center->GetActorLocation());
        AddInfo(FString::Printf(TEXT("After 240 seconds at %d Hz: outer=%s, center=%s"),
            Frequency, *OuterEnd.ToString(), *CenterEnd.ToString()));
        TestTrue(TEXT("Marching keeps the outer actor on the actual floor"), StayedOnFloor);
        TestTrue(TEXT("Every detour step stays within its speed budget"), BoundedMotion);
        TestTrue(TEXT("Unobstructed control advances at the authored speed"),
            FMath::Abs(CenterEnd.X - 19250.) < 2.);
        // The first positive-side gap is X=[20992,21376], Y=[760,1600].
        TestTrue(TEXT("Outer member routes past the actual gap at every tested frame rate"),
            OuterEnd.X < 20992. - Outer->CollisionRadius);
        if (Frequency == 30) ReferenceEnd = OuterEnd;
        else TestTrue(TEXT("Changing frame rate preserves the completed detour within one body radius"),
            FVector::Dist2D(ReferenceEnd, OuterEnd) < Outer->CollisionRadius);
        TestEqual(TEXT("Terrain routing retains the outer member's original slot"),
            Outer->GetFormationSnapshot().Slot, RogueCausewaySchedule::ProcessionColumns - 1);
        TestEqual(TEXT("A neighbor's death never renumbers the center slot"),
            Center->GetFormationSnapshot().Slot, RogueCausewaySchedule::ProcessionColumns / 2);
        TestTrue(TEXT("The surviving center keeps its lane rather than closing the casualty gap"),
            FMath::Abs(CenterEnd.Y) < .01);

        // Revisit the actual scheduler after the death; delivery flags must
        // neither replace the missing slot nor repeat its defeat rewards.
        Mode->Tick(0.f);
        int32 LivingProcessionCount = 0;
        bool ReplacedCasualty = false;
        for (const ARogueEnemy* Enemy : Mode->Enemies)
            if (IsValid(Enemy) && Enemy->IsFuneralProcessionMember())
            {
                ++LivingProcessionCount;
                const auto Formation = Enemy->GetFormationSnapshot();
                ReplacedCasualty |= Formation.GroupId == 7001 &&
                    Formation.Slot == RogueCausewaySchedule::ProcessionColumns / 2 - 1;
            }
        TestEqual(TEXT("Procession retains its real casualty"), LivingProcessionCount,
            RogueCausewaySchedule::ProcessionMembers * 2 - 1);
        TestFalse(TEXT("Repeated scheduling cannot refill a killed slot"), ReplacedCasualty);
        TestEqual(TEXT("Routing and scheduling never duplicate a casualty's kill"), Mode->Kills, KillsAfterCasualty);
        TestEqual(TEXT("Routing and scheduling never duplicate earned experience"),
            Mode->Experience + Mode->Expedition->GetOutstandingExperience(), EarnedExperience);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueFullAuditRootedPopulationTest,
    "ProjectRogue.FullAudit.World.RemoteRootedIdolsDoNotExhaustMobileReinforcements",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueFullAuditRootedPopulationTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Isolated rooted-population audit world"), World)) return false;
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* GameInstance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = GameInstance;
    World->SetGameInstance(GameInstance);
    World->GetWorldSettings()->DefaultGameMode = ARogueGameMode::StaticClass();
    if (!World->SetGameMode(FURL())) return false;
    auto* Mode = World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero = World->SpawnActor<ARogueHero>();
    auto* Arena = World->SpawnActor<ARogueArena>();
    if (!Mode || !Hero || !Arena) return false;
    World->InitializeActorsForPlay(FURL());
    World->BeginPlay();
    Mode->Hero = Hero;
    Mode->Progression = URogueProgression::CreateTransientProfile(GameInstance);
    TestFalse(TEXT("Rooted-population fixture never writes a player profile"), Mode->Progression->IsPersistentProfile());
    if (!Mode->Progression->RecordExpeditionVictory(TEXT("AshenDunes")) ||
        !Mode->SelectExpedition(TEXT("MourningCauseway"))) return false;
    Mode->StartRun();
    Hero->Camera->SetOrthoWidth(1500.f);
    Mode->RunTime = RogueCausewaySchedule::ApexTime;
    const int32 Limit = Mode->GetEnemyPopulationLimit();
    TestTrue(TEXT("Fixture uses the actual default late-run capacity"), Limit >= 360);

    // Represent the reachable accumulated state of travelling while defeating
    // mobile pursuers and leaving stationary idols behind. Each body is spawned
    // through the production allocator on distinct, valid, distant bridge floor.
    TArray<ARogueEnemy*> Idols;
    TArray<FVector> OriginalPositions;
    for (int32 Index = 0; Index < Limit - 1; ++Index)
    {
        const FVector Position(7000. + (Index / 9) * 120., (Index % 9 - 4) * 150., 0);
        if (!TestTrue(TEXT("Distant accumulated idol has real walkable floor"),
            RogueCausewayWorld::IsWalkable(Position, 29.))) return false;
        ARogueEnemy* Idol = Mode->SpawnEnemy(ARogueEnemy::MourningIdolKind, &Position);
        if (!TestNotNull(TEXT("Ordinary idol fills the real spawn allocation"), Idol)) return false;
        Idols.Add(Idol);
        OriginalPositions.Add(Position);
    }
    bool AllRooted = true;
    for (int32 Index = 0; Index < Idols.Num(); ++Index)
    {
        Idols[Index]->Tick(1.f);
        AllRooted &= Idols[Index]->GetActorLocation().Equals(OriginalPositions[Index], .01f) &&
            !Idols[Index]->CanRelocateForPursuit();
    }
    TestTrue(TEXT("Unengaged idols neither walk nor qualify for distant pursuit"), AllRooted);

    const FVector MobilePosition(19000, 0, 0);
    ARogueEnemy* DistantMobile = Mode->SpawnEnemy(ARogueEnemy::OathboundHopliteKind, &MobilePosition);
    if (!TestNotNull(TEXT("A mobile pursuer fills the final ordinary slot"), DistantMobile)) return false;
    TestEqual(TEXT("The actual ordinary population starts fully saturated"), Mode->GetOrdinaryEnemyPopulationCount(), Limit);
    TestNull(TEXT("Saturated ordinary capacity blocks new local reinforcements before cleanup"),
        Mode->SpawnEnemy(ARogueEnemy::OathboundHopliteKind));

    // These controls use the same rooted kind but are still relevant to the
    // battlefield. Their identities, health and locations must be preserved.
    ARogueEnemy* NearbyIdol = Idols[0];
    ARogueEnemy* BoundaryIdol = Idols[1];
    ARogueEnemy* AttackingIdol = Idols[2];
    const FVector NearbyPosition(600, 0, 0), BoundaryPosition(3000, 0, 0);
    NearbyIdol->SetActorLocation(NearbyPosition);
    NearbyIdol->Health *= .5f;
    const float NearbyHealth = NearbyIdol->Health;
    BoundaryIdol->SetActorLocation(BoundaryPosition);
    AttackingIdol->TelegraphRemaining = 1.f;
    ARogueEnemy* ScheduledIdol = nullptr;
    ARogueEnemy* MajorIdol = nullptr;
    {
        TGuardValue<int32> Budget(Mode->ScheduledSpawnAllocation, 2);
        const FVector Position(6000, 400, 0);
        ScheduledIdol = Mode->SpawnEnemy(ARogueEnemy::MourningIdolKind, &Position);
    }
    {
        TGuardValue<int32> Budget(Mode->ScheduledSpawnAllocation, 1);
        const FVector Position(6000, -400, 0);
        MajorIdol = Mode->SpawnEnemy(ARogueEnemy::MourningIdolKind, &Position);
    }
    if (!TestNotNull(TEXT("Timed encounter can reserve the same rooted kind at the ordinary cap"), ScheduledIdol) ||
        !TestNotNull(TEXT("Major encounter can reserve the same rooted kind at the ordinary cap"), MajorIdol)) return false;

    // Run the real event streams while ordinary capacity is still full. Their
    // arrival cannot depend on retiring Idols or clearing an earlier event.
    Mode->TickEncounterDirector(0.f);
    TArray<TWeakObjectPtr<ARogueEnemy>> Champions;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        ARogueEnemy* Champion = Mode->GetPowerEncounterEnemy(Index);
        if (!TestNotNull(TEXT("Every due champion arrives before remote cleanup at the ordinary cap"), Champion)) return false;
        Champions.Add(Champion);
    }
    const int32 TimedBefore = Mode->GetScheduledEncounterPopulationCount(false);
    const int32 MajorBefore = Mode->GetScheduledEncounterPopulationCount(true);
    TestTrue(TEXT("Both scheduled processions coexist with the saturated ordinary population"),
        TimedBefore >= 1 + 2 * RogueCausewaySchedule::ProcessionMembers);
    TestEqual(TEXT("Independent schedules do not consume ordinary allocation"), Mode->GetOrdinaryEnemyPopulationCount(), Limit);

    const int32 KillsBefore = Mode->Kills, LootBefore = Mode->RunLoot.Num();
    const int32 EquipmentBefore = Mode->Expedition->GetPendingRewardCount();
    const auto CountGearPickups = [&]()
    {
        int32 Count = 0;
        for (TActorIterator<ARoguePickup> It(World); It; ++It)
            if (!It->IsActorBeingDestroyed() && It->Kind == ERoguePickupKind::Equipment) ++Count;
        return Count;
    };
    const int32 GearPickupsBefore = CountGearPickups();
    const int64 ExperienceBefore = Mode->Experience + Mode->Expedition->GetOutstandingExperience();
    const int64 ObolsBefore = Mode->RunObols + (Mode->Obols ? Mode->Obols->GetOutstandingAmount() : 0);
    const int32 DefeatedChampionsBefore = Mode->PowerScrolls->GetDefeatedEncounterCount();
    // Time awards are unrelated to residency; account for the deliberate clock
    // jump so any currency created below would have come from the wrong path.
    Mode->TimeObolsDropped = FMath::FloorToInt((Mode->RunTime + 1.f) / 30.f);
    Mode->CleanupCountdown = 0.f;
    // A regular mode tick includes distant-actor cleanup and the actual ambient
    // director. Reserved champion/procession admissions cannot repair its budget.
    Mode->Tick(1.f);
    bool RemoteRetired = true, RemoteRemoved = true;
    for (int32 Index = 3; Index < Idols.Num(); ++Index)
    {
        RemoteRetired &= !IsValid(Idols[Index]) || Idols[Index]->IsActorBeingDestroyed();
        RemoteRemoved &= !Mode->Enemies.Contains(Idols[Index]);
    }
    TestTrue(TEXT("Remote idle ordinary Idols retire rather than teleporting toward the hero"), RemoteRetired);
    TestTrue(TEXT("Retirement immediately releases entries in the total actor registry"), RemoteRemoved);
    TestTrue(TEXT("Nearby wounded Idol stays alive at the same location and health"),
        IsValid(NearbyIdol) && !NearbyIdol->IsActorBeingDestroyed() &&
        NearbyIdol->GetActorLocation().Equals(NearbyPosition) && NearbyIdol->Health == NearbyHealth);
    TestTrue(TEXT("The exact residency-distance boundary is retained"),
        IsValid(BoundaryIdol) && !BoundaryIdol->IsActorBeingDestroyed() &&
        BoundaryIdol->GetActorLocation().Equals(BoundaryPosition));
    TestTrue(TEXT("A committed attack is allowed to finish before residency retirement"),
        IsValid(AttackingIdol) && !AttackingIdol->IsActorBeingDestroyed());
    TestTrue(TEXT("A distant mobile pursuer remains available to ordinary pursuit"),
        IsValid(DistantMobile) && !DistantMobile->IsActorBeingDestroyed() &&
        DistantMobile->GetActorLocation().Equals(MobilePosition));
    TestTrue(TEXT("Timed and major reservations retain even the same distant rooted kind"),
        IsValid(ScheduledIdol) && !ScheduledIdol->IsActorBeingDestroyed() &&
        IsValid(MajorIdol) && !MajorIdol->IsActorBeingDestroyed());
    TestEqual(TEXT("Retirement cannot consume or duplicate timed encounters"),
        Mode->GetScheduledEncounterPopulationCount(false), TimedBefore);
    TestEqual(TEXT("Retirement cannot consume or duplicate major encounters"),
        Mode->GetScheduledEncounterPopulationCount(true), MajorBefore);
    for (int32 Index = 0; Index < Champions.Num(); ++Index)
        TestTrue(TEXT("Previously delivered champions retain their identities and unpaid rewards"),
            Champions[Index].IsValid() && !Champions[Index]->bDead &&
            Mode->GetPowerEncounterEnemy(Index) == Champions[Index].Get());

    const int32 OrdinaryBefore = Mode->GetOrdinaryEnemyPopulationCount();
    ARogueEnemy* Reinforcement = Mode->SpawnEnemy(ARogueEnemy::OathboundHopliteKind);
    AddInfo(FString::Printf(TEXT("Distant rooted idols=%d, ordinary allocation=%d/%d, mobile reinforcement admitted=%d"),
        Idols.Num(), OrdinaryBefore, Mode->GetEnemyPopulationLimit(), Reinforcement ? 1 : 0));
    TestNotNull(TEXT("Entirely remote rooted enemies must leave a way for new local mobile pressure"), Reinforcement);
    TestTrue(TEXT("Both ordinary and total budgets have space after actual retirement"),
        OrdinaryBefore < Mode->GetEnemyPopulationLimit() && Mode->Enemies.Num() < Mode->GetTotalEnemyPopulationLimit());

    AttackingIdol->TelegraphRemaining = 0.f;
    Mode->CullDistantActors();
    TestTrue(TEXT("A formerly committed remote Idol retires after its attack finishes"),
        !IsValid(AttackingIdol) || AttackingIdol->IsActorBeingDestroyed());
    const int32 StablePopulation = Mode->Enemies.Num();
    Mode->CullDistantActors();
    TestEqual(TEXT("Repeated cleanup cannot remove retained actors or create replacements"), Mode->Enemies.Num(), StablePopulation);
    TestEqual(TEXT("Residency retirement never records kills"), Mode->Kills, KillsBefore);
    TestEqual(TEXT("Residency retirement never awards experience"),
        Mode->Experience + Mode->Expedition->GetOutstandingExperience(), ExperienceBefore);
    TestEqual(TEXT("Residency retirement never awards coins"),
        int64(Mode->RunObols) + (Mode->Obols ? Mode->Obols->GetOutstandingAmount() : 0), ObolsBefore);
    TestEqual(TEXT("Residency retirement never awards collected gear"), Mode->RunLoot.Num(), LootBefore);
    TestEqual(TEXT("Residency retirement never creates gear rewards"), Mode->Expedition->GetPendingRewardCount(), EquipmentBefore);
    TestEqual(TEXT("Residency retirement never drops equipment actors"), CountGearPickups(), GearPickupsBefore);
    TestEqual(TEXT("Residency retirement never pays a champion reward"),
        Mode->PowerScrolls->GetDefeatedEncounterCount(), DefeatedChampionsBefore);
    RogueCausewayCorpses::FReceipt Corpse;
    TestFalse(TEXT("Retired Idols cannot be claimed as defeated bodies for resurrection"),
        RogueCausewayCorpses::ClaimNearest(Mode, Hero->GetActorLocation(), 50000.f, Corpse));

    Mode->RunTime = 1620.f;
    Mode->TickEncounterDirector(0.f);
    TestTrue(TEXT("The next independent late elite arrives while all retained encounters remain alive"), Mode->CausewayExtraDelivered[1]);
    TestEqual(TEXT("The later elite adds exactly its own reserved actor"), Mode->GetScheduledEncounterPopulationCount(true), MajorBefore + 1);
    return true;
}
#endif
