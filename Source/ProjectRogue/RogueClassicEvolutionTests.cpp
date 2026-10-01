#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerEvolution.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "RogueCombatTypes.h"
#include "RogueDamage.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueClassicEvolutionTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        FWorldContext& C=GEngine->CreateNewWorldContext(EWorldType::Game);C.SetCurrentWorld(World);
        UGameInstance* GI=NewObject<UGameInstance>(GEngine);C.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->Progression->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();
        Mode->Hero->SetActorLocation(FVector::ZeroVector);Mode->Enemies.Reset();Mode->Hero->Stats.Damage=18.f;Mode->Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();
        Mode->Hero->Stats.AreaMultiplier=1.f;Mode->Hero->Stats.CooldownMultiplier=1.f;
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Give(FName Id,int Rank=1){const int32 I=URogueDivinity::FindPower(Id);if(I>=0){Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=ERogueRarity::Common;}}
    void Upgrade(FName Parent,const TCHAR* Key){Give(Parent);Give(RoguePowerEvolution::MakeId(Parent,Key));}
    ARogueEnemy* Enemy(FVector P)
    {
        auto* E=World->SpawnActor<ARogueEnemy>();E->SetActorLocation(P);E->Health=E->MaxHealth=10000.f;E->CollisionRadius=10.f;Mode->Enemies.AddUnique(E);return E;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueClassicEvolutionTest,"ProjectRogue.PowerEvolution.ClassicEffectsBoundsPauseRebaseAndScaling",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueClassicEvolutionTest::RunTest(const FString& Parameters)
{
    using namespace RogueClassicEvolutionTests;
    FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();auto* E=W.Enemy(FVector(100,0,0));
    W.Upgrade(TEXT("StaticField"),TEXT("Echo"));
    for(int I=0;I<3;++I)D->Pulse(FVector::ZeroVector,200.f,100.f,TEXT("StaticField"));
    TestEqual(TEXT("Only third field pulse schedules an echo"),D->EvolutionEvents.Num(),1);
    TestTrue(TEXT("Third-pulse echo uses the shared fifty-percent base damage"),D->EvolutionEvents.Num()==1&&FMath::IsNearlyEqual(D->EvolutionEvents[0].Damage,75.f,.01f));
    const float Before=E->Health;M->Phase=ERoguePhase::ChoosingBoon;D->Tick(2.f);
    TestEqual(TEXT("Choice menus freeze pending echoes"),D->EvolutionEvents[0].Remaining,.6f);
    M->Phase=ERoguePhase::Playing;const FVector Shift(20000,30000,0);D->ApplyWorldOffset(Shift);E->SetActorLocation(E->GetActorLocation()+Shift);
    D->TickEvolutionEvents(.61f);
    TestTrue(TEXT("Rebased echo applies the existing fifteen-percent Electrified vulnerability once"),FMath::IsNearlyEqual(Before-E->Health,75.f*1.15f,.01f));
    TestEqual(TEXT("Echo cannot schedule itself"),D->EvolutionEvents.Num(),0);
    D->Reset();M->Hero->SetActorLocation(FVector::ZeroVector);E->SetActorLocation(FVector(100,0,0));
    W.Upgrade(TEXT("FrostNova"),TEXT("Brittle"));E->ApplySlow(.2f,2.f);
    float Health=E->Health;D->Pulse(FVector::ZeroVector,200.f,100.f,TEXT("FrostNova"));
    TestTrue(TEXT("Brittle applies its published twenty-five percent to the single direct hit"),FMath::IsNearlyEqual(Health-E->Health,187.5f,.1f));
    W.Upgrade(TEXT("BloodNova"),TEXT("OpenWounds"));W.Upgrade(TEXT("BloodNova"),TEXT("BloodPrice"));
    E->TakeHit(1.f,true,4.f,false,TEXT("Power.BloodNova"));M->Hero->Health=30.f;const float HeroHealth=M->Hero->Health;
    D->Pulse(FVector::ZeroVector,200.f,10.f,TEXT("BloodNova"),0.f,4.f);
    TestTrue(TEXT("Bleeding victim restores health through ordinary heal path"),M->Hero->Health>HeroHealth);
    W.Upgrade(TEXT("Retaliation"),TEXT("Resolve"));D->Pulse(FVector::ZeroVector,200.f,10.f,TEXT("Retaliation"));
    TestTrue(TEXT("Resolve reduces a real incoming damage calculation"),FMath::IsNearlyEqual(D->ModifyIncomingDamage(100.f),85.f,.1f));
    W.Upgrade(TEXT("Deluge"),TEXT("Sanctuary"));D->Pulse(FVector::ZeroVector,580.f,0.f,TEXT("Deluge"));
    M->Hero->SetActorLocation(FVector(2000,0,0));const float BeforeAway=M->Hero->Health;D->TickEvolutionEvents(1.01f);
    TestEqual(TEXT("Leaving the captured surge forfeits extra heal"),M->Hero->Health,BeforeAway);
    M->Hero->SetActorLocation(FVector::ZeroVector);D->Pulse(FVector::ZeroVector,580.f,0.f,TEXT("Deluge"));D->TickEvolutionEvents(1.01f);
    TestTrue(TEXT("Staying in surge earns extra heal"),M->Hero->Health>BeforeAway);
    D->Reset();W.Upgrade(TEXT("Thunderbolt"),TEXT("StormMemory"));D->QueueEvolutionStrike(TEXT("Thunderbolt"),E,.1f,35.f);E->bDead=true;Health=E->Health;D->TickEvolutionEvents(.2f);
    TestEqual(TEXT("Delayed strikes do not hit dead targets"),E->Health,Health);E->bDead=false;
    for(int I=0;I<200;++I)D->QueueEvolutionPulse(TEXT("StaticField"),FVector::ZeroVector,.1f,200.f,1.f);
    TestEqual(TEXT("Scheduled effects have a hard budget"),D->EvolutionEvents.Num(),64);
    D->TickEvolutionEvents(.2f);TestEqual(TEXT("At most 24 due events dispatch per tick"),D->EvolutionEvents.Num(),40);
    D->Reset();TestEqual(TEXT("Reset removes all delayed damage"),D->EvolutionEvents.Num(),0);TestEqual(TEXT("Reset removes defensive window"),D->EvolutionGuardRemaining,0.f);

    // Dedicated weapon upgrades affect the basic attack multiplier, not the common
    // power base or its typed-damage bonus; avoid accidental quadratic scaling.
    M->BoonRanks.Init(0,D->GetDefinitions().Num());M->Hero->RefreshStats();const float BaseScale=D->DamageScale();const float BaseWeapon=M->Hero->GetCombatStats().Damage;
    W.Give(TEXT("Spear.TemperedPoint"),3);M->Hero->RefreshStats();
    TestTrue(TEXT("Weapon progression still improves basic attacks"),M->Hero->GetCombatStats().Damage>BaseWeapon);
    TestEqual(TEXT("Dedicated weapon damage upgrades do not multiply power damage"),D->DamageScale(),BaseScale);
    W.Upgrade(TEXT("SearingBrand"),TEXT("LingeringBrand"));D->Timers.Reset();D->OnWeaponUpgradeHit(E,true);D->TickBankedFire(.5f);
    TestTrue(TEXT("Owned brand upgrade extends actual burning to five seconds"),FMath::IsNearlyEqual(E->GetStatusRemaining(ERogueStatusEffect::Burning),5.f,.01f));

    D->Reset();M->BoonRanks.Init(0,D->GetDefinitions().Num());M->Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();
    auto* Marked=W.Enemy(FVector(100,0,0));
    D->MarkEvolutionTarget(TEXT("Power.FaultLine"),Marked,2.f,.15f);
    D->MarkEvolutionTarget(TEXT("Power.FaultLine"),Marked,1.f,.15f);
    FRogueDamageHit Hit;Hit.Amount=100.f;Hit.Type=ERogueDamageType::Earth;Hit.SourceId=TEXT("Power.FaultLine");
    Health=Marked->Health;Marked->TakeTypedHit(Hit);
    TestTrue(TEXT("Repeated marks refresh and do not stack; central direct hit receives fifteen percent once"),FMath::IsNearlyEqual(Health-Marked->Health,115.f,.01f));
    for(FName Source:{FName(TEXT("Weapon.Spear")),FName(TEXT("Power.EmberFan")),FName(TEXT("Power.Rend"))})
    {
        Hit.SourceId=Source;Health=Marked->Health;Marked->TakeTypedHit(Hit);
        TestTrue(TEXT("A power's control bonus cannot amplify weapons, passives or unrelated powers"),FMath::IsNearlyEqual(Health-Marked->Health,100.f,.01f));
    }
    D->MarkEvolutionTarget(TEXT("Summon"),Marked,3.f,.3f);
    D->MarkEvolutionTarget(TEXT("Summon.ShadesOfStyx"),Marked,1.f,.2f);
    TestTrue(TEXT("Summon curse and own-source control combine only on the named ally"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.ShadesOfStyx"),Marked),1.5f)&&FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.AlphaPack"),Marked),1.3f)&&D->GetEvolutionTargetDamageMultiplier(TEXT("Weapon.Staff"),Marked)==1.f);
    M->Phase=ERoguePhase::Paused;D->Tick(10.f);
    TestTrue(TEXT("Pause does not consume a control amplification"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Power.FaultLine"),Marked),1.15f));
    M->Phase=ERoguePhase::Playing;D->ApplyWorldOffset(Shift);Marked->SetActorLocation(Marked->GetActorLocation()+Shift);
    TestTrue(TEXT("A target mark survives world rebasing"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Power.FaultLine"),Marked),1.15f));
    D->TickEvolutionMarks(1.1f);
    TestTrue(TEXT("Expired own-summon control leaves only the still-live summon curse"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.ShadesOfStyx"),Marked),1.3f));
    D->TickEvolutionMarks(1.f);TestEqual(TEXT("Power amplification expires independently"),D->GetEvolutionTargetDamageMultiplier(TEXT("Power.FaultLine"),Marked),1.f);
    D->Reset();TestEqual(TEXT("Run reset discards remaining target marks"),D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.AlphaPack"),Marked),1.f);
    D->MarkEvolutionTarget(TEXT("Summon"),Marked,3.f,.1f);
    D->MarkEvolutionTarget(TEXT("Summon"),Marked,1.f,.3f);
    D->TickEvolutionMarks(.6f);
    D->MarkEvolutionTarget(TEXT("Summon"),Marked,3.f,.1f);
    TestTrue(TEXT("A weaker curse cannot overwrite a still-active stronger curse"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.AlphaPack"),Marked),1.3f));
    D->TickEvolutionMarks(.5f);
    TestEqual(TEXT("A stronger curse retains only its own lifetime despite old or repeated weaker curses"),D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.AlphaPack"),Marked),1.f);
    D->MarkEvolutionTarget(TEXT("Summon"),Marked,3.f,.1f);
    TestTrue(TEXT("A fresh weak curse can apply after the stronger curse expires"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Summon.AlphaPack"),Marked),1.1f));
    return true;
}
#endif
