#if WITH_DEV_AUTOMATION_TESTS

#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RoguePowerEvolution.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueEvolutionBalanceTests
{
constexpr float Step = .05f;
constexpr int32 Frames = 200;
constexpr float Duration = Step * Frames;
constexpr float DummyLife = 100000.f;
constexpr int32 Seed = 711629;

struct FBuild
{
    FName Character;
    ERogueWeapon Weapon;
    FName WeaponUpgrade;
    const TCHAR* Label;
    TArray<FName> Powers;
};

struct FMeasurement
{
    double Weapon = 0., Power = 0., Summon = 0., Effect = 0., HealthLost = 0.;
    int32 Attacks = 0, PeakProjectiles = 0, PeakAllies = 0, AcquiredPowers = 0;
    bool bProfileTransient = false;
    ERogueWeapon WeaponKind = ERogueWeapon::Spear;
    float WeaponMultiplier = 0.f, AttackInterval = 0.f;
    TMap<FName, double> Sources;
    double Total() const { return Weapon + Power + Summon + Effect; }
};

// Deliberately a stationary-target integration probe, not a run simulation: no
// encounter director, scroll acquisition, player decisions, incoming damage or
// progression writes. Diagnostic rank grants below never exercise the UI pool.
// Enemy HP, statuses, weapon releases, projectile collision, power timers,
// summon navigation/attacks and source attribution are the actual game paths.
struct FWorld
{
    UWorld* World = nullptr;
    ARogueGameMode* Mode = nullptr;
    ARogueHero* Hero = nullptr;
    TArray<ARogueEnemy*> Targets;
    TArray<FVector> Positions;

    FWorld()
    {
        const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World);
        auto* Instance = NewObject<UGameInstance>(GEngine);
        Context.OwningGameInstance = Instance;
        World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode = ARogueGameMode::StaticClass();
        World->SetGameMode(FURL());
        Mode = World->GetAuthGameMode<ARogueGameMode>();
        Hero = World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        Mode->Hero = Hero;
        Mode->Progression = URogueProgression::CreateTransientProfile(Instance);
        // An empty, clear test floor isolates combat from random streamed terrain.
        for (TActorIterator<ARogueArena> It(World); It; ++It) It->Destroy();
        Mode->bArtPreview = true; // Prevent StartRun from starting terrain/scroll presentation.
        Mode->StartRun();
        Mode->LootChance = Mode->EliteLootChance = Mode->HeartDropChance = Mode->MagnetDropChance = 0.f;
        FRogueEnemySpec& Dummy = Mode->EnemyArchetypes[0];
        Dummy.BaseHealth = DummyLife;
        Dummy.MoveSpeed = Dummy.ContactDamage = Dummy.PhysicalResistance = 0.f;
        Dummy.TypeResistances = FRogueDamageTypeValues();
        Dummy.Radius = 23.f;
    }

    ~FWorld()
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }

    bool Grant(FName Id, int32 Rank)
    {
        const int32 Index = URogueDivinity::FindPower(Id);
        if (!Mode->BoonRanks.IsValidIndex(Index)) return false;
        Mode->BoonRanks[Index] = Rank;
        return true;
    }

    bool Prepare(const FBuild& Build, bool bPowers, bool bEvolutions)
    {
        Mode->Phase = ERoguePhase::Preparation;
        Mode->Divinity->Reset();
        Mode->Summons->Reset();
        // Summon Reset deactivates its pool; reuse restarts at the same slot order.
        for (TActorIterator<ARogueProjectile> It(World); It; ++It)
            if (!It->IsActorBeingDestroyed()) It->Destroy();
        for (ARogueEnemy* Enemy : Mode->Enemies)
            if (IsValid(Enemy)) Enemy->Destroy();
        Mode->Enemies.Reset(); Targets.Reset(); Positions.Reset();
        if (!Mode->Progression->SelectCharacter(Build.Character)) return false;
        Mode->BoonRanks.Init(0, URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common, Mode->BoonRanks.Num());
        Mode->Level = 20;
        Mode->RunTime = 0.f;
        Mode->Kills = 0;
        Mode->Boss = nullptr;
        Mode->bVictoryPending = false;
        Mode->RunSeed = Seed;
        Mode->RunRandom.Initialize(Seed);
        if (!Grant(Build.WeaponUpgrade, 2)) return false;
        if (bPowers)
        {
            for (FName Parent : Build.Powers)
                if (!Grant(Parent, 3)) return false;
            if (bEvolutions)
                for (const auto& Definition : RoguePowerEvolution::GetDefinitions())
                    if (Build.Powers.Contains(Definition.ParentId) && !Grant(Definition.Id, 1)) return false;
        }
        Hero->SetActorLocation(FVector::ZeroVector);
        Hero->ResetForRun();
        Hero->SetManualAim(true, FVector(500.f, 0.f, 0.f));
        Mode->Phase = ERoguePhase::Playing;
        Mode->RunReport->BeginRun(Mode);
        // Identical seeded 4x4 target field, including a narrow weapon lane and
        // side targets for cleaves, chains, cones and radial effects.
        FRandomStream Layout(Seed);
        for (int32 X = 0; X < 4; ++X)
            for (int32 Y = 0; Y < 4; ++Y)
            {
                const FVector Position(95.f + X * 82.f + Layout.FRandRange(-3.f, 3.f),
                    (Y - 1.5f) * 60.f + Layout.FRandRange(-3.f, 3.f), 0.f);
                auto* Enemy = World->SpawnActor<ARogueEnemy>(Position, FRotator::ZeroRotator);
                Enemy->Initialize(0, 1.f);
                Enemy->Health = Enemy->MaxHealth = DummyLife;
                Enemy->SetActorTickEnabled(false); // Only the fixed step below advances the probe.
                Targets.Add(Enemy); Positions.Add(Position); Mode->Enemies.Add(Enemy);
            }
        return true;
    }

    FMeasurement Run()
    {
        FMeasurement Result;
        Result.bProfileTransient = !Mode->Progression->IsPersistentProfile();
        Result.WeaponKind = Hero->GetActiveWeapon();
        Result.WeaponMultiplier = Hero->Stats.BasicAttackDamageMultiplier;
        Result.AttackInterval = Hero->Stats.AttackInterval;
        Result.AcquiredPowers = Mode->Divinity->GetAcquiredPowerCount();
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Mode->RunTime = (Frame + 1) * Step;
            // Fixed dummy positions intentionally exclude displacement utility
            // from DPS; statuses and real HP intake continue to tick normally.
            for (int32 I = 0; I < Targets.Num(); ++I) Targets[I]->SetActorLocation(Positions[I]);
            Hero->Tick(Step);
            Mode->Divinity->Tick(Step);
            Mode->Summons->TickComponent(Step, LEVELTICK_All, nullptr);
            for (ARogueSummon* Ally : Mode->Summons->GetPool())
                if (IsValid(Ally) && Ally->IsActive()) Ally->Tick(Step);
            Result.PeakAllies = FMath::Max(Result.PeakAllies, Mode->Summons->GetSnapshot().ActiveCount);
            // Snapshot before advancing: projectiles spawned by a hit begin
            // their movement on the next fixed step, never recursively here.
            TArray<ARogueProjectile*> Shots;
            for (TActorIterator<ARogueProjectile> It(World); It; ++It)
                if (!It->IsActorBeingDestroyed()) Shots.Add(*It);
            Result.PeakProjectiles = FMath::Max(Result.PeakProjectiles, Shots.Num());
            for (ARogueProjectile* Shot : Shots)
                if (IsValid(Shot) && !Shot->IsActorBeingDestroyed()) Shot->Tick(Step);
            for (ARogueEnemy* Enemy : Targets) Enemy->Tick(Step);
        }
        Result.Attacks = Hero->GetReleasedPrimaryAttackCount();
        for (ARogueEnemy* Enemy : Targets) Result.HealthLost += DummyLife - Enemy->Health;
        for (const auto& Row : Mode->RunReport->GetSummary().Damage)
        {
            Result.Sources.Add(Row.SourceId, Row.Damage);
            switch (Row.Category)
            {
            case ERogueDamageCategory::Weapon: Result.Weapon += Row.Damage; break;
            case ERogueDamageCategory::Power: Result.Power += Row.Damage; break;
            case ERogueDamageCategory::Summon: Result.Summon += Row.Damage; break;
            default: Result.Effect += Row.Damage; break;
            }
        }
        return Result;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEvolutionBalanceProbeTest, "ProjectRogue.Evolution.ActualDamagePairedBalanceProbe",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueEvolutionBalanceProbeTest::RunTest(const FString& Parameters)
{
    using namespace RogueEvolutionBalanceTests;
    FWorld Fixture;
    const TArray<FBuild> Builds = {
        { TEXT("FallenHoplite"), ERogueWeapon::Spear, TEXT("Spear.TemperedPoint"), TEXT("Spear ground powers"),
            { TEXT("Thunderbolt"), TEXT("StaticField"), TEXT("FaultLine"), TEXT("GraniteRing"), TEXT("EmberFan"), TEXT("StoneWard") } },
        { TEXT("Atalanta"), ERogueWeapon::Bow, TEXT("Bow.DrawStrength"), TEXT("Bow projectile powers"),
            { TEXT("Thunderbolt"), TEXT("StaticField"), TEXT("MoonScythe"), TEXT("WildHunt"), TEXT("DivineReprisal"), TEXT("FrozenSpikes") } },
        { TEXT("StyxWolf"), ERogueWeapon::Sword, TEXT("Sword.HonedEdge"), TEXT("Sword mixed powers and summons"),
            { TEXT("AsphodelLegion"), TEXT("AlphaPack"), TEXT("Thornlash"), TEXT("BirdSwarm"), TEXT("GraniteRing"), TEXT("FrostNova") } },
        { TEXT("Hecate"), ERogueWeapon::Staff, TEXT("Staff.RunicFocus"), TEXT("Staff summon powers"),
            { TEXT("AsphodelLegion"), TEXT("ShadesOfStyx"), TEXT("OssuaryArchers"), TEXT("GraveCaptain"), TEXT("AlphaPack"), TEXT("ProcessionOfStyx") } }
    };
    AddInfo(TEXT("BALANCE PROBE: 12 diagnostic scenarios, 10s at 0.05s per step, seed 711629, 16 stationary harmless zero-resistance targets. Starter equipment, rank-2 weapon damage upgrade, rank-3 common powers, run level 20. Evolutions are direct diagnostic grants. This is measured dummy damage, not a normal-run or player balance claim; healing, control, survival, kills and movement utility are outside this probe."));
    for (const FBuild& Build : Builds)
    {
        TArray<FMeasurement> Measurements;
        for (int32 Variant = 0; Variant < 3; ++Variant)
        {
            const TCHAR* VariantName = Variant == 0 ? TEXT("weapon-control") : Variant == 1 ? TEXT("baseline") : TEXT("evolved");
            const FString Label = FString::Printf(TEXT("%s / %s"), Build.Label, VariantName);
            if (!TestTrue(Label + TEXT(" fixture prepared"), Fixture.Prepare(Build, Variant > 0, Variant == 2))) return false;
            const FMeasurement M = Fixture.Run();
            Measurements.Add(M);
            TestTrue(Label + TEXT(" remains transient"), M.bProfileTransient);
            TestTrue(Label + TEXT(" uses expected weapon"), M.WeaponKind == Build.Weapon);
            TestEqual(Label + TEXT(" respects six-power ownership"), M.AcquiredPowers, Variant == 0 ? 0 : 6);
            TestTrue(Label + TEXT(" releases real basic attacks"), M.Attacks > 0 && M.Weapon > 0.);
            TestTrue(Label + TEXT(" reports finite real damage"), FMath::IsFinite(M.Total()) && M.Total() > 0.);
            TestTrue(Label + TEXT(" telemetry equals actual HP loss"), FMath::IsNearlyEqual(M.Total(), M.HealthLost, .1));
            TestTrue(Label + TEXT(" respects projectile budget"), M.PeakProjectiles <= 384);
            TestTrue(Label + TEXT(" stays in playing phase"), Fixture.Mode->Phase == ERoguePhase::Playing);
            if (Variant > 0)
                TestTrue(Label + TEXT(" owned powers/summons deal damage"), M.Power + M.Summon > 0.);
            AddInfo(FString::Printf(TEXT("BALANCE %s: HP=%.2f; DPS weapon=%.2f power=%.2f summon=%.2f effect=%.2f total=%.2f; attacks=%d peak shots=%d allies=%d"),
                *Label, M.HealthLost, M.Weapon / Duration, M.Power / Duration, M.Summon / Duration, M.Effect / Duration, M.Total() / Duration,
                M.Attacks, M.PeakProjectiles, M.PeakAllies));
            TArray<FName> Sources; M.Sources.GetKeys(Sources); Sources.Sort(FNameLexicalLess());
            FString SourceText;
            for (FName Source : Sources) SourceText += FString::Printf(TEXT("%s%s=%.2f"), SourceText.IsEmpty() ? TEXT("") : TEXT("; "), *Source.ToString(), M.Sources[Source] / Duration);
            AddInfo(FString::Printf(TEXT("BALANCE SOURCES %s DPS: %s"), *Label, *SourceText));
        }
        const FMeasurement& Before = Measurements[1];
        const FMeasurement& After = Measurements[2];
        TestEqual(FString(Build.Label) + TEXT(" pair preserves weapon damage multiplier"), Before.WeaponMultiplier, After.WeaponMultiplier);
        TestEqual(FString(Build.Label) + TEXT(" pair preserves weapon interval"), Before.AttackInterval, After.AttackInterval);
        TestEqual(FString(Build.Label) + TEXT(" pair preserves basic-attack count"), Before.Attacks, After.Attacks);
        AddInfo(FString::Printf(TEXT("BALANCE PAIR %s: total DPS %.2f -> %.2f (%+.1f%%); power+summon DPS %.2f -> %.2f; weapon share %.1f%% -> %.1f%%"),
            Build.Label, Before.Total() / Duration, After.Total() / Duration, (After.Total() / Before.Total() - 1.) * 100.,
            (Before.Power + Before.Summon) / Duration, (After.Power + After.Summon) / Duration,
            Before.Weapon / Before.Total() * 100., After.Weapon / After.Total() * 100.));
    }
    return true;
}

#endif
