#if WITH_DEV_AUTOMATION_TESTS

#include "RogueDamage.h"
#include "RogueDivinity.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueProgression.h"
#include "RogueRunReport.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RoguePowerEchoTests
{
struct FWorld
{
    UWorld* World=nullptr;
    ARogueGameMode* Mode=nullptr;

    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
            .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        if(!World||!GEngine)return;
        FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
        if(!World->SetGameMode(FURL()))return;
        Mode=World->GetAuthGameMode<ARogueGameMode>();
        ARogueHero* Hero=World->SpawnActor<ARogueHero>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();
        if(!Mode||!Hero)return;
        Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(Instance);
        Mode->Progression->SelectCharacter(TEXT("Hecate"));
        Mode->StartRun();Mode->Phase=ERoguePhase::Playing;Mode->RunRandom.Initialize(260925);
        if(Mode->EnemyArchetypes.IsValidIndex(0))
        {
            Mode->EnemyArchetypes[0].PhysicalResistance=0.f;
            Mode->EnemyArchetypes[0].TypeResistances=FRogueDamageTypeValues();
        }
        Hero->Stats=FRogueStats();Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();Hero->Stats.CritChance=0.f;
    }

    ~FWorld()
    {
        if(!World||!GEngine)return;
        World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    }

    ARogueEnemy* Enemy() const
    {
        if(!World||!Mode)return nullptr;
        ARogueEnemy* Result=World->SpawnActor<ARogueEnemy>();
        if(!Result)return nullptr;
        Result->Initialize(0,1.f);Result->Health=Result->MaxHealth=10000.f;Result->Shield=Result->MaxShield=0.f;
        Result->SetActorTickEnabled(false);
        Mode->Enemies.AddUnique(Result);
        return Result;
    }
};

FRogueDamageHit PowerHit(FName PowerId=TEXT("EmberFan"))
{
    FRogueDamageHit Hit;
    Hit.Amount=100.f;Hit.Type=ERogueDamageType::Physical;Hit.Delivery=ERogueDamageDelivery::Area;
    Hit.SourceId=URogueRunReport::PowerSource(PowerId);
    return Hit;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePowerEchoTest,
    "ProjectRogue.Divinity.UniversalPowerEchoGrantDelayDedupAndGrouping",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRoguePowerEchoTest::RunTest(const FString& Parameters)
{
    using namespace RoguePowerEchoTests;
    if(!TestNotNull(TEXT("Engine"),GEngine))return false;
    FWorld W;
    if(!TestNotNull(TEXT("Power Echo world"),W.World)||!TestNotNull(TEXT("Power Echo game mode"),W.Mode))return false;
    ARogueHero* Hero=W.Mode->Hero.Get();URogueDivinity* Divinity=W.Mode->Divinity.Get();
    if(!TestNotNull(TEXT("Power Echo hero"),Hero)||!TestNotNull(TEXT("Power Echo component"),Divinity))return false;

    const auto ResetGrant=[&](bool bGranted,float Bonus=0.f)
    {
        Divinity->PowerEchoEvents.Reset();
        Hero->Stats.bPowerEcho=bGranted;Hero->Stats.EchoDamageBonus=Bonus;
        Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();
        W.Mode->Phase=ERoguePhase::Playing;
    };

    ResetGrant(false);
    ARogueEnemy* NoGrant=W.Enemy();
    if(!TestNotNull(TEXT("No-grant target"),NoGrant))return false;
    NoGrant->TakeTypedHit(PowerHit());
    TestEqual(TEXT("A Power hit without a Power Echo grant reserves no delayed event"),Divinity->PowerEchoEvents.Num(),0);
    const float NoGrantAfterRoot=NoGrant->Health;Divinity->TickPowerEchoes(1.f);
    TestTrue(TEXT("A Power hit without a grant deals only its root damage"),
        FMath::IsNearlyEqual(10000.f-NoGrant->Health,100.f,.001f)&&NoGrant->Health==NoGrantAfterRoot);

    ResetGrant(true);
    ARogueEnemy* BaseEcho=W.Enemy();
    if(!TestNotNull(TEXT("Base Echo target"),BaseEcho))return false;
    FRogueDamageHit StatusRoot=PowerHit();
    StatusRoot.Status.Effect=ERogueStatusEffect::Electrified;StatusRoot.Status.Magnitude=.2f;StatusRoot.Status.Duration=.05f;
    BaseEcho->TakeTypedHit(StatusRoot);
    TestTrue(TEXT("One eligible root Power hit reserves exactly one delayed Echo"),
        Divinity->PowerEchoEvents.Num()==1&&Divinity->PowerEchoEvents[0].Hits.Num()==1);
    const float BaseAfterRoot=BaseEcho->Health;
    // Let the root's short status expire independently. A damage-only Echo must
    // not restore it when the repeat lands.
    BaseEcho->Tick(.06f);
    TestEqual(TEXT("The root status expires before its delayed Echo"),BaseEcho->GetStatusRemaining(ERogueStatusEffect::Electrified),0.f);
    Divinity->TickPowerEchoes(.199f);
    TestEqual(TEXT("Power Echo does not land before its 0.2s delay"),BaseEcho->Health,BaseAfterRoot);
    Divinity->TickPowerEchoes(.002f);
    TestTrue(TEXT("Base Power Echo lands once for 50% damage"),FMath::IsNearlyEqual(10000.f-BaseEcho->Health,150.f,.001f));
    TestEqual(TEXT("Power Echo is damage-only and does not reapply the root status"),BaseEcho->GetStatusRemaining(ERogueStatusEffect::Electrified),0.f);
    TestEqual(TEXT("Delivered Power Echo cannot reserve another Echo"),Divinity->PowerEchoEvents.Num(),0);
    const float BaseAfterEcho=BaseEcho->Health;Divinity->TickPowerEchoes(1.f);
    TestEqual(TEXT("A root Power action creates at most one universal Echo"),BaseEcho->Health,BaseAfterEcho);

    ResetGrant(true,.08f);
    ARogueEnemy* ScaledEcho=W.Enemy();
    if(!TestNotNull(TEXT("Scaled Echo target"),ScaledEcho))return false;
    ScaledEcho->TakeTypedHit(PowerHit());Divinity->TickPowerEchoes(.201f);
    TestTrue(TEXT("Additive Echo damage scales the repeat from 50% to 58%"),FMath::IsNearlyEqual(10000.f-ScaledEcho->Health,158.f,.001f));

    ResetGrant(true);
    ARogueEnemy* Specialized=W.Enemy();
    if(!TestNotNull(TEXT("Specialized-Echo target"),Specialized))return false;
    FRogueDamageHit SpecializedRoot=PowerHit();SpecializedRoot.bEchoWillFollow=true;
    Specialized->TakeTypedHit(SpecializedRoot);
    TestEqual(TEXT("A root with a specialized Echo already reserved does not also queue the universal Echo"),Divinity->PowerEchoEvents.Num(),0);
    Divinity->TickPowerEchoes(1.f);
    TestTrue(TEXT("Universal Echo deduplication leaves specialized scheduling authoritative"),FMath::IsNearlyEqual(10000.f-Specialized->Health,100.f,.001f));

    ResetGrant(true);
    ARogueEnemy* OptOut=W.Enemy();
    if(!TestNotNull(TEXT("Power Echo opt-out target"),OptOut))return false;
    FRogueDamageHit OptOutRoot=PowerHit();OptOutRoot.bAllowEcho=false;
    OptOut->TakeTypedHit(OptOutRoot);
    TestEqual(TEXT("A Power descendant that disallows Echo reserves no event"),Divinity->PowerEchoEvents.Num(),0);
    Divinity->TickPowerEchoes(1.f);
    TestTrue(TEXT("The Power Echo opt-out deals only root damage"),FMath::IsNearlyEqual(10000.f-OptOut->Health,100.f,.001f));

    ResetGrant(true);
    ARogueEnemy* GroupA=W.Enemy();ARogueEnemy* GroupB=W.Enemy();
    if(!TestNotNull(TEXT("First grouped target"),GroupA)||!TestNotNull(TEXT("Second grouped target"),GroupB))return false;
    const FRogueDamageHit GroupRoot=PowerHit(TEXT("StaticField"));
    GroupA->TakeTypedHit(GroupRoot);GroupB->TakeTypedHit(GroupRoot);
    TestTrue(TEXT("One multi-target Power action coalesces same-source hits into one bounded event"),
        Divinity->PowerEchoEvents.Num()==1&&Divinity->PowerEchoEvents[0].Hits.Num()==2);
    Divinity->TickPowerEchoes(.201f);
    TestTrue(TEXT("A grouped Power Echo repeats once against every original target"),
        FMath::IsNearlyEqual(10000.f-GroupA->Health,150.f,.001f)&&FMath::IsNearlyEqual(10000.f-GroupB->Health,150.f,.001f));
    TestEqual(TEXT("Grouped delivery consumes the shared event"),Divinity->PowerEchoEvents.Num(),0);

    ResetGrant(true);
    ARogueEnemy* EarlyImpact=W.Enemy();ARogueEnemy* LateImpact=W.Enemy();
    if(!TestNotNull(TEXT("Early traveling-Power impact"),EarlyImpact)||!TestNotNull(TEXT("Late traveling-Power impact"),LateImpact))return false;
    EarlyImpact->TakeTypedHit(PowerHit(TEXT("MoonScythe")));
    Divinity->TickPowerEchoes(.1f);
    LateImpact->TakeTypedHit(PowerHit(TEXT("MoonScythe")));
    TestEqual(TEXT("Root impacts on separate frames retain their own one-Echo delivery"),Divinity->PowerEchoEvents.Num(),2);
    Divinity->TickPowerEchoes(.101f);
    TestTrue(TEXT("The early root impact Echoes on its own delay without dropping the later impact"),
        FMath::IsNearlyEqual(10000.f-EarlyImpact->Health,150.f,.001f)&&FMath::IsNearlyEqual(10000.f-LateImpact->Health,100.f,.001f));
    Divinity->TickPowerEchoes(.1f);
    TestTrue(TEXT("The later root impact also Echoes exactly once"),
        FMath::IsNearlyEqual(10000.f-EarlyImpact->Health,150.f,.001f)&&FMath::IsNearlyEqual(10000.f-LateImpact->Health,150.f,.001f));
    Divinity->TickPowerEchoes(1.f);
    TestTrue(TEXT("Traveling Power impacts cannot recursively Echo"),
        FMath::IsNearlyEqual(10000.f-EarlyImpact->Health,150.f,.001f)&&FMath::IsNearlyEqual(10000.f-LateImpact->Health,150.f,.001f));

    ResetGrant(true);
    const int32 SoulHarvest=URogueDivinity::FindPower(TEXT("SoulHarvest"));
    if(!TestTrue(TEXT("Soul Harvest exists for the Echo killing-blow test"),W.Mode->BoonRanks.IsValidIndex(SoulHarvest)))return false;
    W.Mode->BoonRanks[SoulHarvest]=1;Divinity->SoulKills=0;
    Hero->Stats.MaxHealth=100.f;Hero->Health=50.f;Hero->Stats.KillHeal=.5f;
    ARogueEnemy* EchoKill=W.Enemy();
    if(!TestNotNull(TEXT("Echo killing-blow target"),EchoKill))return false;
    EchoKill->Health=EchoKill->MaxHealth=140.f;
    EchoKill->TakeTypedHit(PowerHit());
    TestTrue(TEXT("The root Power hit leaves its target alive for the delayed Echo"),EchoKill->Health>0.f);
    Divinity->TickPowerEchoes(.201f);
    TestTrue(TEXT("The delayed Echo can still earn ordinary defeat credit"),EchoKill->bDead);
    TestEqual(TEXT("An Echo killing blow cannot trigger kill healing"),Hero->Health,50.f);
    TestEqual(TEXT("An Echo killing blow cannot advance Soul Harvest resources"),Divinity->SoulKills,0);

    ResetGrant(false);
    ARogueEnemy* RootKill=W.Enemy();
    if(!TestNotNull(TEXT("Ordinary root killing-blow target"),RootKill))return false;
    RootKill->Health=RootKill->MaxHealth=90.f;
    RootKill->TakeTypedHit(PowerHit());
    TestTrue(TEXT("An ordinary Power killing blow still triggers kill healing"),RootKill->bDead&&Hero->Health>50.f);
    TestEqual(TEXT("An ordinary Power killing blow still advances Soul Harvest"),Divinity->SoulKills,1);
    return true;
}

#endif
