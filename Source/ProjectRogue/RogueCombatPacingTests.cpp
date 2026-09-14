#if WITH_DEV_AUTOMATION_TESTS

#include "RogueHero.h"
#include "RoguePlayerController.h"
#include "RogueGameMode.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueArena.h"
#include "RogueDivinity.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "RogueSpriteComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueCombatPacingTest,"ProjectRogue.Combat.ChargesCursorAimSwordCadenceAndWard",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueCombatPacingTest::RunTest(const FString& Parameters)
{
    FVector Point;
    TestTrue(TEXT("An oblique camera ray intersects the hero's ground plane"),
        ARoguePlayerController::IntersectAimPlane(FVector(40,100,200),FVector(0,-.5,-1),0,Point) && Point.Equals(FVector(40,0,0),.001));
    TestFalse(TEXT("A parallel ray leaves the previous aim intact"),ARoguePlayerController::IntersectAimPlane(FVector(0,0,200),FVector::ForwardVector,0,Point));
    TestFalse(TEXT("A ray pointing away from the ground is rejected"),ARoguePlayerController::IntersectAimPlane(FVector(0,0,200),FVector::UpVector,0,Point));
    for (const ERogueWeapon Weapon : {ERogueWeapon::Spear,ERogueWeapon::Sword})
    {
        FRogueStats Base;
        Base.AttackInterval=2.f/ARogueHero::GetWeaponProfile(Weapon).IntervalMultiplier;
        for (int32 Count=1;Count<=3;++Count)
        {
            Base.ProjectileCount=Count;
            const FRogueStats Actual=ARogueHero::ApplyWeaponProfile(Base,Weapon);
            TestTrue(FString::Printf(TEXT("%s with %d attacks yields 2/N second cadence"),*URogueProgression::WeaponName(Weapon),Count),
                FMath::IsNearlyEqual(Actual.AttackInterval,2.f/Count,.00001f));
        }
    }
    FRogueStats Ranged; Ranged.ProjectileCount=1;
    const float BowInterval=ARogueHero::ApplyWeaponProfile(Ranged,ERogueWeapon::Bow).AttackInterval;
    Ranged.ProjectileCount=3;
    TestEqual(TEXT("Ranged multishot retains its firing interval"),ARogueHero::ApplyWeaponProfile(Ranged,ERogueWeapon::Bow).AttackInterval,BowInterval);
    TestTrue(TEXT("A sword can cut a target inside its broad forward arc"),ARogueHero::SwordHitsTarget(FVector::ZeroVector,FVector::ForwardVector,140,55,FVector(80,90,0),10));
    TestFalse(TEXT("The narrow spear does not silently inherit the sword arc"),ARogueHero::MeleeHitsTarget(FVector::ZeroVector,FVector::ForwardVector,180,36,FVector(80,90,0),10));
    TestFalse(TEXT("The sword cannot hit directly behind the wolf"),ARogueHero::SwordHitsTarget(FVector::ZeroVector,FVector::ForwardVector,140,55,FVector(-50,0,0),10));
    TestFalse(TEXT("A sword target beyond tip plus enemy radius is safe"),ARogueHero::SwordHitsTarget(FVector::ZeroVector,FVector::ForwardVector,140,55,FVector(151,0,0),10));

    if (!GEngine) return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if (!World) return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine); Context.OwningGameInstance=Instance; World->SetGameInstance(Instance);
    ON_SCOPE_EXIT { World->EndPlay(EEndPlayReason::Quit); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if (!World->SetGameMode(FURL())) return false;
    ARogueGameMode* Mode=World->GetAuthGameMode<ARogueGameMode>();
    ARogueHero* Hero=World->SpawnActor<ARogueHero>();
    ARogueArena* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL()); World->BeginPlay();
    if (!Mode || !Hero || !Arena) return false;
    // Uninitialized transient subsystem: no profile slot, no load or save operations.
    URogueProgression* Profile=NewObject<URogueProgression>(Instance); Mode->Progression=Profile; Mode->Hero=Hero;
    Mode->Phase=ERoguePhase::Preparation; Profile->SelectCharacter(TEXT("FallenHoplite")); Mode->StartRun(); Mode->LootChance=0;
    Arena->SetSanctuary(true);
    TestFalse(TEXT("The fixture cannot write a human profile"),Profile->IsPersistentProfile());
    auto Reset=[&](FName Character=FName(TEXT("FallenHoplite")),FName Talent=NAME_None)
    {
        for(TActorIterator<ARogueProjectile> It(World);It;++It) if(!It->IsActorBeingDestroyed())It->Destroy();
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();
        Mode->Enemies.Reset(); Mode->Phase=ERoguePhase::Preparation; Mode->bVictoryPending=false;
        Profile->SelectCharacter(Character);
        Profile->TalentRanks.Init(0,URogueProgression::GetTalents().Num());
        if(!Talent.IsNone())
        {
            const int32 Index=URogueProgression::FindTalentIndex(Talent);
            if(Index>=0)Profile->TalentRanks[Index]=1;
            else AddError(FString::Printf(TEXT("Missing tested talent %s"),*Talent.ToString()));
        }
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
        Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num()); Mode->Divinity->Reset();
        Hero->ResetForRun(); Hero->Stats=FRogueStats(); Hero->Stats.Damage=100;Hero->Stats.CritChance=0;
        Hero->SetActorLocation(FVector::ZeroVector); Hero->SetMoveInput(FVector2D::ZeroVector);
        Hero->SetManualAim(false,FVector::ForwardVector);Hero->AttackDirection=FVector::ForwardVector;
        Hero->Health=Hero->Stats.MaxHealth;Hero->UpdateDodgeDisplay(); Mode->Phase=ERoguePhase::Playing;
        Mode->RunReport->BeginRun(Mode);
    };
    auto EnemyAt=[&](FVector Position)
    {
        ARogueEnemy* Enemy=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);
        Enemy->Initialize(0,1.f);Enemy->Health=Enemy->MaxHealth=1000;Enemy->SetActorTickEnabled(false);
        Mode->Enemies.Add(Enemy);return Enemy;
    };

    Reset(); Hero->Stamina=0; Hero->TryDodge();
    TestEqual(TEXT("Derived stamina is never an independent dodge gate"),Hero->GetDodgeCharges(),1);
    TestTrue(TEXT("One spend shows half of the two-charge display"),FMath::IsNearlyEqual(Hero->Stamina,50.f));
    Hero->TryDodge();TestEqual(TEXT("An active dodge cannot spend another charge"),Hero->GetDodgeCharges(),1);
    Hero->Tick(.2f);Hero->TryDodge();
    TestEqual(TEXT("The second charge is available immediately after the first dodge finishes"),Hero->GetDodgeCharges(),0);
    const float Remaining=Hero->GetDodgeRechargeRemaining();
    Hero->Tick(Remaining-.01f);TestEqual(TEXT("The first sequential charge is not restored early"),Hero->GetDodgeCharges(),0);
    Hero->Tick(.02f);TestEqual(TEXT("Only one charge returns after the first recovery period"),Hero->GetDodgeCharges(),1);
    TestTrue(TEXT("The second spent charge still needs its own full recovery"),Hero->GetDodgeRechargeRemaining()>4.9f);
    const float PausedProgress=Hero->GetDodgeRechargeProgress();Mode->Phase=ERoguePhase::ChoosingBoon;Hero->Tick(20);
    TestEqual(TEXT("Choice menus freeze charge recovery"),Hero->GetDodgeRechargeProgress(),PausedProgress);
    Mode->Phase=ERoguePhase::Playing;Hero->Tick(5);
    TestTrue(TEXT("Two periods restore exactly two charges and a full display"),Hero->GetDodgeCharges()==2&&FMath::IsNearlyEqual(Hero->Stamina,100.f));
    Hero->Stats.MaxStamina=125;Hero->Stats.DodgeCostMultiplier=.8f;Hero->Stats.CooldownMultiplier=.75f;
    TestTrue(TEXT("Stamina, old cost reduction and cooldown multiply charge recovery coherently"),FMath::IsNearlyEqual(Hero->GetDodgeRechargeDuration(),2.4f,.001f));
    Hero->TryDodge();Hero->Tick(.6f);const float Fraction=Hero->GetDodgeRechargeProgress();Hero->Stats.MaxStamina=250;
    TestTrue(TEXT("Changing recovery stats preserves earned progress"),FMath::IsNearlyEqual(Hero->GetDodgeRechargeProgress(),Fraction)&&FMath::IsNearlyEqual(Hero->GetDodgeRechargeRemaining(),(1-Fraction)*1.2f,.001f));
    Hero->ResetForRun();TestEqual(TEXT("Run reset restores both charges"),Hero->GetDodgeCharges(),2);

    Reset();Hero->SetMoveInput(FVector2D(0,1));Hero->Tick(.1f);
    TestTrue(TEXT("Actual normal movement applies the central ten-percent reduction"),FMath::IsNearlyEqual(Hero->GetActorLocation().Y,37.8f,.01f));
    Reset();ARogueEnemy* Left=EnemyAt(FVector(-70,0,0));ARogueEnemy* Right=EnemyAt(FVector(130,0,0));
    Hero->SetManualAim(true,FVector(500,0,0));Hero->SetMoveInput(FVector2D(0,1));Hero->BeginWeaponAttack();
    TestTrue(TEXT("Cursor aim selects the requested direction instead of the nearer enemy"),Hero->AttackDirection.Equals(FVector::ForwardVector,.001));
    Hero->Tick(Hero->AttackWindupRemaining+.001f);
    TestTrue(TEXT("Keyboard movement stays independent while a manually aimed strike releases"),Hero->GetActorLocation().Y>0);
    TestTrue(TEXT("A manual spear hits only its aimed side"),Left->Health==1000&&Right->Health<1000);
    const FVector SavedAim=Hero->GetAimDirection();Mode->Phase=ERoguePhase::Paused;Hero->Tick(10);
    TestTrue(TEXT("Opening a menu preserves manual mode and aim"),Hero->IsManualAimEnabled()&&Hero->GetAimDirection().Equals(SavedAim,.001));
    Mode->Phase=ERoguePhase::Playing;Hero->SetManualAim(false,FVector::ZeroVector);
    TestFalse(TEXT("Manual aiming can return to automatic selection"),Hero->IsManualAimEnabled());

    Reset(TEXT("StyxWolf"));TestTrue(TEXT("The wolf selects its own physical sword and lunge"),Hero->GetActiveWeapon()==ERogueWeapon::Sword&&!Hero->IsMagicalPrimary()&&Hero->bWolfLunge);
    ARogueEnemy* Center=EnemyAt(FVector(90,0,0));ARogueEnemy* Arc=EnemyAt(FVector(80,90,0));ARogueEnemy* Rear=EnemyAt(FVector(-90,0,0));
    Mode->Enemies.Add(Center);Hero->SetManualAim(true,FVector(500,0,0));Hero->VolleyCount=3;Hero->FireWeapon();
    TestTrue(TEXT("The fourth sword release applies Exile's Fang once per victim across the real arc"),
        FMath::IsNearlyEqual(Center->Health,874.f,.001f)&&FMath::IsNearlyEqual(Arc->Health,874.f,.001f)&&Rear->Health==1000&&Hero->GetLastMeleeHitCount()==2);
    const FRogueDamageEntry* SwordDamage=Mode->RunReport->GetSummary().Damage.FindByPredicate([](const FRogueDamageEntry& D){return D.SourceId==TEXT("Weapon.Sword");});
    TestTrue(TEXT("Sword impacts use the sword report source and actual total damage"),SwordDamage&&FMath::IsNearlyEqual(SwordDamage->Damage,252.0,.01));
    Reset(TEXT("StyxWolf"),TEXT("StyxWolf.LonePredator"));Center=EnemyAt(FVector(100,0,0));
    TestTrue(TEXT("The preserved keystone ID no longer grants the replaced solitary damage bonus"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,90.f,.001f));
    const auto BaseSweep=ARogueHero::GetMeleeProfile(Hero->GetCombatStats(),1.f,ERogueWeapon::Sword);
    TestTrue(TEXT("Colossus Fang widens the actual sword arc by twenty degrees per side"),FMath::IsNearlyEqual(Hero->GetCurrentMeleeProfile().HalfAngleDegrees,FMath::Min(89.f,BaseSweep.HalfAngleDegrees+20.f)));
    EnemyAt(FVector(200,0,0));TestTrue(TEXT("Extra close foes do not remove Colossus Fang's sweep"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,90.f,.001f));
    Reset(TEXT("StyxWolf"),TEXT("StyxWolf.BloodMoon"));Center=EnemyAt(FVector(100,0,0));Hero->VolleyCount=4;Hero->FireWeapon();
    const float BeforeBleed=Center->Health;TestTrue(TEXT("Fifth sword strike actually applies Blood Moon bleed"),Center->IsBleeding());Center->Tick(.5f);
    TestTrue(TEXT("Blood Moon deals its expected half-second damage without a duplicate direct impact"),FMath::IsNearlyEqual(BeforeBleed-Center->Health,13.5f,.01f));
    Reset(TEXT("StyxWolf"),TEXT("StyxWolf.MoonlitReprisal"));Hero->TryDodge();
    TestTrue(TEXT("Wolf dodge arms a sixty-percent sword reprisal"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,144.f,.001f));Hero->FireWeapon();
    TestTrue(TEXT("The reprisal is consumed by one release"),FMath::IsNearlyEqual(Hero->GetCombatStats().Damage,90.f,.001f));
    Reset(TEXT("StyxWolf"),TEXT("StyxWolf.Gravehide"));Hero->ReceiveDamage(20);Hero->InvulnerabilityRemaining=0;Hero->ReceiveDamage(20);
    TestTrue(TEXT("Gravehide protects subsequent hits, not the triggering hit"),FMath::IsNearlyEqual(Hero->Health,65.f));
    Hero->Tick(2.1f);Hero->InvulnerabilityRemaining=0;Hero->ReceiveDamage(20);
    TestTrue(TEXT("Expired Gravehide cannot retrigger during its six-second recovery"),FMath::IsNearlyEqual(Hero->Health,45.f)&&Hero->GravehideRemaining<=0);
    Reset(TEXT("StyxWolf"),TEXT("StyxWolf.LastOfThePack"));const float HealthyInterval=Hero->GetCombatStats().AttackInterval;Hero->Health=39;
    TestTrue(TEXT("Last of the Pack accelerates the sword only below forty percent health"),FMath::IsNearlyEqual(Hero->GetCombatStats().AttackInterval,HealthyInterval/1.3f,.00001f));
    Reset(TEXT("StyxWolf"),TEXT("StyxWolf.RiverRunner"));Hero->RefreshStats();
    TestTrue(TEXT("River Runner's passive reduction is aggregated once"),FMath::IsNearlyEqual(Hero->GetDodgeRechargeDuration(),3.5f,.001f));

    Reset();const int32 WardIndex=URogueDivinity::FindPower(TEXT("RimeWard"));Mode->BoonRanks[WardIndex]=1;
    const float WardDelay=Mode->Divinity->GetRimeWardRechargeDuration();TestTrue(TEXT("Ward begins with a delay longer than the old four-second reduction"),WardDelay>7.f);
    Mode->Divinity->Tick(WardDelay+.01f);TestTrue(TEXT("An unharmed hero earns one complete shield"),Mode->Divinity->IsRimeWardReady());
    Hero->ReceiveDamage(500,TEXT("Test.WardFirst"));TestEqual(TEXT("Rime Ward absorbs even a lethal full hit"),Hero->Health,100.f);
    TestFalse(TEXT("The absorbed hit consumes the ward immediately"),Mode->Divinity->IsRimeWardReady());
    Hero->ReceiveDamage(10,TEXT("Test.WardSecond"));TestEqual(TEXT("A second hit in the same frame is not absorbed"),Hero->Health,90.f);
    Mode->Phase=ERoguePhase::Paused;Mode->Divinity->Tick(30);TestFalse(TEXT("Paused time cannot recharge the consumed ward"),Mode->Divinity->IsRimeWardReady());
    Mode->Phase=ERoguePhase::Playing;Mode->Divinity->Tick(WardDelay-.01f);TestFalse(TEXT("A hit restarts the full safe interval"),Mode->Divinity->IsRimeWardReady());
    Mode->Divinity->Tick(.02f);TestTrue(TEXT("The single-hit ward can recharge after another full safe interval"),Mode->Divinity->IsRimeWardReady());
    Reset();Hero->Health=50;Hero->Heal(20);TestTrue(TEXT("Recurrent combat healing is reduced to sixty-five percent"),FMath::IsNearlyEqual(Hero->Health,63.f));
    Hero->Heal(-20);TestTrue(TEXT("Negative healing cannot injure the hero"),FMath::IsNearlyEqual(Hero->Health,63.f));
    Hero->Health=0;Hero->Heal(100);TestEqual(TEXT("Combat healing cannot resurrect a dead hero"),Hero->Health,0.f);

    const int32 SilverIndex=URogueDivinity::FindPower(TEXT("SilverVolley"));
    if(!TestTrue(TEXT("Silver Volley exists for real acquisition tests"),SilverIndex!=INDEX_NONE)) return false;
    for(const FName Character:{FName(TEXT("FallenHoplite")),FName(TEXT("StyxWolf"))})
    {
        Reset(Character);Hero->RefreshStats();
        const float BaseCycle=Hero->GetCombatStats().AttackInterval;
        TestEqual(TEXT("Starter melee begins with one attack per cycle"),Hero->Stats.ProjectileCount,1);
        ARogueEnemy* CadenceTarget=EnemyAt(FVector(100,0,0));CadenceTarget->Health=CadenceTarget->MaxHealth=100000.f;
        Mode->Enemies.Add(CadenceTarget); // One strike must still damage a duplicate registry entry only once.
        for(int32 Rank=0;Rank<=3;++Rank)
        {
            if(Rank>0)
            {
                Mode->Phase=ERoguePhase::ChoosingBoon;
                Mode->BoonChoices={SilverIndex};Mode->BoonChoiceRarities={ERogueRarity::Common};
                Mode->ChooseBoon(0);
                TestTrue(TEXT("Choosing the real Common offer acquires exactly one rank and resumes play"),
                    Mode->BoonRank(SilverIndex)==Rank&&Mode->Phase==ERoguePhase::Playing&&Mode->BoonChoices.IsEmpty());
            }
            const int32 Total=1+Rank;
            TestEqual(TEXT("Common Silver Volley progresses total attacks 1, 2, 3, 4"),Hero->Stats.ProjectileCount,Total);
            const float Interval=Hero->GetCombatStats().AttackInterval;
            TestTrue(TEXT("Each acquisition divides the original cycle by the total, never the previous period"),
                FMath::IsNearlyEqual(Interval,BaseCycle/Total,.00001f));
            for(int32 Refresh=0;Refresh<5;++Refresh)Hero->RefreshStats();
            TestTrue(TEXT("Repeated stat refresh cannot re-add Silver Volley or divide cadence twice"),
                Hero->Stats.ProjectileCount==Total&&FMath::IsNearlyEqual(Hero->GetCombatStats().AttackInterval,Interval,.00001f));

            Hero->ResetForRun();Hero->SetManualAim(true,CadenceTarget->GetActorLocation());
            Mode->RunReport->BeginRun(Mode);
            constexpr float TickStep=1.f/120.f;
            TArray<float> Releases;float Elapsed=0.f;bool bOneReleasePerTick=true;
            const int32 RequiredReleases=Total+2;
            for(int32 Frame=0;Frame<1200&&Releases.Num()<RequiredReleases;++Frame)
            {
                const int32 Before=Hero->GetReleasedMeleeStrikeCount();Hero->Tick(TickStep);Elapsed+=TickStep;
                const int32 Released=Hero->GetReleasedMeleeStrikeCount()-Before;
                bOneReleasePerTick&=Released>=0&&Released<=1;
                if(Released>0)Releases.Add(Elapsed);
            }
            TestEqual(TEXT("The real attack tick releases a complete measured melee cycle"),Releases.Num(),RequiredReleases);
            TestTrue(TEXT("Extra attacks never create duplicate same-tick melee bursts"),bOneReleasePerTick&&Hero->GetPendingMeleeFollowups()==0);
            for(int32 I=1;I<Releases.Num();++I)
                TestTrue(TEXT("Successive real strikes are evenly spaced at base-cycle / total within one simulation frame"),
                    FMath::Abs((Releases[I]-Releases[I-1])-Interval)<=TickStep+.0005f);
            if(Releases.Num()>Total)
                TestTrue(TEXT("A complete set of N separately released attacks spans the original cycle"),
                    FMath::Abs((Releases[Total]-Releases[0])-BaseCycle)<=TickStep*Total+.001f);
            const FName Source=URogueRunReport::WeaponSource(Hero->GetActiveWeapon());
            const FRogueDamageEntry* Recorded=Mode->RunReport->GetSummary().Damage.FindByPredicate(
                [Source](const FRogueDamageEntry& Entry){return Entry.SourceId==Source;});
            TestTrue(TEXT("Each timed strike records exactly one real hit, despite duplicate target registration"),
                Recorded&&Recorded->Hits==RequiredReleases&&Hero->GetLastMeleeHitCount()==1);
        }
    }
    return true;
}

#endif
