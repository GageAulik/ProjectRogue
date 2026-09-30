#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDamage.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueHero.h"
#include "RogueGameMode.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTypedDamageTest,"ProjectRogue.Combat.TypedDamageStatusesAndAttribution",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueTypedDamageTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Legacy nonphysical remains Magic"),RogueDamage::TypeForSource(TEXT("Effect.Unmapped"),false)==ERogueDamageType::Magic);
    TestTrue(TEXT("The source does not discard an explicit elemental weapon conversion"),RogueDamage::TypeForSource(TEXT("Weapon.Staff"),ERogueDamageType::Fire)==ERogueDamageType::Fire);
    TestTrue(TEXT("Thunderbolt is Lightning independently of delivery"),RogueDamage::TypeForSource(TEXT("Power.Thunderbolt"))==ERogueDamageType::Lightning);
    TestEqual(TEXT("A type bonus and resistance each apply once"),RogueDamage::ResolveAmount(100.f,.5f,.2f),120.f);
    TestTrue(TEXT("Resistance is bounded below immunity"),FMath::IsNearlyEqual(RogueDamage::ResolveAmount(100.f,0.f,2.f),5.f,.001f));
    if(!TestNotNull(TEXT("Engine"),GEngine))return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!TestNotNull(TEXT("Isolated world"),World))return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Mode=World->SpawnActor<ARogueGameMode>();auto* Hero=World->SpawnActor<ARogueHero>();
    if(!TestNotNull(TEXT("Mode"),Mode)||!TestNotNull(TEXT("Hero"),Hero))return false;
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
    Mode->Phase=ERoguePhase::Playing;Mode->bInSanctuary=false;Mode->RunId=FGuid::NewGuid();Mode->RunRandom.Initialize(8821);
    Mode->RunReport=NewObject<URogueRunReport>(Mode);Mode->RunReport->BeginRun(Mode);
    auto Enemy=[&]() {auto* E=World->SpawnActor<ARogueEnemy>();E->Mode=Mode;E->Health=E->MaxHealth=1000.f;return E;};
    auto* Target=Enemy();Target->PhysicalResistance=.5f;Target->TypeResistances.Fire=.2f;
    Hero->Stats.DamageTypeBonuses.Fire=.5f;
    FRogueDamageHit Hit;Hit.Amount=100.f;Hit.SourceId=TEXT("Weapon.Spear");Hit.Delivery=ERogueDamageDelivery::Weapon|ERogueDamageDelivery::Melee;
    Target->TakeTypedHit(Hit);TestEqual(TEXT("Physical armor affects physical weapon hits"),Target->Health,950.f);
    Hit.Type=ERogueDamageType::Fire;Target->TakeTypedHit(Hit);TestEqual(TEXT("Fire uses only its own bonus and resistance"),Target->Health,830.f);
    Hit.Type=ERogueDamageType::Magic;Target->TakeTypedHit(Hit);TestEqual(TEXT("Magic preserves nonphysical armor bypass"),Target->Health,730.f);
    TestEqual(TEXT("One health loss is credited once despite multiple delivery tags"),Mode->RunReport->GetSummary().TotalDamage,270.0);
    double TypedTotal=0;for(const auto& Entry:Mode->RunReport->GetSummary().DamageByType)TypedTotal+=Entry.Value;
    TestEqual(TEXT("Damage types partition the actual health total"),TypedTotal,270.0);

    auto* Shield=Enemy();Shield->Shield=Shield->MaxShield=20.f;
    Hit.Type=ERogueDamageType::Fire;Hit.Status.Effect=ERogueStatusEffect::Burning;Hit.Status.DPS=10.f;Hit.Status.Duration=2.f;
    Shield->TakeTypedHit(Hit);
    TestEqual(TEXT("Shield breaking has no health spill"),Shield->Health,1000.f);
    TestEqual(TEXT("Shield damage earns no mastery damage"),Mode->RunReport->GetSummary().TotalDamage,270.0);
    TestEqual(TEXT("Breaking shield does not poison protected body"),Shield->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);

    auto* Burn=Enemy();Burn->TypeResistances.Fire=.2f;Mode->RunReport->BeginRun(Mode);
    FRogueStatusPayload Status;Status.Effect=ERogueStatusEffect::Burning;Status.DPS=10.f;Status.Duration=2.f;
    Burn->ApplyStatus(Status,TEXT("Power.EmberFan"));
    Status.DPS=1.f;Status.Duration=12.f;Burn->ApplyStatus(Status,TEXT("Power.CinderTrail"));
    TestEqual(TEXT("Weaker source cannot prolong another source's burn"),Burn->GetStatusRemaining(ERogueStatusEffect::Burning),2.f);
    Burn->TickStatuses(.5f);Burn->TickStatuses(.5f);Burn->TickStatuses(5.f);
    TestEqual(TEXT("Periodic bonus is snapshotted once, expiry caps large frame damage"),Burn->Health,976.f);
    const auto& BurnSummary=Mode->RunReport->GetSummary();
    TestEqual(TEXT("Burn contributes only its real health loss"),BurnSummary.TotalDamage,24.0);
    TestEqual(TEXT("One source owns a nonstacking burn"),BurnSummary.Damage.Num(),1);
    if(BurnSummary.Damage.Num())TestTrue(TEXT("Burn damage keeps originating power"),BurnSummary.Damage[0].SourceId==TEXT("Power.EmberFan"));
    TestEqual(TEXT("Expired burn cannot retrigger itself"),Burn->GetStatusRemaining(ERogueStatusEffect::Burning),0.f);

    Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();auto* Shock=Enemy();
    Status=FRogueStatusPayload();Status.Effect=ERogueStatusEffect::Electrified;Status.Magnitude=.2f;Status.Duration=2.f;
    Shock->ApplyStatus(Status,TEXT("Power.StaticField"));
    Hit=FRogueDamageHit();Hit.Amount=100.f;Hit.Type=ERogueDamageType::Lightning;Hit.SourceId=TEXT("Power.Thunderbolt");
    Shock->TakeTypedHit(Hit);TestEqual(TEXT("Electrical exposure strengthens lightning damage"),Shock->Health,880.f);
    Hit.Type=ERogueDamageType::Physical;Shock->TakeTypedHit(Hit);TestEqual(TEXT("Electrical exposure does not strengthen unrelated damage"),Shock->Health,780.f);
    Shock->TickStatuses(3.f);Hit.Type=ERogueDamageType::Lightning;Shock->TakeTypedHit(Hit);
    TestEqual(TEXT("Electrical exposure expires"),Shock->Health,680.f);

    auto* Boss=Enemy();Boss->Kind=ARogueEnemy::MinibossKind;
    Status.Effect=ERogueStatusEffect::Frost;Status.Magnitude=.9f;Status.Duration=3.f;
    Boss->ApplyStatus(Status,TEXT("Power.FrozenSpikes"));TestEqual(TEXT("Boss frost is limited to a quarter slow"),Boss->Frost.Magnitude,.25f);
    Boss->ApplySlow(.3f,3.f);TestEqual(TEXT("Frost and ordinary slow use strongest rather than multiplying"),Boss->GetMovementSlow(),.25f);
    auto* Decay=Enemy();Status.Effect=ERogueStatusEffect::Decay;Status.DPS=5.f;Status.Duration=3.f;
    Decay->ApplyStatus(Status,TEXT("Power.PestilentBloom"));Decay->TickStatuses(4.f);
    TestEqual(TEXT("Decay deals finite Magic damage over its actual duration"),Decay->Health,985.f);
    Mode->RunReport->RecordIncoming(TEXT("Enemy.Warden.Contact"),3.f,1.f,false);
    Mode->RunReport->RecordIncoming(TEXT("Enemy.Asterion.Stomp"),4.f,1.f,false);
    Mode->RunReport->RecordIncoming(TEXT("Enemy.Warden.Orb"),0.f,2.f,false);
    TestEqual(TEXT("Only actual boss damage breaks avoidance objectives"),Mode->RunReport->GetSummary().WardenHitsTaken,1);
    TestEqual(TEXT("Boss counters distinguish Asterion"),Mode->RunReport->GetSummary().AsterionHitsTaken,1);
    return true;
}
#endif
