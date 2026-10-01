#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueProgression.h"
#include "RoguePowerEvolution.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueGroundEvolutionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;ARogueArena* Arena=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        Hero=World->SpawnActor<ARogueHero>();Arena=World->SpawnActor<ARogueArena>();World->InitializeActorsForPlay(FURL());World->BeginPlay();
        Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->LootChance=Mode->EliteLootChance=Mode->HeartDropChance=Mode->MagnetDropChance=0.f;Arena->SetSanctuary(true);Reset();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();Mode->Enemies.Reset();
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())It->Destroy();
        Mode->Phase=ERoguePhase::Preparation;Mode->Divinity->Reset();Mode->Summons->Reset();
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Level=1;Mode->Kills=0;Mode->bVictoryPending=false;Mode->Boss=nullptr;
        Hero->Stats=FRogueStats();Hero->Health=100;Hero->SetActorLocation(FVector::ZeroVector);Hero->SetMoveInput(FVector2D::ZeroVector);Hero->SetManualAim(true,FVector(100,0,0));
        Mode->Phase=ERoguePhase::Playing;Mode->RunReport->BeginRun(Mode);
    }
    void Power(FName Id){const int32 I=URogueDivinity::FindPower(Id);check(I!=INDEX_NONE);Mode->BoonRanks[I]=1;}
    void Evolution(FName Parent,const TCHAR* Key){Power(RoguePowerEvolution::MakeId(Parent,Key));}
    ARogueEnemy* Enemy(FVector Position)
    {auto* E=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);E->Initialize(0,1);E->Health=E->MaxHealth=10000;E->SetActorTickEnabled(false);Mode->Enemies.Add(E);return E;}
    double Damage(FName Source) const
    {const auto* Row=Mode->RunReport->GetSummary().Damage.FindByPredicate([Source](const FRogueDamageEntry& E){return E.SourceId==Source;});return Row?Row->Damage:0.;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueGroundEvolutionTest,"ProjectRogue.Evolution.GroundPanSummonRuntimeAndLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueGroundEvolutionTest::RunTest(const FString& Parameters)
{
    RogueGroundEvolutionTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    W.Evolution(TEXT("CinderTrail"),TEXT("BankedHeat"));
    TestFalse(TEXT("An orphan evolution cannot execute without its parent"),D->HasEvolution(TEXT("CinderTrail"),TEXT("BankedHeat")));

    W.Reset();W.Power(TEXT("EmberFan"));W.Evolution(TEXT("EmberFan"),TEXT("Flashover"));W.Evolution(TEXT("EmberFan"),TEXT("Backdraft"));
    auto* Target=W.Enemy(FVector(120,0,0));FRogueStatusPayload Burning;Burning.Effect=ERogueStatusEffect::Burning;Burning.Duration=3;Burning.DPS=1;Target->ApplyStatus(Burning,TEXT("Power.EmberFan"));
    const float FanDamage=150.f*D->DamageScale();D->TickMasteryPowers(.25f);
    TestTrue(TEXT("Flashover boosts a pre-existing burn hit by thirty-five percent"),FMath::IsNearlyEqual(10000.f-Target->Health,FanDamage*1.35f,.01f));
    W.Hero->SetActorLocation(FVector(-300,0,0));D->TickMasteryPowers(.36f);
    TestTrue(TEXT("Backdraft stays at its cast origin and Echoes fifty percent of the Flashover-boosted hit once"),FMath::IsNearlyEqual(10000.f-Target->Health,FanDamage*1.35f*1.5f,.01f));
    const float AfterEcho=Target->Health;D->TickMasteryPowers(.4f);TestEqual(TEXT("A cone echo cannot echo recursively"),Target->Health,AfterEcho);

    W.Reset();W.Power(TEXT("CinderTrail"));W.Evolution(TEXT("CinderTrail"),TEXT("BankedHeat"));W.Evolution(TEXT("CinderTrail"),TEXT("ClingingAsh"));
    Target=W.Enemy(FVector::ZeroVector);W.Mode->Enemies.Add(Target);D->TickMasteryPowers(.01f);const float CinderBase=D->GetCinderTrailProfile().DamagePerTick;
    TestTrue(TEXT("Duplicate registry entries do not duplicate the first cinder tick"),FMath::IsNearlyEqual(10000.f-Target->Health,CinderBase*1.15f,.01f));
    for(int32 I=0;I<5;++I)D->TickMasteryPowers(.5f);
    TestTrue(TEXT("Banked Heat reaches its capped fifty-percent bonus"),D->CinderExposure.FindRef(Target)==5.f);
    TestTrue(TEXT("Clinging Ash applies a real slow"),Target->GetSlowFraction()>=.2f);
    Target->SetActorLocation(FVector(300,0,0));D->TickMasteryPowers(.01f);TestFalse(TEXT("Leaving every patch immediately clears exposure"),D->CinderExposure.Contains(Target));
    Target->SetActorLocation(FVector::ZeroVector);const float BeforeReturn=Target->Health;D->TickMasteryPowers(.5f);
    TestTrue(TEXT("Returning to the fire starts at base damage again"),FMath::IsNearlyEqual(BeforeReturn-Target->Health,CinderBase*1.15f,.01f));
    const auto OldPatch=D->CinderPatches[0].Origin;const FVector Offset(2500,-1700,0);D->ApplyWorldOffset(Offset);
    TestTrue(TEXT("Cinder patches and movement anchor survive rebasing"),D->CinderPatches[0].Origin.Equals(OldPatch+Offset)&&D->CinderLastPosition.Equals(W.Hero->GetActorLocation()+Offset));
    D->Reset();TestTrue(TEXT("Run reset clears cinder exposure and delayed ground effects"),D->CinderExposure.IsEmpty()&&D->GroundPowers.IsEmpty());

    W.Reset();W.Power(TEXT("FaultLine"));W.Evolution(TEXT("FaultLine"),TEXT("Aftershock"));W.Evolution(TEXT("FaultLine"),TEXT("Fracture"));
    Target=W.Enemy(FVector(100,0,0));for(int32 I=0;I<20;++I)D->TickMasteryPowers(.1f);
    const float FaultDamage=63.f*D->DamageScale();
    TestTrue(TEXT("Fault Line strikes once per fissure and only one fifty-percent delayed Echo"),FMath::IsNearlyEqual(10000.f-Target->Health,FaultDamage*1.15f*(1.f+.5f),.02f));
    TestTrue(TEXT("Fracture marks its own damage source"),Target->IsHexed());
    TestTrue(TEXT("Aftershock damage is attributed to Fault Line"),FMath::IsNearlyEqual(W.Damage(TEXT("Power.FaultLine")),double(10000.f-Target->Health),.02));

    W.Reset();W.Power(TEXT("GraniteRing"));W.Evolution(TEXT("GraniteRing"),TEXT("ReturnWave"));W.Evolution(TEXT("GraniteRing"),TEXT("Resonance"));
    Target=W.Enemy(FVector(240,0,0));for(int32 I=0;I<23;++I)D->TickMasteryPowers(.1f);
    TestTrue(TEXT("A ring deals one outward and one half-damage inward hit"),FMath::IsNearlyEqual(10000.f-Target->Health,60.f*D->DamageScale()*1.5f*1.15f,.02f));
    TestTrue(TEXT("Resonance slows targets in the outer half"),Target->GetSlowFraction()>=.25f);

    W.Reset();W.Power(TEXT("FrozenSpikes"));W.Evolution(TEXT("FrozenSpikes"),TEXT("SecondEruption"));W.Evolution(TEXT("FrozenSpikes"),TEXT("Brittle"));
    Target=W.Enemy(FVector(100,0,0));FRogueStatusPayload Frost;Frost.Effect=ERogueStatusEffect::Frost;Frost.Duration=3;Frost.Magnitude=.2f;Target->ApplyStatus(Frost,TEXT("Power.FrozenSpikes"));
    for(int32 I=0;I<12;++I)D->TickMasteryPowers(.1f);
    TestTrue(TEXT("Brittle Ice boosts the originating hit by twenty-five percent and Second Eruption Echoes half of that hit"),FMath::IsNearlyEqual(10000.f-Target->Health,150.f*D->DamageScale()*1.25f*1.5f,.02f));
    W.Reset();W.Power(TEXT("FrozenSpikes"));W.Evolution(TEXT("FrozenSpikes"),TEXT("Brittle"));Target=W.Enemy(FVector(100,0,0));Target->ApplySlow(.2f,2.f);D->TickMasteryPowers(.5f);
    TestTrue(TEXT("A compatible ordinary slow enables Brittle Ice's twenty-five-percent bonus"),FMath::IsNearlyEqual(10000.f-Target->Health,150.f*D->DamageScale()*1.25f,.02f));

    for(const FName Id:{FName(TEXT("EmberFan")),FName(TEXT("FrozenSpikes"))})
    {
        const bool Fire=Id==TEXT("EmberFan");
        W.Reset();W.Power(Id);W.Evolution(Id,Fire?TEXT("Flashover"):TEXT("Brittle"));W.Evolution(Id,Fire?TEXT("Backdraft"):TEXT("SecondEruption"));
        W.Hero->Stats.IndependentPowerDamageBonus=.25f;W.Hero->Stats.EchoDamageBonus=.08f;W.Hero->Stats.bPowerEcho=true;
        const auto OriginalResistances=W.Mode->EnemyArchetypes[0].TypeResistances;
        W.Mode->EnemyArchetypes[0].TypeResistances.Fire=.25f;W.Mode->EnemyArchetypes[0].TypeResistances.Ice=.2f;
        auto* Boosted=W.Enemy(FVector(120,0,0));auto* Unboosted=W.Enemy(FVector(120,20,0));
        W.Mode->EnemyArchetypes[0].TypeResistances=OriginalResistances;
        FRogueStatusPayload Existing;Existing.Effect=Fire?ERogueStatusEffect::Burning:ERogueStatusEffect::Frost;Existing.Duration=3.f;Existing.DPS=1.f;Existing.Magnitude=.2f;
        Boosted->ApplyStatus(Existing,URogueRunReport::PowerSource(Id));
        // A duplicated registry entry must not create another originating hit.
        W.Mode->Enemies.Add(Boosted);
        const float RootDamage=150.f*D->DamageScale()*1.25f*(Fire?.75f:.8f),ConditionalBonus=Fire?1.35f:1.25f;
        D->TickMasteryPowers(Fire?.25f:.5f);
        TestTrue(TEXT("Mixed ground targets capture their own original conditional bonus and apply power scaling and resistance once"),
            FMath::IsNearlyEqual(10000.f-Boosted->Health,RootDamage*ConditionalBonus,.02f)&&FMath::IsNearlyEqual(10000.f-Unboosted->Health,RootDamage,.02f));
        TestTrue(TEXT("The unboosted root hit applies its status before the Echo"),Unboosted->GetStatusRemaining(Existing.Effect)>0.f);
        W.Hero->SetActorLocation(FVector(-300,0,0));Boosted->Tick(3.1f);Boosted->SetActorLocation(FVector(120,0,0));
        TestEqual(TEXT("The boosted target loses its original status before the Echo"),Boosted->GetStatusRemaining(Existing.Effect),0.f);
        const float BoostedBeforeEcho=Boosted->Health,UnboostedBeforeEcho=Unboosted->Health;
        // Finish every originating front or eruption before introducing an Echo-only target.
        // The first captured repeat is still pending at these points.
        D->TickMasteryPowers(Fire?.26f:.3f);
        auto* LateTarget=W.Enemy(FVector(120,-20,0));
        W.Hero->Stats.IndependentPowerDamageBonus=1.f;W.Hero->Stats.EchoDamageBonus=.4f;
        D->TickMasteryPowers(.12f);
        TestTrue(TEXT("Ground Echoes preserve each originating hit and its captured fifty-eight-percent multiplier despite later status and stat changes"),
            FMath::IsNearlyEqual(BoostedBeforeEcho-Boosted->Health,RootDamage*ConditionalBonus*.58f,.02f)&&FMath::IsNearlyEqual(UnboostedBeforeEcho-Unboosted->Health,RootDamage*.58f,.02f));
        TestEqual(TEXT("A ground Echo does not reapply the expired root status"),Boosted->GetStatusRemaining(Existing.Effect),0.f);
        TestEqual(TEXT("A ground Echo cannot damage a target missed by the originating hit"),LateTarget->Health,10000.f);
        TestTrue(TEXT("Specialized ground Echoes suppress a second universal Echo"),D->PowerEchoEvents.IsEmpty());
        const float AfterBoostedEcho=Boosted->Health,AfterUnboostedEcho=Unboosted->Health;D->TickMasteryPowers(.5f);
        TestTrue(TEXT("Captured ground hits cannot Echo recursively"),Boosted->Health==AfterBoostedEcho&&Unboosted->Health==AfterUnboostedEcho);
    }

    W.Reset();W.Power(TEXT("PestilentBloom"));W.Evolution(TEXT("PestilentBloom"),TEXT("Contagion"));W.Evolution(TEXT("PestilentBloom"),TEXT("Wither"));
    Target=W.Enemy(FVector(250,0,0));D->TickMasteryPowers(.36f);TestTrue(TEXT("Wither slows enemies struck inside the rooted living bloom"),Target->GetSlowFraction()>=.2f);
    TArray<ARogueEnemy*> Outside;for(int32 I=0;I<5;++I)Outside.Add(W.Enemy(FVector(330,I*3,0)));
    Target->TakeHit(20000,false,0,false,TEXT("Power.PestilentBloom"));int32 Decayed=0;for(auto* E:Outside)Decayed+=E->GetStatusRemaining(ERogueStatusEffect::Decay)>0.f?1:0;
    TestEqual(TEXT("A real bloom death spreads to at most three nearby enemies"),Decayed,3);
    D->OnGroundEvolutionKilled(FVector(250,0,0));Decayed=0;for(auto* E:Outside)Decayed+=E->GetStatusRemaining(ERogueStatusEffect::Decay)>0.f?1:0;
    TestEqual(TEXT("All blooms share the same contagion cooldown"),Decayed,3);

    W.Reset();W.Power(TEXT("BirdSwarm"));W.Evolution(TEXT("BirdSwarm"),TEXT("Harrier"));W.Evolution(TEXT("BirdSwarm"),TEXT("Hamstring"));Target=W.Enemy(FVector(120,0,0));
    for(int32 I=0;I<3;++I)D->TickPan(1.f);
    TestTrue(TEXT("Every third bird pulse changes damage without extra per-bird hits"),FMath::IsNearlyEqual(10000.f-Target->Health,12.f*D->DamageScale()*3.9f*1.15f,.02f)&&Target->GetSlowFraction()>=.2f);

    W.Reset();W.Power(TEXT("Thornlash"));W.Evolution(TEXT("Thornlash"),TEXT("Branching"));W.Evolution(TEXT("Thornlash"),TEXT("Barbs"));Target=W.Enemy(FVector(180,0,0));
    W.Enemy(FVector(-140,0,0));W.Enemy(FVector(0,-140,0));
    auto* Branch=W.Enemy(FVector(230,70,0));Branch->CollisionRadius=1.f;D->TickPan(.45f);
    TestTrue(TEXT("Barbs apply attributed bleeding on a real vine hit"),Target->IsBleeding());
    TestTrue(TEXT("Branching reaches a distinct victim beyond the primary segments"),Branch->Health<10000.f);

    W.Reset();W.Power(TEXT("StoneWard"));W.Evolution(TEXT("StoneWard"),TEXT("ChargedImpact"));W.Evolution(TEXT("StoneWard"),TEXT("Shards"));D->TickPan(0.f);
    Target=W.Enemy(D->OrbitStones[0].Position);auto* Shard=W.Enemy(Target->GetActorLocation()+FVector(60,0,0));
    D->OrbitStones[0].EvolutionHitCount=2;D->TickPan(0.f);
    TestTrue(TEXT("Charged rock hits have increased damage and real slow"),FMath::IsNearlyEqual(10000.f-Target->Health,37.5f*D->DamageScale()*1.9f,.02f)&&Target->GetSlowFraction()>=.3f);
    TestTrue(TEXT("A rock sends one bounded shard to a nearby target"),Shard->Health<10000.f);

    // Summon effects execute on the actual ally attack/receive-damage paths.
    auto* Ally=W.World->SpawnActor<ARogueSummon>();FRogueSummonRequest Request;Request.Damage=20;Request.MaxHealth=100;Request.Duration=30;Request.AttackRange=100;
    W.Reset();W.Power(TEXT("AsphodelLegion"));W.Evolution(TEXT("AsphodelLegion"),TEXT("ShieldWall"));W.Evolution(TEXT("AsphodelLegion"),TEXT("Cleave"));
    Request.SourceId=TEXT("AsphodelLegion");Request.Kind=ERogueSummonKind::SkeletonWarrior;Ally->Activate(Request,W.Mode,0);Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;
    Target=W.Enemy(FVector(60,0,0));Branch=W.Enemy(FVector(55,75,0));Ally->Target=Target;Ally->ReleaseAttack();Ally->ReleaseAttack();Ally->ReleaseAttack();
    TestTrue(TEXT("The third legion attack cleaves an additional target outside its cone"),Branch->Health<10000.f);
    Ally->ReceiveDamage(40);TestEqual(TEXT("Shield Wall mitigates actual incoming damage near the hero"),Ally->Health,74.f);
    Ally->SetActorLocation(FVector(300,0,0));Ally->ReceiveDamage(40);TestEqual(TEXT("Shield Wall stops protecting a distant warrior"),Ally->Health,34.f);

    W.Reset();W.Power(TEXT("ShadesOfStyx"));W.Evolution(TEXT("ShadesOfStyx"),TEXT("Haunting"));W.Evolution(TEXT("ShadesOfStyx"),TEXT("SoulChill"));
    Request.SourceId=TEXT("ShadesOfStyx");Request.Kind=ERogueSummonKind::Ghost;Request.bMagical=true;Ally->Activate(Request,W.Mode,0);Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;Target=W.Enemy(FVector(60,0,0));Ally->Target=Target;Ally->ReleaseAttack();
    TestTrue(TEXT("Haunting and Soul Chill add their two twenty-percent vulnerabilities after resistance"),FMath::IsNearlyEqual(10000.f-Target->Health,Request.Damage*(1.f+.2f+.2f)*(1.f-Target->GetResistance(ERogueDamageType::Magic)),.01f));
    TestTrue(TEXT("Soul Chill slows the ghost's actual target"),Target->GetSlowFraction()>=.25f);

    for(FName Parent:{FName(TEXT("SoulHarvest")),FName(TEXT("ProcessionOfStyx"))})
    {
        W.Reset();W.Power(Parent);W.Evolution(Parent,Parent==TEXT("SoulHarvest")?TEXT("HarvestEcho"):TEXT("HauntingEcho"));
        W.Evolution(Parent,Parent==TEXT("SoulHarvest")?TEXT("SoulRend"):TEXT("GraveChill"));Request.SourceId=Parent;Request.Kind=ERogueSummonKind::Ghost;
        Ally->Activate(Request,W.Mode,0);Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;Target=W.Enemy(FVector(60,0,0));Ally->Target=Target;
        Ally->ReleaseAttack();Ally->ReleaseAttack();Ally->ReleaseAttack();const float Before=Target->Health;
        W.Mode->Phase=ERoguePhase::Paused;Ally->Tick(1.f);TestEqual(TEXT("Pause freezes queued summon echoes"),Target->Health,Before);W.Mode->Phase=ERoguePhase::Playing;
        Ally->TickEvolutionEcho(.2f);TestTrue(TEXT("The third ghost attack produces one full-damage delayed echo"),Target->Health<Before);
        const float After=Target->Health;Ally->TickEvolutionEcho(1.f);TestEqual(TEXT("A ghost echo cannot schedule itself again"),Target->Health,After);
        if(Parent==TEXT("SoulHarvest"))TestTrue(TEXT("Soul Rend applies real summon bleeding"),Target->IsBleeding());else TestTrue(TEXT("Grave Chill affects the actual target"),Target->GetSlowFraction()>=.3f);
    }
    W.Reset();W.Power(TEXT("GraveCaptain"));W.Evolution(TEXT("GraveCaptain"),TEXT("CommandingBlow"));W.Evolution(TEXT("GraveCaptain"),TEXT("CrushingBlow"));
    Request.SourceId=TEXT("GraveCaptain");Request.Kind=ERogueSummonKind::GraveCaptain;Request.bMagical=false;Ally->Activate(Request,W.Mode,0);Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;Target=W.Enemy(FVector(60,0,0));Ally->Target=Target;
    Ally->ReleaseAttack();Ally->ReleaseAttack();Ally->ReleaseAttack();TestTrue(TEXT("Captain third blows apply their multiplier once and slow targets"),FMath::IsNearlyEqual(10000.f-Target->Health,96.f,.01f)&&Target->GetSlowFraction()>=.3f);

    W.Reset();W.Power(TEXT("ArmyOfForgotten"));W.Evolution(TEXT("ArmyOfForgotten"),TEXT("VeteranCleave"));W.Evolution(TEXT("ArmyOfForgotten"),TEXT("LastStand"));
    Request.SourceId=TEXT("ArmyOfForgotten");Request.Kind=ERogueSummonKind::SkeletonWarrior;Ally->Activate(Request,W.Mode,0);Ally->Health=30;Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;
    Target=W.Enemy(FVector(60,0,0));Branch=W.Enemy(FVector(55,75,0));Ally->Target=Target;Ally->ReleaseAttack();Ally->ReleaseAttack();Ally->ReleaseAttack();
    TestTrue(TEXT("Last Stand boosts wounded veterans without stacking on each hit"),FMath::IsNearlyEqual(10000.f-Target->Health,96.f,.01f));
    TestTrue(TEXT("Veteran cleave reaches an additional victim on its third attack"),FMath::IsNearlyEqual(10000.f-Branch->Health,28.8f,.02f));

    W.Reset();W.Power(TEXT("AlphaPack"));W.Evolution(TEXT("AlphaPack"),TEXT("PackTactics"));W.Evolution(TEXT("AlphaPack"),TEXT("Hamstring"));
    Request.SourceId=TEXT("AlphaPack");Request.Kind=ERogueSummonKind::AlphaWolf;Ally->Activate(Request,W.Mode,0);Ally->SetActorLocation(FVector::ZeroVector);Ally->AttackAim=FVector::ForwardVector;
    W.Mode->Summons->SummonBurst(Request,1);for(ARogueSummon* Wolf:W.Mode->Summons->GetPool())if(IsValid(Wolf)&&Wolf->IsActive())Wolf->SetActorLocation(FVector(0,90,0));
    Target=W.Enemy(FVector(60,0,0));Ally->Target=Target;Ally->ReleaseAttack();
    TestTrue(TEXT("Nearby packmates enable one twenty-percent bite bonus and Hamstring adds ten-percent vulnerability"),FMath::IsNearlyEqual(10000.f-Target->Health,Request.Damage*1.2f*1.1f,.01f)&&Target->GetSlowFraction()>=.25f);

    W.Reset();W.Power(TEXT("OssuaryArchers"));W.Evolution(TEXT("OssuaryArchers"),TEXT("BarbedArrow"));W.Evolution(TEXT("OssuaryArchers"),TEXT("Crossfire"));
    Request.SourceId=TEXT("OssuaryArchers");Request.Kind=ERogueSummonKind::SkeletonArcher;Request.AttackRange=300;Ally->Activate(Request,W.Mode,0);Ally->SetActorLocation(FVector::ZeroVector);Target=W.Enemy(FVector(60,0,0));Ally->Target=Target;
    Ally->ReleaseAttack();Ally->ReleaseAttack();Ally->ReleaseAttack();Ally->TickEvolutionEcho(.2f);
    int32 Arrows=0;for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(!It->IsActorBeingDestroyed()){++Arrows;It->Tick(.1f);}
    TestEqual(TEXT("Three archer attacks produce exactly one additional arrow"),Arrows,4);
    TestTrue(TEXT("Bone arrows retain real projectile hits and attributed bleeding"),Target->Health<10000.f&&Target->IsBleeding());
    Ally->EvolutionEchoRemaining=.2f;Ally->EvolutionEchoTarget=Target;Ally->Deactivate();Ally->Activate(Request,W.Mode,0);
    TestTrue(TEXT("Reusing a pooled ally clears attack counts and pending echoes"),Ally->EvolutionAttackCount==0&&Ally->EvolutionEchoRemaining==0.f&&!Ally->EvolutionEchoTarget.IsValid());
    Ally->Destroy();return true;
}
#endif
