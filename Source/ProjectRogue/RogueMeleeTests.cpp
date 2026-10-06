#if WITH_DEV_AUTOMATION_TESTS

#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMeleeGeometryTest, "ProjectRogue.Combat.MeleeGeometryAndStatMappings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueMeleeCombatTest, "ProjectRogue.Combat.MeleeReleaseCadenceTerrainAndAttribution", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRogueMeleeGeometryTest::RunTest(const FString& Parameters)
{
    const FVector Start = FVector::ZeroVector, Aim = FVector::ForwardVector;
    TestTrue(TEXT("Spear capsule reaches a target whose near edge touches the tip"),
        ARogueHero::MeleeHitsTarget(Start, Aim, 180, 36, FVector(208,0,0), 28));
    TestFalse(TEXT("Rounded tip does not secretly add another weapon radius of range"),
        ARogueHero::MeleeHitsTarget(Start, Aim, 180, 36, FVector(209,0,0), 28));
    TestTrue(TEXT("Capsule includes a grazing side contact"),
        ARogueHero::MeleeHitsTarget(Start, Aim, 180, 36, FVector(100,64,0), 28));
    TestFalse(TEXT("A target outside the side envelope is not hit"),
        ARogueHero::MeleeHitsTarget(Start, Aim, 180, 36, FVector(100,65,0), 28));
    TestFalse(TEXT("An overlapping target behind the spear cannot receive a rearward hit"),
        ARogueHero::MeleeHitsTarget(Start, Aim, 180, 36, FVector(-10,0,0), 28));
    TestFalse(TEXT("Zero reach is a blocked strike, not a point-blank damage circle"),
        ARogueHero::MeleeHitsTarget(Start, Aim, 0, 36, Start, 28));
    TestTrue(TEXT("Diagonal and elevated presentation uses the same planar hit geometry"),
        ARogueHero::MeleeHitsTarget(FVector(20,-50,900), FVector(1,1,0), 180,36,
            FVector(20,-50,0) + FVector(1,1,0).GetSafeNormal()*207.9, 28));

    FRogueStats Stats;
    const FRogueMeleeProfile Base = ARogueHero::GetMeleeProfile(Stats);
    TestEqual(TEXT("An ordinary spear releases one independent attack per cycle"), Base.TotalStrikes, 1);
    Stats.ProjectileCount = 4;
    const FRogueMeleeProfile Extra = ARogueHero::GetMeleeProfile(ARogueHero::ApplyWeaponProfile(Stats,ERogueWeapon::Spear));
    TestEqual(TEXT("Ranged projectile count never creates melee attacks"), Extra.TotalStrikes, 1);
    TestTrue(TEXT("Ranged count never accelerates melee cadence"),FMath::IsNearlyEqual(
        ARogueHero::ApplyWeaponProfile(Stats,ERogueWeapon::Spear).AttackInterval,Stats.AttackInterval));
    TestTrue(TEXT("Echo timing remains independent of the root attack interval"),FMath::IsNearlyEqual(Extra.FollowupInterval,.2f));
    TestEqual(TEXT("Extra attacks do not silently increase cleave width"), Extra.Radius, Base.Radius);
    Stats.Pierce = 2; Stats.ChainCount = 3; Stats.ChainDamageRetention = .9f;
    const FRogueMeleeProfile Cleave = ARogueHero::GetMeleeProfile(Stats);
    TestTrue(TEXT("Raw ranged stats cannot limit melee coverage or create an ordinal damage tier"),
        Cleave.Reach==Base.Reach && Cleave.Radius==Base.Radius && Cleave.HalfAngleDegrees==Base.HalfAngleDegrees);
    Stats.AreaMultiplier = 1.4f; Stats.ChainRange = 540.f;
    const FRogueMeleeProfile Extended = ARogueHero::GetMeleeProfile(Stats, 1.3f);
    TestTrue(TEXT("Area widens and lengthens the spear"),Extended.Reach > Cleave.Reach && Extended.Radius > Cleave.Radius);
    FRogueStats NoChainRange=Stats;NoChainRange.ChainRange=360.f;
    TestEqual(TEXT("Chain distance and projectile speed cannot secretly change primary melee reach"),Extended.Reach,ARogueHero::GetMeleeProfile(NoChainRange).Reach);
    Stats.ProjectileCount=999; Stats.MeleeEchoCount=999; Stats.Pierce=999; Stats.ChainCount=999; Stats.AreaMultiplier=99; Stats.ChainRange=99999;Stats.PrimaryAttackRangeMultiplier=99;
    const FRogueMeleeProfile Bounded = ARogueHero::GetMeleeProfile(Stats, 99);
    TestTrue(TEXT("Extreme requests retain one Echo and bounded geometry, with no target-count field"), Bounded.TotalStrikes==2 && Bounded.Reach<=ARogueHero::MaximumMeleeReach && Bounded.Reach>300 && Bounded.Radius<=180);
    Stats.BonusAttackRangeMultiplier=1.6f;
    TestTrue(TEXT("Earthsplitter retains its full extra reach after ordinary range and area limits"),
        FMath::IsNearlyEqual(ARogueHero::GetMeleeProfile(Stats,1.f,ERogueWeapon::Sword).Reach,Bounded.Reach*1.6f,.001f)&&
        FMath::IsNearlyEqual(ARogueHero::GetPrimaryRangeMultiplier(Stats),8.f,.001f));
    const FVector RearQuarter=FVector::ForwardVector.RotateAngleAxis(96.f,FVector::UpVector)*150.f;
    TestFalse(TEXT("Ordinary forward sword geometry does not reach a rear-quarter point"),ARogueHero::SwordHitsTarget(Start,Aim,180.f,89.f,RearQuarter,0.f));
    TestTrue(TEXT("Explicit wider sword arcs extend collision beyond the old 178-degree limit"),ARogueHero::SwordHitsTarget(Start,Aim,180.f,99.f,RearQuarter,0.f));
    TestFalse(TEXT("Even the widest explicit sword arc is not a complete circle"),ARogueHero::SwordHitsTarget(Start,Aim,180.f,179.f,FVector(-150,0,0),0.f));
    return true;
}

bool FRogueMeleeCombatTest::RunTest(const FString& Parameters)
{
    if (!GEngine) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if (!World) return false;
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    UGameInstance* Instance = NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    World->GetWorldSettings()->DefaultGameMode = ARogueGameMode::StaticClass();
    if (!World->SetGameMode(FURL())) return false;
    ARogueGameMode* Mode = World->GetAuthGameMode<ARogueGameMode>();
    ARogueHero* Hero = World->SpawnActor<ARogueHero>();
    ARogueArena* Arena = World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL()); World->BeginPlay();
    if (!Mode || !Hero || !Arena) return false;
    // This deliberately uninitialized subsystem has no disk save slot.
    URogueProgression* Profile = NewObject<URogueProgression>(Instance); Mode->Progression=Profile;
    Profile->SelectCharacter(TEXT("FallenHoplite")); Mode->Hero=Hero; Mode->StartRun(); Mode->LootChance=0;
    Arena->SetSanctuary(true); // Open, bounded ground for isolated release/collision cases.
    auto Clear = [&]()
    {
        for(TActorIterator<ARogueProjectile> It(World);It;++It)It->Destroy();
        for (ARogueEnemy* E : Mode->Enemies) if (IsValid(E)) E->Destroy();
        Mode->Enemies.Reset(); Mode->Phase=ERoguePhase::Playing;
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
        Mode->Divinity->Reset(); Hero->ResetForRun();
        Hero->Stats=FRogueStats(); Hero->Stats.Damage=100; Hero->Stats.CritChance=0;
        Hero->Health=Hero->Stats.MaxHealth; Hero->Stamina=Hero->Stats.MaxStamina;
        Hero->SetActorLocation(FVector::ZeroVector); Hero->AttackDirection=FVector::ForwardVector;
        Mode->RunReport->BeginRun(Mode);
    };
    auto EnemyAt = [&](FVector Position)
    {
        ARogueEnemy* Enemy = World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        Enemy->Initialize(0,1); Enemy->Health=Enemy->MaxHealth=1000;
        Mode->Enemies.Add(Enemy); return Enemy;
    };
    auto ProjectileCount = [&]()
    {
        int32 Count=0; for (TActorIterator<ARogueProjectile> It(World);It;++It) if (!It->IsActorBeingDestroyed()) ++Count;
        return Count;
    };
    auto DamageFor = [&](FName Source)
    {
        const FRogueDamageEntry* Entry=Mode->RunReport->GetSummary().Damage.FindByPredicate(
            [Source](const FRogueDamageEntry& Value) { return Value.SourceId==Source; });
        return Entry ? Entry->Damage : 0.0;
    };

    Clear();
    ARogueEnemy* Front=EnemyAt(FVector(100,0,0));
    ARogueEnemy* Side=EnemyAt(FVector(130,35,0));
    ARogueEnemy* Back=EnemyAt(FVector(-140,0,0));
    ARogueEnemy* Far=EnemyAt(FVector(360,0,0));
    Mode->Enemies.Add(Front); // Defensive duplicate registration must not duplicate a strike.
    Hero->BeginWeaponAttack();
    TestTrue(TEXT("A melee target starts a short authored windup"), Hero->bAttackPending && Hero->AttackWindupRemaining>0 && Hero->AttackWindupRemaining<.2f);
    Hero->Tick(Hero->AttackWindupRemaining*.5f);
    TestEqual(TEXT("No melee damage before the release pose"), Front->Health,1000.f);
    Hero->Tick(Hero->AttackWindupRemaining+.001f);
    TestEqual(TEXT("The primary target takes one full spear impact"), Front->Health,900.f);
    TestEqual(TEXT("Every other capsule target takes the same full strike damage"), Side->Health,900.f);
    TestEqual(TEXT("A target behind the hero is safe from this thrust"), Back->Health,1000.f);
    TestEqual(TEXT("Visible distant enemies are not hit by a ranged spear"), Far->Health,1000.f);
    TestEqual(TEXT("Primary melee creates no travelling spear actors"), ProjectileCount(),0);
    TestEqual(TEXT("Each collided victim records exactly one spear hit"), Mode->RunReport->GetSummary().Damage[0].Hits,2);
    TestEqual(TEXT("The complete direct damage is attributed to the spear"), DamageFor(TEXT("Weapon.Spear")),200.0);

    Clear(); Far=EnemyAt(FVector(360,0,0)); Hero->BeginWeaponAttack();
    TestFalse(TEXT("A visible but distant enemy cannot start a melee attack"), Hero->bAttackPending);
    Clear(); Front=EnemyAt(FVector(100,0,0));
    const float SingleProjectileInterval=Hero->GetCombatStats().AttackInterval;
    Hero->Stats.ProjectileCount=4;
    Hero->BeginWeaponAttack();
    const float Interval=Hero->GetCombatStats().AttackInterval;
    Hero->Tick(Hero->AttackWindupRemaining+.001f);
    TestEqual(TEXT("A release never queues immediate follow-up hits"), Hero->GetPendingMeleeFollowups(),0);
    const float Countdown=Hero->AttackCountdown;
    Mode->Phase=ERoguePhase::ChoosingBoon; Hero->Tick(5);
    TestEqual(TEXT("Choice menus freeze the next independent attack"), Hero->AttackCountdown,Countdown);
    TestEqual(TEXT("Choice menus cannot release buffered melee hits"), Front->Health,900.f);
    Mode->Phase=ERoguePhase::Playing; Hero->SetMoveInput(FVector2D(0,1));
    Hero->Tick(.01f);
    TestTrue(TEXT("The hero can move between independently timed strikes"), Hero->GetActorLocation().Y>0);
    TestEqual(TEXT("Extra melee attacks do not land before the new interval"), Front->Health,900.f);
    Hero->SetMoveInput(FVector2D::ZeroVector);
    Hero->Tick(Hero->AttackCountdown+.001f);
    TestTrue(TEXT("The next strike has its own short windup"),Hero->bAttackPending && Hero->AttackWindupRemaining>0);
    TestEqual(TEXT("Starting the next windup cannot deal immediate damage"),Front->Health,900.f);
    Hero->Tick(Hero->AttackWindupRemaining+.001f);
    TestEqual(TEXT("A second independent release hits once"),Front->Health,800.f);
    TestTrue(TEXT("Four ranged projectiles leave the current character's melee interval unchanged"),FMath::IsNearlyEqual(Interval,SingleProjectileInterval));

    Clear(); Front=EnemyAt(FVector(100,0,0)); Hero->Stats.ProjectileCount=11; Hero->FireWeapon(); Hero->AttackCountdown=10;
    Hero->Tick(2.f);
    TestEqual(TEXT("One hitch cannot release an extra-projectile burst"), Hero->GetReleasedMeleeStrikeCount(),1);
    Hero->BeginWeaponAttack();
    Hero->TryDodge(); const float AtDodge=Front->Health;
    TestFalse(TEXT("Dodge cancels the pending melee windup immediately"),Hero->bAttackPending);
    Hero->AttackCountdown=10; Hero->Tick(.05f);
    TestEqual(TEXT("Cancelled strikes cannot land during the dodge"), Front->Health,AtDodge);
    Hero->ResetForRun(); TestEqual(TEXT("Run reset clears all melee diagnostics and queued attacks"), Hero->GetReleasedMeleeStrikeCount()+Hero->GetPendingMeleeFollowups(),0);

    Clear(); Front=EnemyAt(FVector(100,0,0)); Hero->Stats.ProjectileCount=4; Hero->FireWeapon();
    Hero->ReceiveDamage(10000,TEXT("Test.Fatal"));
    TestEqual(TEXT("A fatal hit leaves no buffered melee attacks"), Hero->GetPendingMeleeFollowups(),0);
    const float AfterDeath=Front->Health; Hero->FireWeapon(); Hero->Tick(1);
    TestEqual(TEXT("A dead hero cannot release further damage"),Front->Health,AfterDeath);

    Clear(); Front=EnemyAt(FVector(90,0,0)); Side=EnemyAt(FVector(120,0,0)); Back=EnemyAt(FVector(150,0,0));
    Far=EnemyAt(FVector(170,0,0)); Hero->Stats.Pierce=1; Hero->Stats.ChainCount=1; Hero->Stats.ChainDamageRetention=.5f;
    ARogueEnemy* Fifth=EnemyAt(FVector(185,0,0)); ARogueEnemy* Sixth=EnemyAt(FVector(200,0,0));
    Hero->FireWeapon();
    TestTrue(TEXT("Legacy ranged values cannot exclude the last victim or reduce later melee hits"),
        Front->Health==900 && Side->Health==900 && Back->Health==900 && Far->Health==900 &&
        Fifth->Health==900 && Sixth->Health==900 && Hero->GetLastMeleeHitCount()==6);

    for(FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf"))})
    {
        Mode->Phase=ERoguePhase::Preparation;Profile->SelectCharacter(Character);Clear();
        Hero->SetManualAim(true,FVector(1000,0,0));
        // The actual shape, not camera framing, decides which already-started attack hits.
        Hero->Camera->OrthoWidth=160.f;
        TArray<ARogueEnemy*> Crowd;
        for(int32 Row=0;Row<6;++Row)for(int32 Column=0;Column<8;++Column)
            Crowd.Add(EnemyAt(FVector(80+Column*10,-25+Row*10,0)));
        Mode->Enemies.Add(Crowd[0]);
        Back=EnemyAt(FVector(-120,0,0));Far=EnemyAt(FVector(280,0,0));
        const float StrikeDamage=Hero->GetCombatStats().Damage;
        const FName DamageSource=URogueRunReport::WeaponSource(Hero->GetActiveWeapon());
        Hero->FireWeapon();
        TestEqual(TEXT("A real spear or sword strike hits all 48 valid enemies beyond the former limit of 16"),Hero->GetLastMeleeHitCount(),48);
        for(ARogueEnemy* Enemy:Crowd)
            TestTrue(TEXT("Every dense-crowd victim receives exactly one full hit"),FMath::IsNearlyEqual(Enemy->Health,1000.f-StrikeDamage,.001f));
        TestEqual(TEXT("Unlimited hits still respect the rear of the attack"),Back->Health,1000.f);
        TestEqual(TEXT("Unlimited hits still respect reach"),Far->Health,1000.f);
        TestTrue(TEXT("Crowd damage attribution counts each unique full hit once"),FMath::IsNearlyEqual(DamageFor(DamageSource),48.0*StrikeDamage,.001));
        TestEqual(TEXT("Unlimited melee does not spawn projectiles"),ProjectileCount(),0);
        Hero->Camera->OrthoWidth=1030.f;Hero->SetManualAim(false,FVector::ZeroVector);
    }
    Mode->Phase=ERoguePhase::Preparation;Profile->SelectCharacter(TEXT("FallenHoplite"));

    Clear();
    Profile->TalentRanks[URogueProgression::FindTalentIndex(TEXT("Hoplite.PiercingJudgment"))]=1;
    Front=EnemyAt(FVector(100,0,0));Far=EnemyAt(FVector(215,0,0));
    Hero->SetManualAim(true,FVector(1000,0,0));Hero->VolleyCount=4;Hero->FireWeapon();
    TestTrue(TEXT("Piercing Judgment replaces obsolete pierce with a farther full-damage fifth attack"),
        Front->Health==850.f && Far->Health==850.f && Hero->GetLastMeleeHitCount()==2);
    Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());Hero->SetManualAim(false,FVector::ZeroVector);

    Clear();Profile->TalentRanks[URogueProgression::FindTalentIndex(TEXT("Hoplite.CrimsonTide"))]=1;
    TArray<ARogueEnemy*> NovaCrowd;
    for(int32 I=0;I<48;++I)NovaCrowd.Add(EnemyAt(FVector(150,0,0).RotateAngleAxis(I*360.f/48.f,FVector::UpVector)));
    Mode->Enemies.Add(NovaCrowd[0]);Hero->SetManualAim(true,FVector(1000,0,0));Hero->VolleyCount=5;Hero->FireWeapon();
    TestTrue(TEXT("A real sixth-attack nova attributes one full burst to all 48 unique targets"),
        FMath::IsNearlyEqual(DamageFor(TEXT("Effect.Hoplite.CrimsonTide")),48.0*70.0,.001));
    Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());Hero->SetManualAim(false,FVector::ZeroVector);

    Clear();Mode->Phase=ERoguePhase::Preparation;Profile->SelectCharacter(TEXT("StyxWolf"));
    FRandomStream SwordRandom(4217);
    const FRogueItem Earthsplitter=Profile->GenerateNamedItem(SwordRandom,1,TEXT("Earthsplitter"));
    const int32 SwordIndex=Profile->Inventory.Add(Earthsplitter);
    if(TestTrue(TEXT("The real Earthsplitter item equips on Keiana"),Profile->EquipItem(SwordIndex)))
    {
        Hero->RefreshStats();Hero->Stats.CritChance=0.f;Hero->SetActorLocation(FVector::ZeroVector);
        const FRogueMeleeProfile WithoutArcBonus=ARogueHero::GetMeleeProfile(Hero->GetCombatStats(),1.f,ERogueWeapon::Sword);
        const FRogueMeleeProfile EarthArc=Hero->GetCurrentMeleeProfile();
        TestTrue(TEXT("Earthsplitter adds twenty degrees of total sweep after normal geometry"),
            FMath::IsNearlyEqual(EarthArc.HalfAngleDegrees,FMath::Min(179.f,WithoutArcBonus.HalfAngleDegrees+10.f),.001f));
        Front=EnemyAt(FVector::ForwardVector.RotateAngleAxis(WithoutArcBonus.HalfAngleDegrees+5.f,FVector::UpVector)*100.f);
        Front->CollisionRadius=0.f;
        const float EarthDamage=Hero->GetCombatStats().Damage;
        Mode->Phase=ERoguePhase::Playing;Hero->SetManualAim(true,FVector(1000,0,0));Hero->FireWeapon();
        TestTrue(TEXT("The wider Earthsplitter sweep actually damages an enemy beyond the ordinary arc"),FMath::IsNearlyEqual(Front->Health,1000.f-EarthDamage,.001f));
        Front->Health=1000.f;
        Mode->BoonRanks[URogueDivinity::FindPower(TEXT("StaticField"))]=1;
        const float ExpectedSpellDamage=20.f*1.5f*FMath::Max(.5f,Hero->Stats.Damage/18.f);
        Mode->Divinity->Tick(.01f);
        TestEqual(TEXT("Static Field starts its moving core without an immediate hit"),Front->Health,1000.f);
        Mode->Divinity->Tick(.36f);
        TestTrue(TEXT("Earthsplitter basic damage does not multiply an unrelated divine spell"),
            FMath::IsNearlyEqual(Front->Health,1000.f-ExpectedSpellDamage,.001f)&&FMath::IsNearlyEqual(Hero->Stats.BasicAttackDamageMultiplier,.56f*1.6f,.001f));
        Hero->SetManualAim(false,FVector::ZeroVector);
    }
    Mode->Phase=ERoguePhase::Preparation;Profile->SelectCharacter(TEXT("FallenHoplite"));

    Clear(); Front=EnemyAt(FVector(100,0,0)); Front->Health=12;
    Hero->FireWeapon();
    TestEqual(TEXT("Melee attribution records actual remaining health rather than overkill"),DamageFor(TEXT("Weapon.Spear")),12.0);
    Clear();
    const int32 RendIndex=URogueDivinity::FindPower(TEXT("Rend")); Mode->BoonRanks[RendIndex]=1;
    FRogueProjectileOptions Rend; Mode->Divinity->ConfigurePrimaryProjectile(Rend);
    Front=EnemyAt(FVector(100,0,0)); Hero->FireWeapon();
    TestTrue(TEXT("Rend applies from the actual melee impact"),Front->IsBleeding());
    Front->Tick(.5f);
    TestTrue(TEXT("Rend damage retains its independent divine report source"),
        FMath::IsNearlyEqual(DamageFor(TEXT("Power.Rend")),double(Rend.BleedDamagePerSecond*.5f),.001));
    TestEqual(TEXT("Bleed telemetry does not duplicate the direct spear damage"),DamageFor(TEXT("Weapon.Spear")),100.0);

    Clear(); Mode->bVictoryPending=true; const float SafeHealth=Hero->Health;
    Hero->ReceiveDamage(10000,TEXT("Test.LateHostileCallback"));
    TestEqual(TEXT("Late hostile callbacks cannot kill the hero during final boss reward collection"),Hero->Health,SafeHealth);
    Mode->bVictoryPending=false;

    Clear(); Arena->SetSanctuary(false); Arena->RefreshStreaming(FVector::ZeroVector,true);
    FVector Blocked=FVector::ZeroVector; bool bFoundBlocker=false;
    for (int32 Y=60;Y<1476 && !bFoundBlocker;Y+=18) for (int32 X=60;X<1476;X+=18)
    {
        const FVector Candidate(X,Y,0);
        if (!ARogueArena::ResolveMovement(Candidate,Candidate,1,Hero).Equals(Candidate,.1f))
        { Blocked=Candidate; bFoundBlocker=true; break; }
    }
    if (TestTrue(TEXT("A real streamed terrain blocker is available to the collision fixture"),bFoundBlocker))
    {
        const FVector Start=Blocked-FVector(105,0,0), End=Blocked+FVector(90,0,0);
        TestFalse(TEXT("A straight spear path cannot slide around an actual terrain column"),ARogueHero::HasClearMeleePath(Hero,Start,End));
        TestTrue(TEXT("The visual and collision thrust both stop before the terrain obstruction"),
            ARogueHero::GetClearMeleeReach(Hero,Start,FVector::ForwardVector,230,36)<140);
        Hero->SetActorLocation(Start); Front=EnemyAt(End); Hero->Stats.AreaMultiplier=2; Hero->FireWeapon();
        TestEqual(TEXT("Enemies behind terrain take no melee damage even within upgraded range"),Front->Health,1000.f);
        Mode->Phase=ERoguePhase::Preparation; Profile->SelectCharacter(TEXT("StyxWolf"));Hero->ResetForRun();
        Mode->Phase=ERoguePhase::Playing;Hero->Stats.AreaMultiplier=2;Hero->SetActorLocation(Start);
        Hero->SetManualAim(true,End);Hero->FireWeapon();
        TestEqual(TEXT("The wider sword arc also respects terrain for each enemy"),Front->Health,1000.f);
    }
    return true;
}

#endif
