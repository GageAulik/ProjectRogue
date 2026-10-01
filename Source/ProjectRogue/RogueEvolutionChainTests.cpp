#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerEvolution.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueProgression.h"
#include "RogueProjectile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueEvolutionChainTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Mode->EnemyArchetypes[0].TypeResistances=FRogueDamageTypeValues();Reset();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Reset()
    {
        for(ARogueEnemy* Enemy:Mode->Enemies)if(IsValid(Enemy))Enemy->Destroy();Mode->Enemies.Reset();
        for(TActorIterator<ARogueProjectile> It(World);It;++It)if(!It->IsActorBeingDestroyed())It->Destroy();
        Mode->Divinity->Reset();Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
        Mode->Hero->Stats=FRogueStats();Mode->Hero->Health=100;Mode->Hero->SetActorLocation(FVector::ZeroVector);Mode->Phase=ERoguePhase::Playing;
    }
    void Power(FName Id){const int32 I=URogueDivinity::FindPower(Id);check(I!=INDEX_NONE);Mode->BoonRanks[I]=1;}
    void Upgrade(FName Parent,const TCHAR* Key){Power(Parent);Power(RoguePowerEvolution::MakeId(Parent,Key));}
    ARogueEnemy* Enemy(FVector P,int32 Kind=0)
    {auto* E=World->SpawnActor<ARogueEnemy>(P,FRotator::ZeroRotator);E->Initialize(Kind,1.f);E->Health=E->MaxHealth=10000.f;E->CollisionRadius=10.f;Mode->Enemies.Add(E);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueEvolutionChainsTest,"ProjectRogue.PowerEvolution.LightningForkAndSacredBoltRuntime",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueEvolutionChainsTest::RunTest(const FString& Parameters)
{
    RogueEvolutionChainTests::FWorld W;auto* D=W.Mode->Divinity.Get();
    W.Upgrade(TEXT("Thunderbolt"),TEXT("Conduction"));W.Upgrade(TEXT("Thunderbolt"),TEXT("StormMemory"));
    auto* Main=W.Enemy(FVector(100,0,0));TArray<ARogueEnemy*> Others;
    for(int32 I=0;I<4;++I)Others.Add(W.Enemy(FVector(120+I*15,20,0)));
    FRogueStatusPayload Shock;Shock.Effect=ERogueStatusEffect::Electrified;Shock.Magnitude=.15f;Shock.Duration=3.f;Main->ApplyStatus(Shock,TEXT("Power.StaticField"));
    D->Tick(.01f);int32 Discharged=0;for(auto* Other:Others)if(Other->Health<10000.f)++Discharged;
    TestEqual(TEXT("Conduction strikes at most three distinct secondary targets"),Discharged,3);
    TestTrue(TEXT("Main lightning strike still respects existing electrified vulnerability"),FMath::IsNearlyEqual(10000.f-Main->Health,450.f*1.15f,.02f));
    const float FirstHealth=Main->Health;D->Tick(.46f);
    TestTrue(TEXT("Storm Memory repeats against the original surviving enemy at fifty percent"),FMath::IsNearlyEqual(FirstHealth-Main->Health,450.f*.5f*1.15f,.02f));
    const float After=Main->Health;D->Tick(.6f);TestEqual(TEXT("A remembered strike does not remember itself"),Main->Health,After);

    W.Reset();W.Upgrade(TEXT("OlympianTempest"),TEXT("StormFocus"));Others.Reset();
    for(int32 I=0;I<8;++I)Others.Add(W.Enemy(FVector(100+I*35,20,0)));
    D->Tick(.01f);for(auto* Other:Others)TestEqual(TEXT("Tempest targets wait for their staged strikes"),Other->Health,10000.f);
    D->Tick(.08f);
    TestTrue(TEXT("The first Tempest target receives its strike before the next target"),FMath::IsNearlyEqual(10000.f-Others[0]->Health,450.f,.02f)&&Others[1]->Health==10000.f);
    for(int32 Step=0;Step<15;++Step)D->Tick(.1f);
    for(int32 I=0;I<Others.Num();++I)
        TestTrue(TEXT("Storm Focus gives each of eight original targets one strike and a fifty-percent repeat"),FMath::IsNearlyEqual(10000.f-Others[I]->Health,675.f,.02f));
    TArray<float> AfterStorm;for(auto* Other:Others)AfterStorm.Add(Other->Health);D->Tick(.5f);
    for(int32 I=0;I<Others.Num();++I)TestEqual(TEXT("Late storm echoes cannot recursively strike again"),Others[I]->Health,AfterStorm[I]);

    W.Reset();W.Upgrade(TEXT("IonSparks"),TEXT("Grounding"));W.Upgrade(TEXT("IonSparks"),TEXT("Fork"));
    Main=W.Enemy(FVector(100,0,0));auto* First=W.Enemy(FVector(140,0,0));auto* Second=W.Enemy(FVector(180,0,0));auto* Third=W.Enemy(FVector(220,0,0));
    D->OnPrimaryHit(Main,100.f,true);
    TestEqual(TEXT("The first spark travels before dealing damage"),First->Health,10000.f);
    D->Tick(.07f);
    TestTrue(TEXT("The first spark arrives before its fork"),FMath::IsNearlyEqual(10000.f-First->Health,37.5f,.02f)&&Second->Health==10000.f);
    D->Tick(.07f);
    TestTrue(TEXT("Ion Sparks forks to one additional distinct target at half spark damage"),FMath::IsNearlyEqual(10000.f-First->Health,37.5f,.02f)&&FMath::IsNearlyEqual(10000.f-Second->Health,18.75f,.02f)&&Third->Health==10000.f);
    TestTrue(TEXT("Grounding electrifies the original enemy after a successful jump"),Main->GetStatusRemaining(ERogueStatusEffect::Electrified)>0.f);
    D->OnPrimaryHit(Main,100.f,true);D->Tick(.14f);TestTrue(TEXT("The existing spark cooldown bounds simultaneous critical hits"),FMath::IsNearlyEqual(10000.f-First->Health,37.5f,.02f)&&FMath::IsNearlyEqual(10000.f-Second->Health,18.75f,.02f));

    for(int32 Kind:{0,4,5})
    {
        W.Reset();W.Upgrade(TEXT("DivineReprisal"),TEXT("Binding"));W.Upgrade(TEXT("DivineReprisal"),TEXT("Crossfire"));
        First=W.Enemy(FVector(200,-100,0),Kind);Second=W.Enemy(FVector(200,100,0),Kind);
        D->OnPrimaryVolley(FVector::ForwardVector,4);int32 Bolts=0;
        for(TActorIterator<ARogueProjectile> It(W.World);It;++It)if(!It->IsActorBeingDestroyed())
        {
            ++Bolts;TestFalse(TEXT("Sacred bolts remain independent of the basic attack"),It->IsPrimaryProjectile());
            TestEqual(TEXT("Sacred bolts keep the power's damage attribution"),It->GetDamageSource(),FName(TEXT("Power.DivineReprisal")));It->Tick(.5f);
        }
        TestEqual(TEXT("Crossfire retains exactly two sacred bolts"),Bolts,2);
        TestTrue(TEXT("Crossfire reaches two distinct off-axis targets"),First->Health<10000.f&&Second->Health<10000.f);
        TestTrue(TEXT("Binding applies to both actual projectile hits"),First->GetStatusRemaining(ERogueStatusEffect::Frost)>0.f&&Second->GetStatusRemaining(ERogueStatusEffect::Frost)>0.f);
        if(Kind==0)TestTrue(TEXT("Ordinary targets receive the stated quarter-speed slow"),FMath::IsNearlyEqual(First->GetMovementSlow(),.25f,.001f));
        else TestTrue(TEXT("Elite and boss targets resist Binding's slow"),First->GetMovementSlow()<.25f&&First->GetMovementSlow()>0.f);
    }
    return true;
}
#endif
