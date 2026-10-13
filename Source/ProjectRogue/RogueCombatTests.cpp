#if WITH_DEV_AUTOMATION_TESTS

#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProjectile.h"
#include "RogueProgression.h"
#include "RogueDivinity.h"
#include "RogueSummonDirector.h"
#include "RogueSummon.h"
#include "RogueSpriteComponent.h"
#include "RogueAnimationProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueChainsAndSummonsTest, "ProjectRogue.Combat.ChainsArmiesAndClassKeystones", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSweepTest, "ProjectRogue.Combat.SweptProjectileCollision", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRunFlowTest, "ProjectRogue.Combat.RunChoicesRewardsAndReset", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWeaponsAndEnemiesTest, "ProjectRogue.Combat.WeaponsEnemyWarningsAndTalents", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueAnimationTest, "ProjectRogue.Combat.AnimationStatesAndAttackRelease", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCasterAndRelicsTest, "ProjectRogue.Combat.CasterBlinkHexAndRelicEffects", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueSweepTest::RunTest(const FString& Parameters)
{
    float Fraction = -1.f;
    TestTrue(TEXT("A projectile detects an enemy crossed entirely in one frame"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 0, 0), FVector(1000, 0, 0), FVector(500, 0, 0), 40.f, Fraction));
    TestTrue(TEXT("Impact occurs at the leading edge, before reaching the center"), FMath::IsNearlyEqual(Fraction, 0.46f));
    TestFalse(TEXT("A parallel path outside the radius misses"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 41, 0), FVector(1000, 41, 0), FVector(500, 0, 0), 40.f, Fraction));
    TestTrue(TEXT("A grazing hit on the exact circle edge is included"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 40, 0), FVector(1000, 40, 0), FVector(500, 0, 0), 40.f, Fraction));
    TestFalse(TEXT("An enemy behind the shot does not count"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 0, 0), FVector(100, 0, 0), FVector(-100, 0, 0), 40.f, Fraction));
    TestFalse(TEXT("An enemy beyond this frame's endpoint does not count"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 0, 0), FVector(100, 0, 0), FVector(150, 0, 0), 40.f, Fraction));
    TestTrue(TEXT("Spawned inside an enemy resolves immediately, including a stationary shot"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 0, 0), FVector(0, 0, 0), FVector(10, 0, 0), 40.f, Fraction));
    TestEqual(TEXT("Overlap impact fraction is zero"), Fraction, 0.f);
    TestFalse(TEXT("A stationary nonoverlapping shot misses without dividing by zero"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 0, 0), FVector(0, 0, 0), FVector(100, 0, 0), 40.f, Fraction));
    TestTrue(TEXT("Ground gameplay ignores visual sprite elevation"),
        ARogueProjectile::SegmentHitsCircle(FVector(0, 0, 800), FVector(1000, 0, 800), FVector(500, 0, 0), 40.f, Fraction));
    return true;
}

bool FRogueRunFlowTest::RunTest(const FString& Parameters)
{
    if (!TestNotNull(TEXT("Engine for the combat world context"), GEngine)) return false;
    const UWorld::InitializationValues WorldSettings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false)
        .CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &WorldSettings);
    if (!TestNotNull(TEXT("Transient combat test world"), World)) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = Instance;
    World->SetGameInstance(Instance);
    ON_SCOPE_EXIT
    {
        // Actor destruction needs its context to remain registered through world cleanup.
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    ARogueGameMode* Mode = World->SpawnActor<ARogueGameMode>();
    ARogueHero* Hero = World->SpawnActor<ARogueHero>();
    if (!TestNotNull(TEXT("Game mode"), Mode) || !TestNotNull(TEXT("Hero"), Hero)) return false;
    // A real character profile is required for reward ownership. This factory never attaches a save slot.
    URogueProgression* Profile = URogueProgression::CreateTransientProfile(Instance);
    TestFalse(TEXT("Run fixture cannot touch a persistent player save"),Profile->IsPersistentProfile());
    Mode->Progression = Profile;
    Mode->Hero = Hero;
    Mode->StartRun();
    TestTrue(TEXT("Starting from preparation enters combat"), Mode->Phase == ERoguePhase::Playing);
    const FGuid FirstRun = Mode->RunId;
    TestTrue(TEXT("Each run has a reward identity"), FirstRun.IsValid());
    Mode->AddExperience(FMath::CeilToInt(Mode->ExperienceForNext/.75));
    TestTrue(TEXT("The level-up freezes gameplay for a choice"), Mode->Phase == ERoguePhase::ChoosingBoon);
    TestEqual(TEXT("A full choice contains three options"), Mode->BoonChoices.Num(), 3);
    TSet<int32> UniqueChoices;
    for (int32 Choice : Mode->BoonChoices)
    {
        UniqueChoices.Add(Choice);
        TestTrue(TEXT("Locked prerequisite powers are excluded"), Mode->Divinity->IsEligible(Choice));
    }
    TestEqual(TEXT("Choices are distinct"), UniqueChoices.Num(), Mode->BoonChoices.Num());
    Mode->ChooseBoon(-1);
    TestTrue(TEXT("Invalid selection leaves the choice intact"), Mode->Phase == ERoguePhase::ChoosingBoon);
    const int32 Selected = Mode->BoonChoices[0];
    Mode->ChooseBoon(0);
    TestEqual(TEXT("Exactly one rank is awarded"), Mode->BoonRanks[Selected], 1);
    TestTrue(TEXT("Valid choice resumes combat"), Mode->Phase == ERoguePhase::Playing);
    Mode->TogglePause();
    const float PausedTime = Mode->RunTime;
    Mode->Tick(1.f);
    TestEqual(TEXT("Paused time does not advance the encounter"), Mode->RunTime, PausedTime);
    Mode->TogglePause();

    // Exercise the fewer-than-three path and the fully upgraded overflow path.
    const TArray<FRogueBoonDefinition>& Boons = URogueProgression::GetBoons();
    for (int32 Index = 0; Index < Boons.Num(); ++Index) { Mode->BoonRanks[Index] = Boons[Index].MaxRank; Mode->BoonRarities[Index] = ERogueRarity::Legendary; }
    // This finite-pool fixture deliberately excludes the uncapped Lunar Volley
    // track by leaving its parent unowned; ordinary levels cannot acquire it.
    Mode->BoonRanks[URogueDivinity::FindPower(TEXT("MoonScythe"))] = 0;
    Mode->BoonRanks[0] = Boons[0].MaxRank - 1;
    Mode->AddExperience(FMath::CeilToInt(Mode->ExperienceForNext/.75));
    TestEqual(TEXT("One remaining eligible boon produces one card"), Mode->BoonChoices.Num(), 1);
    TestEqual(TEXT("Only the unfinished boon is offered"), Mode->BoonChoices[0], 0);
    Mode->ChooseBoon(0);
    Mode->AddExperience(FMath::CeilToInt(Mode->ExperienceForNext/.75));
    TestTrue(TEXT("Fully upgraded leveling does not soft-lock the run"), Mode->Phase == ERoguePhase::Playing);
    TestEqual(TEXT("Maxed upgrades leave no stale choices"), Mode->BoonChoices.Num(), 0);

    Mode->RunObols = 12;
    Mode->RunTime = 65.f;
    Mode->EndRun(false);
    TestTrue(TEXT("Defeat has a terminal phase"), Mode->Phase == ERoguePhase::Defeat);
    TestEqual(TEXT("Only collected currency is awarded; elapsed time is not an automatic payout"), Profile->Obols, 12);
    TestEqual(TEXT("Permanent participation XP credits the starting character"),Profile->GetCharacterExperience(),int64(6));
    Mode->EndRun(false);
    TestEqual(TEXT("A repeated end event cannot duplicate rewards"), Profile->Obols, 12);
    Mode->ReturnToPreparation();
    TestTrue(TEXT("Returning to preparation clears temporary boon ranks"),
        !Mode->BoonRanks.ContainsByPredicate([](int32 Rank) { return Rank != 0; }));
    Mode->StartRun();
    TestTrue(TEXT("Restart gets a different reward identity"), Mode->RunId.IsValid() && Mode->RunId != FirstRun);
    TestEqual(TEXT("Restart resets run time"), Mode->RunTime, 0.f);
    TestEqual(TEXT("Restart resets experience"), Mode->Experience, int64(0));
    TestEqual(TEXT("Restart resets level"), Mode->Level, 1);
    TestEqual(TEXT("Restart resets run currency"), Mode->RunObols, 0);
    TestEqual(TEXT("Restart restores hero health"), Hero->Health, Hero->Stats.MaxHealth);
    TestEqual(TEXT("Restart restores dodge energy"), Hero->Stamina, Hero->Stats.MaxStamina);
    TestEqual(TEXT("Restart preserves permanent currency"), Profile->Obols, 12);
    TestEqual(TEXT("Restart preserves permanent character XP"),Profile->GetCharacterExperience(),int64(6));
    return true;
}

bool FRogueWeaponsAndEnemiesTest::RunTest(const FString& Parameters)
{
    if (!TestNotNull(TEXT("Engine for the weapon world context"), GEngine)) return false;
    const UWorld::InitializationValues WorldSettings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false)
        .CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &WorldSettings);
    if (!TestNotNull(TEXT("Transient weapon test world"), World)) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = Instance;
    World->SetGameInstance(Instance);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    ARogueGameMode* Mode = World->SpawnActor<ARogueGameMode>();
    ARogueHero* Hero = World->SpawnActor<ARogueHero>();
    if (!Mode || !Hero) return false;
    Mode->Hero = Hero;
    Mode->Phase = ERoguePhase::Playing;
    Mode->bInSanctuary = false;
    Mode->LootChance = 0.f;
    Hero->Mode = Mode;
    Hero->Stats = FRogueStats();
    const auto MakeEnemy = [&](int32 Kind, FVector Position)
    {
        ARogueEnemy* Enemy = World->SpawnActor<ARogueEnemy>(Position, FRotator::ZeroRotator);
        Enemy->Mode = Mode;
        Enemy->Initialize(Kind, 1.f);
        Enemy->MaxHealth = Enemy->Health = 500.f;
        Mode->Enemies.Add(Enemy);
        return Enemy;
    };
    TestTrue(TEXT("Nearby combat space is in view"), Hero->IsPointInCombatView(FVector(150.f, 0.f, 0.f)));
    TestFalse(TEXT("Enemies above the closer camera cannot be targeted offscreen"), Hero->IsPointInCombatView(FVector(0.f, -900.f, 0.f)));
    TestFalse(TEXT("Enemies beyond the horizontal edge cannot be targeted offscreen"), Hero->IsPointInCombatView(FVector(900.f, 0.f, 0.f)));
    Hero->Camera->OrthoWidth = 2000.f;
    TestTrue(TEXT("Targeting adapts when the player zooms out"), Hero->IsPointInCombatView(FVector(800.f, 0.f, 0.f)));
    Hero->Camera->OrthoWidth = 1030.f;

    const FRogueStats Spear = ARogueHero::ApplyWeaponProfile(Hero->Stats, ERogueWeapon::Spear);
    const FRogueStats Bow = ARogueHero::ApplyWeaponProfile(Hero->Stats, ERogueWeapon::Bow);
    const FRogueStats Staff = ARogueHero::ApplyWeaponProfile(Hero->Stats, ERogueWeapon::Staff);
    TestTrue(TEXT("Bow trades impact for faster attacks and more critical hits"), Bow.Damage < Spear.Damage && Bow.AttackInterval < Spear.AttackInterval && Bow.CritChance > Spear.CritChance);
    TestTrue(TEXT("Staff trades attack frequency for a stronger physical impact"), Staff.Damage > Spear.Damage && Staff.AttackInterval > Spear.AttackInterval);

    ARogueEnemy* Direct = MakeEnemy(0, FVector(100.f, 0.f, 0.f));
    ARogueEnemy* Nearby = MakeEnemy(0, FVector(100.f, 85.f, 0.f));
    ARogueEnemy* Outside = MakeEnemy(0, FVector(100.f, 200.f, 0.f));
    ARogueProjectile* Stone = World->SpawnActor<ARogueProjectile>();
    Stone->Mode = Mode;
    Stone->InitializeWeapon(FVector::ForwardVector, 100.f, 0, ERogueWeapon::Staff, 1.f, 700.f);
    Stone->Tick(0.2f);
    TestEqual(TEXT("Staff direct hit receives full damage"), Direct->Health, 400.f);
    TestEqual(TEXT("Staff deals secondary damage around the impact"), Nearby->Health, 445.f);
    TestEqual(TEXT("Staff leaves targets outside its splash untouched"), Outside->Health, 500.f);
    ARogueProjectile* WideStone = World->SpawnActor<ARogueProjectile>();
    WideStone->Mode = Mode;
    WideStone->InitializeWeapon(FVector::ForwardVector, 100.f, 0, ERogueWeapon::Staff, 2.f, 700.f);
    WideStone->Tick(0.2f);
    TestEqual(TEXT("Area bonuses extend the staff's actual splash damage"), Outside->Health, 445.f);

    ARogueProjectile* DistantArrow = World->SpawnActor<ARogueProjectile>(FVector(10000.f, 0.f, 0.f), FRotator::ZeroRotator);
    DistantArrow->Mode = Mode;
    DistantArrow->InitializeWeapon(FVector::ForwardVector, 50.f, 0, ERogueWeapon::Bow, 1.f, 700.f);
    DistantArrow->Tick(0.01f);
    TestFalse(TEXT("Projectile lifetime is independent of distance from the old map origin"), DistantArrow->IsActorBeingDestroyed());
    DistantArrow->Destroy();

    Mode->Enemies.Reset();
    Direct = MakeEnemy(0, FVector(100.f, 0.f, 0.f));
    Nearby = MakeEnemy(0, FVector(240.f, 0.f, 0.f));
    Outside = MakeEnemy(0, FVector(350.f, 0.f, 0.f));
    ARogueProjectile* Arrow = World->SpawnActor<ARogueProjectile>();
    Arrow->Mode = Mode;
    Arrow->InitializeWeapon(FVector::ForwardVector, 50.f, 1, ERogueWeapon::Bow, 1.f, 700.f);
    Arrow->Tick(0.4f);
    TestEqual(TEXT("Piercing arrow hits the first enemy in travel order"), Direct->Health, 450.f);
    TestEqual(TEXT("One pierce allows one additional target"), Nearby->Health, 450.f);
    TestEqual(TEXT("Pierce budget prevents a third hit in the same frame"), Outside->Health, 500.f);

    Mode->Enemies.Reset();
    ARogueEnemy* Archer = MakeEnemy(7, FVector(1500.f, 0.f, 0.f));
    Archer->AttackCountdown = 0.f;
    Archer->Tick(0.01f);
    TestEqual(TEXT("An offscreen archer cannot begin an unseen attack"), Archer->TelegraphRemaining, 0.f);
    Archer->SetActorLocation(FVector(0.f, -180.f, 0.f));
    Archer->Tick(0.01f);
    TestTrue(TEXT("A visible archer warns before firing"), Archer->TelegraphRemaining > 0.f);
    const FVector LockedAim = Archer->TelegraphTarget;
    Archer->ApplyWorldOffset(FVector(10000.f, 0.f, 0.f), true);
    TestTrue(TEXT("Origin rebasing preserves the locked telegraph target"), Archer->TelegraphTarget.Equals(LockedAim + FVector(10000.f, 0.f, 0.f)));
    Archer->ApplyWorldOffset(FVector(-10000.f, 0.f, 0.f), true);
    Archer->Tick(0.9f);
    int32 HostileShots = 0;
    for (TActorIterator<ARogueProjectile> It(World); It; ++It) if (It->bHostile && !It->IsActorBeingDestroyed()) ++HostileShots;
    TestEqual(TEXT("Archer releases a three-arrow volley only after the warning"), HostileShots, 3);

    // Actor-only fixtures must also advance the shared telegraph reservation clock.
    Mode->RunTime += 2.f;
    Mode->Enemies.Reset();
    ARogueEnemy* Gorgon = MakeEnemy(8, FVector(0.f, -200.f, 0.f));
    Gorgon->AttackCountdown = 0.f;
    Hero->Health = Hero->Stats.MaxHealth;
    Hero->InvulnerabilityRemaining = 0.f;
    Gorgon->Tick(0.01f);
    TestEqual(TEXT("Gorgon telegraph deals no immediate damage"), Hero->Health, Hero->Stats.MaxHealth);
    TestTrue(TEXT("Gorgon warns before its cone attack"), Gorgon->TelegraphRemaining > 0.f);
    Gorgon->Tick(1.1f);
    TestTrue(TEXT("Remaining inside the warned cone causes damage and a temporary slow"), Hero->Health < Hero->Stats.MaxHealth && Hero->SlowRemaining > 0.f);
    TestFalse(TEXT("Standing behind the gorgon is outside its cone"), ARogueEnemy::PointInCone(FVector::ZeroVector, FVector::ForwardVector, FVector(-50, 0, 0), 325.f, 32.f));
    TestFalse(TEXT("Standing beyond the cone edge is safe"), ARogueEnemy::PointInCone(FVector::ZeroVector, FVector::ForwardVector, FVector(100, 120, 0), 325.f, 32.f));
    TestTrue(TEXT("Minotaur and Oracle count as elites"), ARogueEnemy::IsEliteKind(10) && ARogueEnemy::IsEliteKind(11));
    TestFalse(TEXT("New regular enemies do not get elite reward classification"), ARogueEnemy::IsEliteKind(6) || ARogueEnemy::IsEliteKind(7) || ARogueEnemy::IsEliteKind(8) || ARogueEnemy::IsEliteKind(9));

    Mode->Enemies.Reset();
    ARogueEnemy* Wounded = MakeEnemy(0, FVector(200.f, 0.f, 0.f));
    Hero->Stats.ExecuteDamageMultiplier = 1.3f;
    Wounded->Health = 100.f;
    Wounded->TakeHit(10.f);
    TestEqual(TEXT("Execute talent amplifies damage below the health threshold"), Wounded->Health, 87.f);
    Hero->Stats.KillHeal = 2.f;
    Hero->Health = 50.f;
    Wounded->TakeHit(1000.f);
    TestEqual(TEXT("Kill healing is applied once when an enemy dies"), Hero->Health, 50.5f);
    Wounded->TakeHit(1000.f);
    TestEqual(TEXT("Repeated hits on a defeated enemy cannot grant extra healing"), Hero->Health, 50.5f);
    Hero->Stats.DodgeHeal = 6.f;
    Hero->Stats.DodgeCostMultiplier = 0.8f;
    Hero->Stamina = 100.f;
    Hero->DodgeCharges = Hero->GetMaxDodgeCharges(); Hero->DodgeRechargeProgress = Hero->DodgeRemaining = 0.f;
    Hero->TryDodge();
    TestTrue(TEXT("Successful dodge applies its healing talent"), FMath::IsNearlyEqual(Hero->Health, 51.f, .001f));
    TestTrue(TEXT("Dodge efficiency reduces charge recovery while display derives from charges"), FMath::IsNearlyEqual(Hero->GetDodgeRechargeDuration(), 5.f) && FMath::IsNearlyZero(Hero->Stamina));
    return true;
}

bool FRogueAnimationTest::RunTest(const FString& Parameters)
{
    for (const FName Id : { FName(TEXT("HopliteSpear")), FName(TEXT("HopliteBow")), FName(TEXT("HopliteStaff")),
        FName(TEXT("Shade")), FName(TEXT("Shield")), FName(TEXT("Spirit")), FName(TEXT("Beast")), FName(TEXT("Elite")),
        FName(TEXT("Boss")), FName(TEXT("Harpy")), FName(TEXT("Archer")), FName(TEXT("Gorgon")), FName(TEXT("Hound")),
        FName(TEXT("Minotaur")), FName(TEXT("Oracle")), FName(TEXT("HecateSpear")), FName(TEXT("HecateBow")), FName(TEXT("HecateStaff")), FName(TEXT("AtalantaBow")), FName(TEXT("SkeletonWarrior")), FName(TEXT("SkeletonArcher")), FName(TEXT("Ghost")), FName(TEXT("GraveCaptain")) })
    {
        URogueAnimationProfile* Profile = URogueAnimationProfile::Resolve(Id);
        if (!TestNotNull(*FString::Printf(TEXT("Animation profile %s exists"), *Id.ToString()), Profile)) return false;
        TestTrue(TEXT("Every character has valid distinct idle, move, attack, hit and death clips within its atlas"), Profile->IsValidProfile());
        const FRogueAnimationClip* Move = Profile->FindClip(ERogueAnimationState::Move);
        TestTrue(TEXT("Movement advances actual atlas frames"), Move->FrameAt(0.f) != Move->FrameAt(Move->Duration() * .3f));
        TestEqual(TEXT("Movement loops without crossing into the attack row"), Move->FrameAt(Move->Duration()), Move->FirstFrame);
        const FRogueAnimationClip* Death = Profile->FindClip(ERogueAnimationState::Death);
        TestEqual(TEXT("Death holds its last pose instead of looping alive"), Death->FrameAt(10.f), Death->FirstFrame + Death->FrameCount - 1);
    }

    if (!GEngine) return false;
    const UWorld::InitializationValues Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!World) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = Instance;
    World->SetGameInstance(Instance);
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    ARogueGameMode* Mode = World->SpawnActor<ARogueGameMode>();
    ARogueHero* Hero = World->SpawnActor<ARogueHero>();
    ARogueEnemy* Enemy = World->SpawnActor<ARogueEnemy>(FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator);
    if (!Mode || !Hero || !Enemy) return false;
    Hero->Mode = Mode; Mode->Hero = Hero; Enemy->Mode = Mode;
    Mode->Phase = ERoguePhase::Playing; Mode->bInSanctuary = false;
    Mode->LootChance = 0.f;
    Mode->Progression = NewObject<URogueProgression>(Instance);
    Mode->Progression->Equipped.Init(FGuid(), URogueProgression::GetEquipmentSlotCount());
    Enemy->Initialize(0, 1.f); Enemy->Health = Enemy->MaxHealth = 1000.f;
    Mode->Enemies.Add(Enemy);
    auto ShotCount = [World]()
    {
        int32 Count = 0;
        for (TActorIterator<ARogueProjectile> It(World); It; ++It) if (!It->IsActorBeingDestroyed()) ++Count;
        return Count;
    };
    for (ERogueWeapon Weapon : { ERogueWeapon::Spear, ERogueWeapon::Bow, ERogueWeapon::Staff })
    {
        FRogueItem Item; Item.Id = FGuid::NewGuid(); Item.Slot = ERogueSlot::Weapon; Item.WeaponType = Weapon;
        Mode->Progression->Inventory = { Item }; Mode->Progression->Equipped[0] = Item.Id;
        Hero->ResetForRun();
        Hero->SetActorLocation(FVector::ZeroVector);
        Hero->SetMoveInput(FVector2D(0.f, 1.f));
        Hero->BeginWeaponAttack();
        const int32 Before = ShotCount();
        const int32 StrikesBefore = Hero->GetReleasedMeleeStrikeCount();
        TestTrue(TEXT("Weapon attack begins with a visible anticipation pose"), Hero->Sprite->GetAnimationState() == ERogueAnimationState::Attack);
        TestTrue(TEXT("Every weapon has a positive pre-release windup"), Hero->AttackWindupRemaining > 0.f);
        const float HalfWindup = Hero->AttackWindupRemaining * .5f;
        Hero->Tick(HalfWindup);
        TestEqual(TEXT("A projectile cannot appear before the weapon release frame"), ShotCount(), Before);
        TestTrue(TEXT("Attack animation does not lock movement"), Hero->GetActorLocation().Y > 0.f);
        const float Pending = Hero->AttackWindupRemaining;
        Mode->Phase = ERoguePhase::Interacting;
        Hero->Tick(1.f);
        TestEqual(TEXT("Interaction choices freeze pending combat releases"), Hero->AttackWindupRemaining, Pending);
        Mode->Phase = ERoguePhase::Playing;
        Hero->Tick(Pending + .001f);
        TestEqual(TEXT("Crossing release creates the correct weapon's attack"), ShotCount(), Before + (Weapon == ERogueWeapon::Spear ? 0 : 1));
        if (Weapon == ERogueWeapon::Spear)
            TestEqual(TEXT("The spear release performs a melee strike instead of throwing the weapon"), Hero->GetReleasedMeleeStrikeCount(),StrikesBefore+1);
        Hero->BeginWeaponAttack();
        Hero->TryDodge();
        TestFalse(TEXT("Dodge immediately cancels an unreleased attack"), Hero->bAttackPending);
        TestTrue(TEXT("Dodge uses its own authored frames"), Hero->Sprite->GetAnimationState() == ERogueAnimationState::Dodge);
        Hero->Sprite->AdvanceAnimation(.1f);
        const auto* DodgeClip = Hero->Sprite->GetAnimationProfile()->FindClip(ERogueAnimationState::Dodge);
        if (TestNotNull(TEXT("The selected character has an authored dodge clip"), DodgeClip))
            TestTrue(TEXT("A dodge progresses through its own poses"),
                Hero->Sprite->GetFrameIndex() >= DodgeClip->FirstFrame + DodgeClip->FrameCount / 2 &&
                Hero->Sprite->GetFrameIndex() < DodgeClip->FirstFrame + DodgeClip->FrameCount);
    }
    Enemy->TakeHit(2000.f);
    TestTrue(TEXT("Lethal hit removes combat eligibility immediately"), Enemy->bDead);
    TestFalse(TEXT("Death remains visible long enough to play its authored collapse"), Enemy->IsActorBeingDestroyed());
    TestTrue(TEXT("Lethal damage selects the death sequence"), Enemy->Sprite->GetAnimationState() == ERogueAnimationState::Death);
    Enemy->Tick(2.f);
    TestTrue(TEXT("Finished corpses are removed to bound actor counts"), Enemy->IsActorBeingDestroyed());
    Hero->ResetForRun();
    TestTrue(TEXT("A run reset clears all one-shot animation state"), Hero->Sprite->GetAnimationState() == ERogueAnimationState::Idle);
    return true;
}

bool FRogueCasterAndRelicsTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const UWorld::InitializationValues Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!World) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
    Context.OwningGameInstance = Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    ARogueGameMode* Mode = World->SpawnActor<ARogueGameMode>();
    ARogueHero* Hero = World->SpawnActor<ARogueHero>();
    Hero->Mode = Mode; Mode->Hero = Hero;
    Mode->Progression = NewObject<URogueProgression>(Instance);
    Mode->Phase = ERoguePhase::Preparation;
    TestTrue(TEXT("Hecate can be selected on an isolated transient profile"), Mode->Progression->SelectCharacter(TEXT("Hecate")));
    Hero->ResetForRun();
    TestTrue(TEXT("Hecate uses a magical primary and blink identity"), Hero->IsMagicalPrimary() && Hero->bBlinkDodge);
    const auto* EquippedProfile=Hero->Sprite->GetAnimationProfile();
    TestTrue(TEXT("Equipped staff selects Hecate's approved animation sheet"), EquippedProfile&&
        EquippedProfile->Texture.ToString()==TEXT("/Game/Art/Characters20261012/T_Hecate.T_Hecate"));
    Mode->Phase = ERoguePhase::Playing; Mode->bInSanctuary = false;
    Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num()); Mode->LootChance = 0.f;
    Hero->SetActorLocation(FVector::ZeroVector); Hero->SetMoveInput(FVector2D(1,0));
    Hero->TryDodge();
    TestTrue(TEXT("Blink relocates immediately to its 300-unit landing"), Hero->GetActorLocation().Equals(FVector(300,0,0),.1f));
    TestTrue(TEXT("Blink consumes the single charge and updates the derived display"), Hero->GetDodgeCharges()==0 && FMath::IsNearlyZero(Hero->Stamina));
    TestTrue(TEXT("Blink shares dodge invulnerability"), Hero->IsInvulnerable());
    Hero->SetMoveInput(FVector2D::ZeroVector); Hero->Tick(.05f);
    TestTrue(TEXT("Blink does not apply an additional roll displacement after arrival"), Hero->GetActorLocation().Equals(FVector(300,0,0),.1f));
    const float AfterStamina = Hero->Stamina; Hero->TryDodge();
    TestEqual(TEXT("A blink already in progress cannot consume another charge"), Hero->Stamina,AfterStamina);
    Hero->ResetForRun(); Hero->SetActorLocation(FVector::ZeroVector);
    auto EnemyAt = [&](FVector Location)
    {
        ARogueEnemy* E = World->SpawnActor<ARogueEnemy>(Location,FRotator::ZeroRotator);
        E->Mode=Mode; E->Initialize(0,1.f); E->Health=E->MaxHealth=1000.f; E->MoveSpeed=0.f;
        E->TypeResistances=FRogueDamageTypeValues(); // Isolate weapon/debuff math from the Shade archetype affinity.
        Mode->Enemies.Add(E); return E;
    };
    auto Shot = [&](FName Effect, bool Magic, ERogueWeapon Weapon, float Bleed = 0.f)
    {
        ARogueProjectile* P=World->SpawnActor<ARogueProjectile>(); P->Mode=Mode;
        P->InitializeWeapon(FVector::ForwardVector,100.f,0,Weapon,1.f,1000.f,Bleed,false,Magic,Effect);
        return P;
    };
    auto ClearShots = [&]() { for(TActorIterator<ARogueProjectile> It(World);It;++It) if(!It->IsActorBeingDestroyed()) It->Destroy(); };
    auto ShotCount = [&]() { int32 Count=0;for(TActorIterator<ARogueProjectile> It(World);It;++It) if(!It->IsActorBeingDestroyed()) ++Count;return Count; };
    ARogueEnemy* Direct=EnemyAt(FVector(180,0,0)); Direct->PhysicalResistance=.6f;
    Shot(NAME_None,true,ERogueWeapon::Spear)->Tick(.25f);
    TestEqual(TEXT("Hecate's magical primary bypasses bronze physical resistance"),Direct->Health,900.f);
    Shot(NAME_None,false,ERogueWeapon::Spear)->Tick(.25f);
    TestTrue(TEXT("Hoplite physical weapons still respect bronze resistance"),FMath::IsNearlyEqual(Direct->Health,860.f));
    Direct->PhysicalResistance=0.f;
    Shot(TEXT("MoonChill"),false,ERogueWeapon::Bow)->Tick(.25f);
    TestTrue(TEXT("Moonstring's actual hit applies its 25 percent slow"),FMath::IsNearlyEqual(Direct->SlowFraction,.25f)&&FMath::IsNearlyEqual(Direct->SlowRemaining,1.5f));
    Shot(TEXT("HecateHex"),true,ERogueWeapon::Spear)->Tick(.25f);
    TestTrue(TEXT("Judgment's hit applies the four-second curse"),Direct->IsHexed()&&FMath::IsNearlyEqual(Direct->HexRemaining,4.f));
    const float BeforeHex=Direct->Health; Direct->ApplyHex(4.f); Direct->TakeHit(100.f,false);
    TestTrue(TEXT("Refreshing a curse adds exactly 20 percent damage without stacking"),FMath::IsNearlyEqual(Direct->Health,BeforeHex-120.f));
    Direct->HexRemaining=0.f; Direct->Health=1000.f;
    Shot(TEXT("StyxBleed"),false,ERogueWeapon::Spear,30.f)->Tick(.25f);
    Direct->Tick(1.f);
    TestTrue(TEXT("Styx bleed deals damage over gameplay time"),FMath::IsNearlyEqual(Direct->Health,870.f));
    Direct->Health=1000.f; Direct->BleedRemaining=Direct->BleedPerSecond=0.f;
    // The staff explodes at the swept leading-edge impact (x132), not the target center.
    // This second target is 155 units from that impact: outside normal splash+radius (128),
    // inside Ember splash+radius (168).
    ARogueEnemy* Nearby=EnemyAt(FVector(275,60,0));
    Shot(TEXT("EmberBurst"),false,ERogueWeapon::Staff)->Tick(.4f);
    TestEqual(TEXT("Ember staff direct damage remains unchanged"),Direct->Health,900.f);
    TestTrue(TEXT("Ember's enlarged splash reaches the outer target for 75 percent damage"),FMath::IsNearlyEqual(Nearby->Health,925.f));
    ClearShots(); Mode->Enemies={Direct}; Direct->Health=1000.f; Direct->SetActorLocation(FVector(100,0,0));
    auto EquipEffect=[&](FName Effect,ERogueWeapon Weapon)
    {
        FRogueItem Item;Item.Id=FGuid::NewGuid();Item.Slot=ERogueSlot::Weapon;Item.WeaponType=Weapon;Item.SpecialEffectId=Effect;
        Mode->Progression->Inventory={Item};Mode->Progression->Equipped.Init(FGuid(),URogueProgression::GetEquipmentSlotCount());Mode->Progression->Equipped[0]=Item.Id;
        Hero->RefreshStats();Hero->Stats.CritChance=0;Hero->VolleyCount=0;Hero->AttackDirection=FVector::ForwardVector;Hero->AttackTarget=Direct;
        Hero->SignatureAbility=NAME_None;
    };
    EquipEffect(TEXT("DawnNova"),ERogueWeapon::Spear);
    const float DawnDamage=Hero->GetCombatStats().Damage;
    for(int32 I=0;I<5;++I)
    {
        Hero->FireWeapon();
        // This fixture intentionally has no BeginPlay; inject the same combat
        // mode used by its earlier direct projectile probes before flight ticks.
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed()){It->Mode=Mode;It->Tick(.25f);}
    }
    TestTrue(TEXT("First five spear attacks only deal their direct melee or thrown damage"),FMath::IsNearlyEqual(Direct->Health,1000.f-5.f*DawnDamage,.001f));
    Hero->FireWeapon();
    for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed()){It->Mode=Mode;It->Tick(.25f);}
    TestTrue(TEXT("Sixth released spear applies Dawn nova once in addition to its projectile"),FMath::IsNearlyEqual(Direct->Health,1000.f-7.f*DawnDamage,.001f));
    ClearShots();EquipEffect(TEXT("ArtemisVolley"),ERogueWeapon::Bow);
    Hero->Stats.CritChance=-1.f; // Also cancel the bow profile's innate critical chance for this exact-damage probe.
    for(int32 I=0;I<4;++I) Hero->FireWeapon();
    TestEqual(TEXT("Artemis releases four root arrows before its delayed fourth-attack Echo"),ShotCount(),4);
    Hero->AttackCountdown=10.f;Hero->bAttackPending=false;Hero->Tick(.21f);
    TestEqual(TEXT("Artemis repeats the fourth attack exactly once after its delay"),ShotCount(),5);
    for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed()&&!It->IsPrimaryProjectile())
        TestTrue(TEXT("Artemis Echo captures seventy-percent damage and cannot trigger other effects"),
            FMath::IsNearlyEqual(It->Damage,Hero->GetCombatStats().Damage*.7f,.001f)&&It->Options.bIsEcho&&!It->Options.bAllowProcs);
    ClearShots();EquipEffect(TEXT("StyxBleed"),ERogueWeapon::Spear);Hero->FireWeapon();
    TestEqual(TEXT("Styx is a real melee weapon without travelling spear actors"),ShotCount(),0);
    TestTrue(TEXT("Styx retains its immutable thirty-percent bleed on a melee victim"),FMath::IsNearlyEqual(Direct->BleedPerSecond,Hero->GetCombatStats().Damage*.3f,.001f));
    ClearShots();EquipEffect(NAME_None,ERogueWeapon::Staff);Hero->SignatureAbility=TEXT("HexPulse");Direct->Health=1000.f;
    const float HexDamage=Hero->GetCombatStats().Damage*.8f;
    for(int32 I=0;I<4;++I) Hero->FireWeapon();
    TestTrue(TEXT("Hecate's fourth volley casts its intrinsic magical pulse"),FMath::IsNearlyEqual(Direct->Health,1000.f-HexDamage));
    Hero->ResetForRun();TestEqual(TEXT("Run reset clears signature and relic volley counters"),Hero->VolleyCount,0);

    URogueAnimationProfile* Boss=URogueAnimationProfile::Resolve(TEXT("Boss"));
    const FRogueAnimationFrame Sweep=Boss->GetFrameLayout(26);
    TestTrue(TEXT("Measured Warden sweep retains its full width beyond one nominal sprite tile"),(Sweep.UVMax.X-Sweep.UVMin.X)*Boss->Columns>1.);
    TestEqual(TEXT("Wide pose has its own alpha isolation envelope"),Sweep.ClipPlanes.Num(),16);
    Hero->Sprite->SetAnimationProfile(TEXT("HopliteSpear"));Hero->Sprite->PlayAnimation(ERogueAnimationState::Move,true);
    for(int32 I=0;I<4;++I)
    {
        const FRogueAnimationFrame Frame=Hero->Sprite->GetAnimationProfile()->GetFrameLayout(Hero->Sprite->GetFrameIndex());
        const FVector2D Extent=Frame.UVMax-Frame.UVMin;
        const FVector2D Pivot=(Frame.Anchor-Frame.UVMin)/Extent;
        const FVector AnchorLocal((Pivot.X-.5)*100.f,(Pivot.Y-.5)*100.f,0.f);
        const FVector Anchor=Hero->Sprite->GetRelativeTransform().TransformPosition(AnchorLocal);
        TestTrue(TEXT("Movement frame foot anchor stays fixed above the ground"),Anchor.Equals(FVector(0,0,2),.01f));
        Hero->Sprite->SetFacing(-1.f);Hero->Sprite->AdvanceAnimation(.101f);
    }
    return true;
}


bool FRogueChainsAndSummonsTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if (!World) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine); Context.OwningGameInstance = Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    World->GetWorldSettings()->DefaultGameMode = ARogueGameMode::StaticClass();
    if (!World->SetGameMode(FURL())) return false;
    ARogueGameMode* Mode = World->GetAuthGameMode<ARogueGameMode>();
    ARogueHero* Hero = World->SpawnActor<ARogueHero>();
    World->InitializeActorsForPlay(FURL()); World->BeginPlay();
    Mode->Hero = Hero; Hero->Mode = Mode;
    URogueProgression* Profile = NewObject<URogueProgression>(Instance); Mode->Progression = Profile;
    Profile->SelectCharacter(TEXT("FallenHoplite")); Mode->StartRun(); Mode->LootChance = 0.f;
    Hero->Camera->OrthoWidth = 1600.f;
    auto Clear = [&]()
    {
        for (TActorIterator<ARogueProjectile> It(World); It; ++It) if (!It->IsActorBeingDestroyed()) It->Destroy();
        for (TActorIterator<ARogueEnemy> It(World); It; ++It) if (!It->IsActorBeingDestroyed()) It->Destroy();
        Mode->Enemies.Reset(); Mode->Summons->Reset(); Mode->Phase = ERoguePhase::Playing;
    };
    auto EnemyAt = [&](FVector Position)
    {
        auto* Enemy = World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        Enemy->Initialize(0,1.f); Enemy->Health = Enemy->MaxHealth = 1000.f; Enemy->MoveSpeed = 0.f;
        Enemy->TypeResistances=FRogueDamageTypeValues(); // Isolate chain, summon and class math from archetype affinity.
        Mode->Enemies.Add(Enemy); return Enemy;
    };
    auto Shots = [&]()
    {
        TArray<ARogueProjectile*> Result;
        for (TActorIterator<ARogueProjectile> It(World); It; ++It) if (!It->IsActorBeingDestroyed()) Result.Add(*It);
        return Result;
    };
    auto SetTalents = [&](FName Character, std::initializer_list<FName> Ids)
    {
        Clear(); Mode->Phase = ERoguePhase::Preparation; Profile->SelectCharacter(Character);
        Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());
        for (FName Id : Ids)
        {
            const int32 Index = URogueProgression::FindTalentIndex(Id);
            if (Index >= 0) Profile->TalentRanks[Index] = 1;
            else AddError(FString::Printf(TEXT("Missing keystone %s"),*Id.ToString()));
        }
        Hero->ResetForRun(); Hero->Stats.Damage = 100.f; Hero->Stats.CritChance = 0.f;
        Hero->Stats.Pierce = 0; Hero->Stats.ProjectileCount = 1; Hero->Health = Hero->Stats.MaxHealth;
        Hero->SetActorLocation(FVector::ZeroVector); Hero->AttackDirection = FVector::ForwardVector;
        Mode->Phase = ERoguePhase::Playing;
    };
    Clear();
    auto* First = EnemyAt(FVector(100,0,0)); auto* Second = EnemyAt(FVector(230,0,0));
    auto* Third = EnemyAt(FVector(230,170,0)); auto* Fourth = EnemyAt(FVector(390,170,0));
    auto* Fifth = EnemyAt(FVector(550,170,0));
    auto* Chain = ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
    Chain->InitializeWeapon(FVector::ForwardVector,100.f,1,ERogueWeapon::Bow,1.f,700.f);
    FRogueProjectileOptions Options; Options.ChainCount=2; Options.ChainRange=240.f; Options.ChainRetention=.5f;
    Chain->ConfigureOptions(Options); Chain->Tick(.2f);
    TestEqual(TEXT("Pierce first hits two collinear targets at full damage"),First->Health,900.f);
    TestEqual(TEXT("Second pierce impact retains full damage"),Second->Health,900.f);
    TestEqual(TEXT("Only after exhausting pierce does the projectile redirect"),Chain->GetCompletedChainCount(),1);
    for (int32 Step=0;Step<30 && !Chain->IsActorBeingDestroyed();++Step) Chain->Tick(.02f);
    TestEqual(TEXT("First chain jump retains half damage"),Third->Health,950.f);
    TestEqual(TEXT("Second distinct chain jump retains quarter damage"),Fourth->Health,975.f);
    TestEqual(TEXT("Finite chain budget cannot hit a fifth target"),Fifth->Health,1000.f);
    TestEqual(TEXT("An earlier target is never revisited"),First->Health,900.f);
    TestTrue(TEXT("Exhausted chain actor is destroyed"),Chain->IsActorBeingDestroyed());

    Clear(); First=EnemyAt(FVector(100,0,0)); Second=EnemyAt(FVector(220,0,0));
    Chain=ARogueProjectile::SpawnBounded(World,FVector::ZeroVector);
    Chain->InitializeWeapon(FVector::ForwardVector,100.f,0,ERogueWeapon::Bow,1.f,600.f);
    Options=FRogueProjectileOptions(); Options.SplitCount=99; Options.ChainCount=1; Chain->ConfigureOptions(Options);
    Chain->Tick(.1f);
    TestEqual(TEXT("Split requests clamp to three children plus one parent"),Shots().Num(),4);
    for (auto* Shot:Shots()) if (Shot!=Chain)
    {
        TestFalse(TEXT("Split children cannot retrigger primary on-hit effects"),Shot->Options.bAllowProcs || Shot->Options.bPrimary);
        TestEqual(TEXT("Split children cannot split again"),Shot->Options.SplitCount,0);
        TestEqual(TEXT("Split children do not inherit chains"),Shot->Options.ChainCount,0);
        TestTrue(TEXT("A split child shares the parent's already-hit targets"),Shot->HasHit(First));
    }
    const FVector Frozen=Chain->GetActorLocation(); const float Life=Chain->RemainingLife;
    Mode->Phase=ERoguePhase::Paused;Chain->Tick(10.f);
    TestTrue(TEXT("Pausing freezes projectile travel and expiry"),Chain->GetActorLocation()==Frozen && Chain->RemainingLife==Life);
    Mode->Phase=ERoguePhase::Playing;

    SetTalents(TEXT("FallenHoplite"),{TEXT("Hoplite.PiercingJudgment")});
    First=EnemyAt(FVector(90,0,0));Second=EnemyAt(FVector(130,0,0));Third=EnemyAt(FVector(165,0,0));
    Hero->VolleyCount=4;Hero->FireWeapon();
    TestTrue(TEXT("Fifth melee combo pierces three victims at fifty percent extra damage"),
        Shots().Num()==0 && FMath::IsNearlyEqual(First->Health,916.f,.001f) && FMath::IsNearlyEqual(Second->Health,916.f,.001f) && FMath::IsNearlyEqual(Third->Health,916.f,.001f));
    SetTalents(TEXT("FallenHoplite"),{TEXT("Hoplite.BloodHarvest")});
    First=EnemyAt(FVector(200,0,0));Hero->Health=50.f;First->TakeHit(1.f,true,20.f);
    TestEqual(TEXT("Blood Harvest increases applied bleed damage by a quarter"),First->BleedPerSecond,25.f);
    First->TakeHit(2000.f);TestEqual(TEXT("A bleeding kill applies reduced combat healing once"),Hero->Health,50.1f);
    First->TakeHit(2000.f);TestEqual(TEXT("Bleeding death cannot award healing twice"),Hero->Health,50.1f);
    SetTalents(TEXT("FallenHoplite"),{TEXT("Hoplite.Counterthrust")});
    Hero->TryDodge();TestTrue(TEXT("Counterthrust arms a seventy-percent volley after dodge"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,95.2f,.001f));
    Hero->FireWeapon();TestFalse(TEXT("Counterthrust is consumed by the released volley"),Hero->bCounterReady);
    SetTalents(TEXT("FallenHoplite"),{TEXT("Hoplite.PhalanxOfTheFallen")});
    Hero->TryDodge();Hero->InvulnerabilityRemaining=0.f;const float GuardHP=Hero->Health;Hero->ReceiveDamage(30.f);
    TestEqual(TEXT("Phalanx absorbs twenty-five actual incoming damage"),Hero->Health,GuardHP-5.f);
    SetTalents(TEXT("FallenHoplite"),{TEXT("Hoplite.AchillesWager")});
    Hero->Health=30.f;TestTrue(TEXT("Achilles grants forty-percent damage below threshold"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,78.4f,.001f));
    Hero->ReceiveDamage(10.f);TestEqual(TEXT("Achilles also increases incoming damage"),Hero->Health,18.f);
    SetTalents(TEXT("FallenHoplite"),{TEXT("Hoplite.CrimsonTide")});
    First=EnemyAt(FVector(150,0,0));Hero->VolleyCount=5;Hero->FireWeapon();
    for(auto* Shot:Shots())Shot->Tick(.25f);
    TestTrue(TEXT("Sixth spear attack adds the nova to the actual projectile impact"),FMath::IsNearlyEqual(First->Health,904.8f,.001f));
    TestTrue(TEXT("Crimson Tide applies its three-second bleed"),FMath::IsNearlyEqual(First->BleedPerSecond,11.2f,.001f));

    SetTalents(TEXT("Hecate"),{TEXT("Hecate.TwinRoads")});Hero->VolleyCount=3;Hero->FireWeapon();
    TestEqual(TEXT("Fourth staff volley releases one primary bolt before its Echo"),Shots().Num(),1);
    Hero->AttackCountdown=10.f;Hero->SetMoveInput(FVector2D::ZeroVector);Hero->Tick(.19f);
    TestEqual(TEXT("Twin Roads waits for its Echo delay"),Shots().Num(),1);
    Hero->Tick(.02f);
    TestEqual(TEXT("Twin Roads releases exactly one delayed Echo"),Shots().Num(),2);
    int32 StaffEchoCount=0;
    for(auto* Shot:Shots())if(Shot->Options.bIsEcho)
    {
        ++StaffEchoCount;
        TestTrue(TEXT("Twin Roads Echo repeats seventy percent of the reduced staff hit"),FMath::IsNearlyEqual(Shot->Damage,100.f*.56f*1.45f*.7f,.001f));
        TestFalse(TEXT("Twin Roads Echo cannot trigger primary effects or additional descendants"),Shot->Options.bPrimary||Shot->Options.bAllowProcs||Shot->Options.ChainCount>0||Shot->Options.SplitCount>0);
    }
    TestEqual(TEXT("Twin Roads has exactly one damage-only Echo"),StaffEchoCount,1);
    SetTalents(TEXT("Hecate"),{TEXT("Hecate.CrossroadsFlame")});
    First=EnemyAt(FVector(350,0,0));Hero->SetMoveInput(FVector2D(1,0));Hero->TryDodge();
    TestTrue(TEXT("Crossroads flame damages enemies at blink arrival"),FMath::IsNearlyEqual(First->Health,935.04f,.001f));
    SetTalents(TEXT("Hecate"),{TEXT("Hecate.HexDominion")});
    First=EnemyAt(FVector(100,0,0));Hero->Health=40.f;First->Health=10.f;Hero->FireWeapon();
    for (auto* Shot:Shots()) Shot->Tick(.2f);
    TestTrue(TEXT("A primary curse applies even to a lethal first hit"),First->bDead&&First->IsHexed());
    SetTalents(TEXT("Hecate"),{TEXT("Hecate.SoulConduit")});
    First=EnemyAt(FVector(100,0,0));Hero->Health=40.f;First->Health=10.f;
    First->ApplyHex(4.f); // Ghosts, Hunter's Mark and HecateHex can legally provide this curse.
    Hero->FireWeapon(); for (auto* Shot:Shots()) Shot->Tick(.2f);
    TestEqual(TEXT("Soul Conduit heals a cursed kill once"),Hero->Health,40.1f);
    SetTalents(TEXT("Hecate"),{TEXT("Hecate.ArmyCommander")});
    TestTrue(TEXT("Army Commander grants two passive Bound Shades with its damage tradeoff"),Hero->Stats.SummonCapacityBonus==2&&FMath::IsNearlyEqual(Hero->Stats.SummonDamageMultiplier,.9f));
    SetTalents(TEXT("Hecate"),{TEXT("Hecate.UndyingHost")});
    TestTrue(TEXT("Undying Host changes duration, health and attack rate exactly once"),FMath::IsNearlyEqual(Hero->Stats.SummonDurationMultiplier,1.75f)&&FMath::IsNearlyEqual(Hero->Stats.SummonHealthMultiplier,1.5f)&&FMath::IsNearlyEqual(Hero->Stats.SummonAttackSpeedMultiplier,.85f));

    SetTalents(TEXT("Atalanta"),{TEXT("Atalanta.HuntersRelay")});
    TestTrue(TEXT("Hunter's Relay grants two shared chains with seventy-five percent retention"),Hero->Stats.ChainCount==2&&FMath::IsNearlyEqual(Hero->Stats.ChainDamageRetention,.75f));
    SetTalents(TEXT("Atalanta"),{TEXT("Atalanta.MoonboundArrows")});
    First=EnemyAt(FVector(100,0,0));Second=EnemyAt(FVector(240,120,0));
    Hero->Stats.ChainCount=1;Hero->FireWeapon();Chain=Shots()[0];
    for(int32 Step=0;Step<40&&!Chain->IsActorBeingDestroyed();++Step)Chain->Tick(.02f);
    TestEqual(TEXT("Moonbound does not slow the initial impact"),First->SlowRemaining,0.f);
    TestTrue(TEXT("Moonbound slows the actual redirected hit"),FMath::IsNearlyEqual(Second->SlowFraction,.25f)&&Second->SlowRemaining>0.f);
    SetTalents(TEXT("Atalanta"),{TEXT("Atalanta.HuntersPatience")});
    Hero->SetMoveInput(FVector2D::ZeroVector);Hero->Tick(1.01f);
    const FRogueStats PatientStats=Hero->GetCombatStats();
    // Include the .56 basic-attack baseline before the bow and talent multipliers.
    TestTrue(*FString::Printf(TEXT("Stationary patience grants 54.432 bow damage (actual %.8f)"),PatientStats.Damage),FMath::IsNearlyEqual(PatientStats.Damage,54.432f,.0001f));
    TestEqual(TEXT("Stationary patience adds fifteen critical-chance points"),PatientStats.CritChance,.25f);
    Hero->SetMoveInput(FVector2D(1,0));Hero->Tick(.02f);
    TestTrue(TEXT("Movement immediately breaks patience"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,40.32f,.0001f));
    SetTalents(TEXT("Atalanta"),{TEXT("Atalanta.TwinTrails")});Hero->Stats.CritChance=-.1f;Hero->VolleyCount=3;Hero->FireWeapon();
    TestTrue(TEXT("Twin Trails creates one heavier arrow on volley four"),Shots().Num()==1&&FMath::IsNearlyEqual(Shots()[0]->Damage,40.32f*1.65f,.001f));
    SetTalents(TEXT("Atalanta"),{TEXT("Atalanta.Windrunner")});
    Hero->TryDodge();TestTrue(TEXT("Windrunner grants movement and slowing attacks after swift step"),FMath::IsNearlyEqual(Hero->GetCombatStats().MoveSpeed,Hero->Stats.MoveSpeed*1.12f)&&Hero->GetCombatStats().WeaponSlowFraction>=.25f);
    SetTalents(TEXT("Atalanta"),{TEXT("Atalanta.FleetReprisal")});Hero->TryDodge();Hero->FireWeapon();
    TestTrue(TEXT("Fleet Reprisal adds two chains to the next actual volley"),Shots().Num()==1&&Shots()[0]->ChainsRemaining==2&&!Hero->bFleetReady);
    SetTalents(TEXT("Atalanta"),{});Hero->VolleyCount=2;Hero->FireWeapon();
    TestTrue(TEXT("Atalanta's ordinary bow gains its intrinsic third-volley chain"),Shots().Num()==1&&Shots()[0]->ChainsRemaining==1);
    Hero->TryDodge();Hero->SetMoveInput(FVector2D::ZeroVector);Hero->Tick(.1f);
    TestTrue(TEXT("Swift step travels farther than the same-duration hoplite roll"),Hero->GetActorLocation().Size2D()>125.f);

    SetTalents(TEXT("Hecate"),{});Hero->Stats.Damage=10000.f;Hero->Stats.ExecuteDamageMultiplier=20.f;
    Hero->Stats.SummonDamageMultiplier=1.5f;
    for(ERogueSummonKind Kind:{ERogueSummonKind::SkeletonWarrior,ERogueSummonKind::SkeletonArcher,ERogueSummonKind::Ghost,ERogueSummonKind::GraveCaptain})
    {
        Clear(); First=EnemyAt(FVector(80,0,0));First->Health=200.f;
        FRogueSummonRequest Request;Request.Kind=Kind;Request.Damage=20.f;Request.AttackRange=Kind==ERogueSummonKind::SkeletonArcher||Kind==ERogueSummonKind::Ghost?420.f:85.f;
        Request.bMagical=Kind==ERogueSummonKind::Ghost;Request.Duration=20.f;
        TestEqual(TEXT("Each ally archetype can be raised through the director"),Mode->Summons->SummonBurst(Request,1),1);
        ARogueSummon* Ally=nullptr;for(ARogueSummon* Candidate:Mode->Summons->GetPool())if(Candidate->IsActive())Ally=Candidate;
        if(!Ally)return false;Ally->SetActorLocation(FVector::ZeroVector);
        Ally->Tick(.3f);Ally->Tick(.3f);for(auto* Shot:Shots())Shot->Tick(.2f);
        TestEqual(TEXT("Allied attacks use summon scaling without hero weapon or execute inheritance"),First->Health,Kind==ERogueSummonKind::Ghost?167.f:170.f);
        const FVector Before=Ally->GetActorLocation();Mode->Phase=ERoguePhase::Paused;Ally->Tick(100.f);
        TestTrue(TEXT("Paused minions neither expire nor move"),Ally->IsActive()&&Ally->GetActorLocation()==Before);
        Mode->Phase=ERoguePhase::Playing;
        const FVector Separation=First->GetActorLocation()-Ally->GetActorLocation();const FVector Shift(-25000,17000,0);
        First->ApplyWorldOffset(Shift,true);Ally->ApplyWorldOffset(Shift,true);Hero->ApplyWorldOffset(Shift,true);
        TestTrue(TEXT("Origin rebasing preserves ally-to-target separation"),(First->GetActorLocation()-Ally->GetActorLocation()).Equals(Separation,.01f));
        const int32 Kills=Mode->Kills;Ally->ReceiveDamage(100000.f);Ally->Tick(2.f);
        TestTrue(TEXT("Allied deaths return to the pool without an enemy kill reward"),Ally->IsAvailable()&&Mode->Kills==Kills);
        Hero->SetActorLocation(FVector::ZeroVector);
    }
    Clear();Hero->Stats.SummonDamageMultiplier=1.f;
    First=EnemyAt(FVector(90,0,0));Second=EnemyAt(FVector(95,60,0));Third=EnemyAt(FVector(-80,0,0));
    FRogueSummonRequest Captain;Captain.Kind=ERogueSummonKind::GraveCaptain;Captain.Damage=40.f;Captain.AttackRange=135.f;
    Mode->Summons->SummonBurst(Captain,1);ARogueSummon* ActiveCaptain=nullptr;
    for(ARogueSummon* Ally:Mode->Summons->GetPool())if(Ally->IsActive())ActiveCaptain=Ally;
    if(!ActiveCaptain)return false;ActiveCaptain->SetActorLocation(FVector::ZeroVector);
    ActiveCaptain->Target=First;ActiveCaptain->ReleaseAttack();
    TestEqual(TEXT("Captain cleave gives a nearby foe the full forty-damage strike"),Second->Health,960.f);
    TestEqual(TEXT("Captain cleave cannot hit behind its shield"),Third->Health,1000.f);
    const float OldDuration=ActiveCaptain->Remaining;const float OldRate=ActiveCaptain->Spec.AttackInterval;
    ActiveCaptain->Health=ActiveCaptain->MaxHealth*.5f;ActiveCaptain->AttackRemaining=OldRate*.5f;
    Hero->Stats.SummonHealthMultiplier=2.f;Hero->Stats.SummonDurationMultiplier=1.5f;Hero->Stats.SummonAttackSpeedMultiplier=2.f;
    Mode->Summons->TickComponent(1.f,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Live summon upgrades preserve health fraction while increasing health capacity"),FMath::IsNearlyEqual(ActiveCaptain->Health/ActiveCaptain->MaxHealth,.5f)&&FMath::IsNearlyEqual(ActiveCaptain->MaxHealth,Captain.MaxHealth*2.f));
    TestTrue(TEXT("Live duration and attack upgrades preserve progress rather than restarting timers"),FMath::IsNearlyEqual(ActiveCaptain->Remaining,OldDuration*1.5f)&&FMath::IsNearlyEqual(ActiveCaptain->AttackRemaining,OldRate*.25f));
    Hero->Stats.SummonHealthMultiplier=Hero->Stats.SummonDurationMultiplier=Hero->Stats.SummonAttackSpeedMultiplier=1.f;
    Clear();Hero->Stats.SummonDamageMultiplier=1.f;Mode->Summons->SetBaseCapacity(8);
    FRogueSummonRequest Warriors;Warriors.SourceId=TEXT("Warriors");FRogueSummonRequest Ghosts;Ghosts.Kind=ERogueSummonKind::Ghost;
    Mode->Summons->Maintain(TEXT("Warriors"),Warriors,8);Mode->Summons->TickComponent(1.f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("A maintained formation raises every requested member"),Mode->Summons->GetSnapshot().Warriors,8);
    Mode->Summons->Maintain(TEXT("Ghosts"),Ghosts,8);
    // Formation requests deploy over bounded frames; an established source also
    // participates in the fair scheduling pass, without losing its members.
    for(int32 Frame=0;Frame<3&&Mode->Summons->GetSnapshot().Ghosts<8;++Frame)
        Mode->Summons->TickComponent(.1f,LEVELTICK_All,nullptr);
    auto Snapshot=Mode->Summons->GetSnapshot();
    TestTrue(TEXT("A newly learned army adds its full formation without displacing the first"),Snapshot.Warriors==8&&Snapshot.Ghosts==8&&Snapshot.ActiveCount==16);
    for(ARogueSummon* Ally:Mode->Summons->GetPool())if(Ally->IsActive()){Ally->ReceiveDamage(10000.f);Ally->Tick(2.f);break;}
    Mode->Summons->TickComponent(1.f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("Maintained casualties wait to reform instead of being replaced on the next pulse"),Mode->Summons->GetSnapshot().ActiveCount,15);
    Clear();TestEqual(TEXT("A large burst is fully accepted rather than truncated"),Mode->Summons->SummonBurst(Warriors,32),32);
    for(int32 Frame=0;Frame<3;++Frame)Mode->Summons->TickComponent(.1f,LEVELTICK_All,nullptr);
    Snapshot=Mode->Summons->GetSnapshot();TestTrue(TEXT("Staged deployment grows beyond the former actor pool"),Snapshot.ActiveCount==32&&Snapshot.PoolCount>=32);
    const int32 ReusablePool=Snapshot.PoolCount;Mode->Summons->Reset();Mode->Summons->SummonBurst(Warriors,32);
    for(int32 Frame=0;Frame<3;++Frame)Mode->Summons->TickComponent(.1f,LEVELTICK_All,nullptr);
    Snapshot=Mode->Summons->GetSnapshot();TestTrue(TEXT("Repeated army requests reuse the dynamically grown pool"),Snapshot.ActiveCount==32&&Snapshot.PoolCount==ReusablePool);
    Mode->Summons->SetBaseCapacity(3);Mode->Summons->TickComponent(1.f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("Legacy capacity changes never cull an established army"),Mode->Summons->GetSnapshot().ActiveCount,32);
    Mode->EndRun(false);Mode->ReturnToPreparation();TestEqual(TEXT("Returning to sanctuary clears all allied combatants"),Mode->Summons->GetSnapshot().ActiveCount,0);
    return true;
}

#endif
