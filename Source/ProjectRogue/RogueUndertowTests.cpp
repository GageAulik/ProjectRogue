#if WITH_DEV_AUTOMATION_TESTS
#include "RogueDivinity.h"
#include "RoguePowerEvolution.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueEnemyFormations.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "RogueArtSpriteComponent.h"
#include "RogueProgression.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace RogueUndertowTests
{
struct FWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;
    FWorld()
    {
        const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());Mode=World->GetAuthGameMode<ARogueGameMode>();
        auto* Hero=World->SpawnActor<ARogueHero>();World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();Hero->SetActorLocation(FVector::ZeroVector);
        Hero->Camera->SetOrthoWidth(1500);Hero->Stats.Damage=18;Hero->Stats.AreaMultiplier=1;Hero->Stats.CooldownMultiplier=1;Hero->Stats.DamageTypeBonuses=FRogueDamageTypeValues();
        for(TActorIterator<ARogueArena> It(World);It;++It)It->Destroy();
        Clear();
    }
    ~FWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    void Clear()
    {
        for(ARogueEnemy* E:Mode->Enemies)if(IsValid(E))E->Destroy();Mode->Enemies.Reset();Mode->Divinity->Reset();
        Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());Mode->BoonRarities.Init(ERogueRarity::Common,Mode->BoonRanks.Num());
        Mode->Phase=ERoguePhase::Playing;
    }
    void Give(FName Id,int32 Rank=1,ERogueRarity Rarity=ERogueRarity::Common)
    {const int32 I=URogueDivinity::FindPower(Id);Mode->BoonRanks[I]=Rank;Mode->BoonRarities[I]=Rarity;}
    ARogueEnemy* Enemy(FVector Position,int32 Kind=0)
    {auto* E=World->SpawnActor<ARogueEnemy>(Position,FRotator::ZeroRotator);E->Kind=Kind;E->Health=E->MaxHealth=10000;E->CollisionRadius=10;Mode->Enemies.Add(E);return E;}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueUndertowTest,"ProjectRogue.PowerEvolution.UndertowOutwardSnapshotScalingImmunityAndArt",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueUndertowTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    RogueUndertowTests::FWorld W;auto* M=W.Mode;auto* D=M->Divinity.Get();
    W.Give(TEXT("Undertow"));W.Give(TEXT("PowerEvolution.Undertow.Pressure"));
    auto* Inner=W.Enemy(FVector(210,0,0));auto* Edge=W.Enemy(FVector(448,0,0));auto* Outside=W.Enemy(FVector(451,0,0));auto* Center=W.Enemy(FVector::ZeroVector);
    M->Enemies.Add(Inner); // A duplicate producer entry cannot knock or damage twice.
    D->Tick(.001f);
    TestTrue(TEXT("Ordinary enemies move radially away by the unchanged rank-one 30 units"),Inner->GetActorLocation().Equals(FVector(240,0,0),.01));
    // The retained 0.85 factor and new 1.5 power baseline apply once; the
    // existing Crushing Pressure choice still contributes 25%.
    TestTrue(TEXT("An enemy exactly at the center gets stable outward knockback and the inner-half hit"),Center->GetActorLocation().Equals(FVector(30,0,0),.01)&&FMath::IsNearlyEqual(10000-Center->Health,12.f*.85f*1.5f*1.25f,.01f));
    TestTrue(TEXT("Crushing Pressure uses the pre-knockback inner-half position"),FMath::IsNearlyEqual(10000-Inner->Health,12.f*.85f*1.5f*1.25f,.01f));
    TestTrue(TEXT("An outer-edge target retains its damage and slow after being pushed outside the pulse"),FMath::IsNearlyEqual(10000-Edge->Health,12.f*.85f*1.5f,.01f)&&FMath::IsNearlyEqual(Edge->GetSlowFraction(),.35f,.001f)&&Edge->GetActorLocation().X>450);
    TestTrue(TEXT("A target outside the original radius plus body radius is untouched"),Outside->Health==10000&&Outside->GetSlowRemaining()==0&&Outside->GetActorLocation().X==451);
    TestTrue(TEXT("Five-second base cooldown is preserved"),FMath::IsNearlyEqual(D->GetCooldownRemaining(TEXT("Undertow")),5.f,.001f));
    const FVector Once=Inner->GetActorLocation();D->Tick(.1f);TestTrue(TEXT("No displacement between ready pulses"),Inner->GetActorLocation().Equals(Once));
    M->Phase=ERoguePhase::Paused;const float Cooldown=D->GetCooldownRemaining(TEXT("Undertow"));D->Tick(30);
    TestEqual(TEXT("Pause freezes Undertow cooldown"),D->GetCooldownRemaining(TEXT("Undertow")),Cooldown);

    W.Clear();W.Give(TEXT("Undertow"),3,ERogueRarity::Legendary);M->Hero->Stats.AreaMultiplier=2;
    auto* Expanded=W.Enemy(FVector(700,0,0));D->Tick(.001f);
    TestTrue(TEXT("Damage, slow and knockback share expanded radius beyond the old fixed 440 range"),Expanded->Health<10000&&Expanded->GetSlowRemaining()>0&&FMath::IsNearlyEqual(float(Expanded->GetActorLocation().X),810.f,.01f));
    W.Give(TEXT("PowerEvolution.Undertow.RiptideWell"));Expanded->SetActorLocation(FVector(700,0,0));Expanded->Health=10000;D->Timers.Reset();D->Tick(.001f);
    TestTrue(TEXT("Deep Undertow retains the 150-unit cap"),FMath::IsNearlyEqual(float(Expanded->GetActorLocation().X),850.f,.01f));
    const float Expected=12.f*3.f*2.1f*.85f*1.5f*1.15f;
    TestTrue(TEXT("Deep Undertow vulnerability applies 15 percent to its real hit"),FMath::IsNearlyEqual(10000-Expanded->Health,Expected,.01f));
    TestTrue(TEXT("Own-power vulnerability is present for three seconds"),FMath::IsNearlyEqual(D->GetEvolutionTargetDamageMultiplier(TEXT("Power.Undertow"),Expanded),1.15f,.001f));
    D->TickEvolutionMarks(2.99f);TestTrue(TEXT("Vulnerability remains before expiry"),D->GetEvolutionTargetDamageMultiplier(TEXT("Power.Undertow"),Expanded)>1);
    D->TickEvolutionMarks(.02f);TestEqual(TEXT("Vulnerability expires after three seconds"),D->GetEvolutionTargetDamageMultiplier(TEXT("Power.Undertow"),Expanded),1.f);
    W.Clear();W.Give(TEXT("Undertow"));W.Give(TEXT("PowerEvolution.Undertow.RiptideWell"));M->Hero->Stats.AreaMultiplier=1;
    auto* Deep=W.Enemy(FVector(300,0,0));D->Tick(.001f);
    TestTrue(TEXT("Deep Undertow adds exactly 60 to rank-one knockback"),Deep->GetActorLocation().Equals(FVector(390,0,0),.01));

    W.Clear();W.Give(TEXT("Undertow"));W.Give(TEXT("PowerEvolution.Undertow.RiptideWell"));
    auto* Elite=W.Enemy(FVector(180,0,0),4);auto* Boss=W.Enemy(FVector(-180,0,0),5);
    auto* Ring=W.Enemy(FVector(0,180,0),ARogueEnemy::ShieldSkeletonKind);Ring->Shield=Ring->MaxShield=1000;
    Ring->ConfigureFormation(ERogueEnemyFormationRole::ShieldRing,FVector::ZeroVector,FVector::ForwardVector,0,12,180);
    const FVector RingBefore=Ring->GetActorLocation();D->Tick(.001f);
    TestTrue(TEXT("Elite and boss still take pulse damage and slow without displacement"),Elite->Health<10000&&Boss->Health<10000&&Elite->GetSlowRemaining()>0&&Boss->GetSlowRemaining()>0&&Elite->GetActorLocation().X==180&&Boss->GetActorLocation().X==-180);
    TestTrue(TEXT("Intact ring member stays anchored while the pulse damages its shield"),Ring->GetActorLocation().Equals(RingBefore)&&Ring->Shield<1000&&Ring->Shield>0&&Ring->IsIntactShieldRingMember());
    Ring->Shield=1;D->Timers.Reset();D->Tick(.001f);
    TestTrue(TEXT("Shield-break hit does not retroactively bypass cast-start displacement immunity"),Ring->Shield==0&&Ring->GetActorLocation().Equals(RingBefore));
    D->Timers.Reset();D->Tick(.001f);TestTrue(TEXT("A subsequent pulse can knock the now-released member outward"),Ring->GetActorLocation().Size2D()>RingBefore.Size2D());

    W.Clear();W.Give(TEXT("Undertow"),3,ERogueRarity::Legendary);W.Give(TEXT("PowerEvolution.Undertow.RiptideWell"));
    auto* Arena=W.World->SpawnActor<ARogueArena>();Arena->bSanctuary=false;Arena->Chunks.Reset();Arena->Chunks.FindOrAdd(FIntPoint::ZeroValue).Blockers.Add({FVector2D(190,0),40,true});
    auto* Blocked=W.Enemy(FVector(100,0,0));D->Tick(.001f);
    TestTrue(TEXT("Terrain blocks outward displacement without tunneling through a column"),Blocked->GetActorLocation().X>=100&&Blocked->GetActorLocation().X<=140.1&&ARogueArena::IsPositionClear(Blocked->GetActorLocation(),9.99f,Blocked));
    TestTrue(TEXT("Terrain-blocked targets retain slow and damage"),Blocked->Health<10000&&Blocked->GetSlowRemaining()>0);Arena->Destroy();

    // The actual water renderer grows outward; unrelated vortex art still contracts.
    auto* V=ARogueVFXSystem::Get(W.World);V->Reset();ARogueVFXSystem::PlayPower(W.World,TEXT("Undertow"),FVector::ZeroVector,440);
    int32 Water=0,Foam=0;TArray<int32> FoamIndices;
    for(int32 I=0;I<V->Effects.Num();++I)if(V->Effects[I].bActive)
    {
        const auto& Effect=V->Effects[I];++Water;
        TestTrue(TEXT("Every reused Undertow water layer expands without changing its palette"),Effect.School==ERogueVFXSchool::Poseidon&&Effect.EndScale>Effect.StartScale);
        if(Effect.Facing==ERogueVFXFacing::Upright)
        {
            ++Foam;FoamIndices.Add(I);
            TestTrue(TEXT("Upright foam is aspect-correct, at most 160 units and retains restrained opacity"),Effect.Size.Equals(FVector2D(Effect.Size.X),.001)&&Effect.Size.X<=160.f&&Effect.EndScale<=1.f&&Effect.Opacity<=.4f);
            TestTrue(TEXT("Foam accents start away from the caster and travel radially outward"),Effect.Origin.Size2D()>100.f&&FVector::DotProduct(Effect.Origin.GetSafeNormal2D(),Effect.Velocity.GetSafeNormal2D())>.999f);
        }
        else TestTrue(TEXT("Ground spiral retains the full 880-unit diameter"),Effect.Size.Equals(FVector2D(880),.001));
    }
    TestEqual(TEXT("Outward pulse retains the bounded four-layer water presentation"),Water,4);
    TestEqual(TEXT("Three independent upright accents accompany the full ground pulse"),Foam,3);
    if(FoamIndices.Num()==3)for(int32 I=0;I<3;++I)TestTrue(TEXT("Foam accents occupy distinct radial origins"),FVector::Dist2D(V->Effects[FoamIndices[I]].Origin,V->Effects[FoamIndices[(I+1)%3]].Origin)>100.f);
    V->Tick(.1f);const float Early=V->Sprites[0]->GetComponentScale().X;
    TArray<FVector> EarlyFeet;
    for(int32 I:FoamIndices){const auto* S=V->Sprites[I].Get();EarlyFeet.Add(S->GetComponentLocation()-URogueArtSpriteComponent::FootOffset(S->GetComponentScale().Y*100.f)-FVector(0,0,4));}
    V->Tick(.2f);TestTrue(TEXT("Rendered water geometry really expands over time"),V->Sprites[0]->GetComponentScale().X>Early);
    for(int32 N=0;N<FoamIndices.Num();++N)
    {
        const int32 I=FoamIndices[N];const auto* S=V->Sprites[I].Get();const auto& E=V->Effects[I];
        const FVector Foot=S->GetComponentLocation()-URogueArtSpriteComponent::FootOffset(S->GetComponentScale().Y*100.f)-FVector(0,0,4);
        TestTrue(TEXT("Actual rendered foam feet translate outward instead of stacking over the caster"),Foot.Size2D()>EarlyFeet[N].Size2D()+20.f&&Foot.Equals(E.Origin+E.Velocity*(E.Age-E.Delay),.01));
    }
    V->Reset();ARogueVFXSystem::PlayPower(W.World,TEXT("Undertow"),FVector::ZeroVector,1300);
    for(const auto& E:V->Effects)if(E.bActive&&E.Facing==ERogueVFXFacing::Upright)TestTrue(TEXT("Maximum-area Undertow cannot enlarge foam beyond the 160-unit bound"),E.Size.X<=160.f&&E.Size.Y<=160.f&&E.EndScale<=1.f);
    V->Reset();ARogueVFXSystem::PlayPower(W.World,TEXT("HexPulse"),FVector::ZeroVector,100);
    for(const auto& Effect:V->Effects)if(Effect.bActive)TestTrue(TEXT("Other vortex effects retain their previous centered, stationary contracting motion"),Effect.EndScale<Effect.StartScale&&Effect.Origin.IsNearlyZero()&&Effect.Velocity.IsNearlyZero());
    const FString Description=D->DescribePower(URogueDivinity::FindPower(TEXT("Undertow")));
    TestTrue(TEXT("Current description reports knockback and its actual upgraded cap"),Description.Contains(TEXT("knock back 150"))&&!Description.Contains(TEXT("pull")));
    return true;
}
#endif
