#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWarningSigil.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWarningCastTest,"ProjectRogue.Combat.AuthoritativeWarningCastLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWarningCastTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Cast trace world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    ON_SCOPE_EXIT{World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    Mode->Hero=Hero;Mode->Progression=URogueProgression::CreateTransientProfile(Instance);Mode->StartRun();
    Arena->SetSanctuary(true);Hero->Camera->SetOrthoWidth(1800);
    Hero->Stats.MaxHealth=Hero->Health=1000000.f;
    const auto CheckMaterialClock=[&](ARogueWarningSigil* Warning)
    {
        auto* Material=Cast<UMaterialInstanceDynamic>(Warning->Art->GetMaterial(0));
        float Progress=-1.f,Presentation=-1.f;
        const bool HasProgress=Material&&Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Progress")),Progress);
        const bool HasPresentation=Material&&Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Presentation")),Presentation);
        TestTrue(TEXT("Imported clean material receives the same clock and cast/release/active state as its native footprint"),
            HasProgress&&HasPresentation&&FMath::IsNearlyEqual(Progress,Warning->GetCastProgress(),.0001f)&&Presentation==int32(Warning->GetPresentation()));
        TestEqual(TEXT("Ground warnings stay under actors throughout the actual cast lifecycle"),Warning->Art->TranslucencySortPriority,-10);
    };
    struct FCase{int32 Kind,Pattern;ERogueWarningShape Shape;};
    // Every ordinary special, each elite, both Asterion attacks, and every Warden attack.
    const FCase Cases[]={{2,0,ERogueWarningShape::Lane},{7,0,ERogueWarningShape::Lane},
        {3,0,ERogueWarningShape::Capsule},{9,0,ERogueWarningShape::Capsule},{8,0,ERogueWarningShape::Cone},
        {4,0,ERogueWarningShape::Cone},{10,0,ERogueWarningShape::Lane},{11,0,ERogueWarningShape::Circle},
        {12,0,ERogueWarningShape::Capsule},{12,1,ERogueWarningShape::Ring},
        {5,0,ERogueWarningShape::Circle},{5,1,ERogueWarningShape::Lane},{5,2,ERogueWarningShape::Cone}};
    for(const FCase& Case:Cases)
    {
        Hero->SetActorLocation(FVector(250,0,0));Mode->RunTime+=10.f;
        auto* Enemy=World->SpawnActor<ARogueEnemy>(FVector::ZeroVector,FRotator::ZeroRotator);
        Enemy->Initialize(Case.Kind,1.f);Mode->Enemies.Add(Enemy);
        Enemy->AttackCountdown=Enemy->WardenRecoveryRemaining=Enemy->MinibossRecoveryRemaining=0.f;
        Enemy->MinibossPattern=Case.Pattern;
        if(Case.Kind==9){Enemy->HoundPhase=ERogueHoundPhase::Orbit;Enemy->HoundOrbitAge=4.f;}
        // Use native begin/actor tick paths. No warning-only synthetic duration or shape.
        if(Case.Kind==5)Enemy->BeginWardenWarning(Case.Pattern,Hero->GetActorLocation());
        else if(Case.Kind==12)Enemy->BeginMinibossWarning();
        else Enemy->Tick(0.f);
        const FString Name=FString::Printf(TEXT("Kind %d / pattern %d"),Case.Kind,Case.Pattern);
        const float Duration=Enemy->TelegraphRemaining;
        TArray<ARogueWarningSigil*> Warnings;
        for(auto& Ref:Enemy->AttackWarnings)if(auto* W=Cast<ARogueWarningSigil>(Ref.Get()))Warnings.Add(W);
        if(!TestTrue(Name+TEXT(" creates real cast warnings"),Duration>0.f&&!Warnings.IsEmpty()))
        {Enemy->CancelSpecialAttack();Mode->Enemies.Remove(Enemy);Enemy->Destroy();continue;}
        for(auto* W:Warnings)
        {
            TestTrue(Name+TEXT(" uses required analytic art and captured shape"),W->UsesAnalyticMaterial()&&W->GetShape()==Case.Shape);
            TestTrue(Name+TEXT(" binds source, cast identity and full initial duration"),W->GetCaster()==Enemy&&W->GetCastSerial()==Enemy->GetWarningCastSerial()&&W->GetInitialDuration()==Duration);
            W->Tick(.37f);
            CheckMaterialClock(W);
            TestEqual(Name+TEXT(" independent effect ticks cannot advance the cast"),W->GetCastProgress(),0.f);
        }
        Mode->Phase=ERoguePhase::Paused;Enemy->Tick(.5f);
        for(auto* W:Warnings){W->Tick(.5f);TestEqual(Name+TEXT(" pause holds both clocks"),W->GetCastProgress(),0.f);}
        Mode->Phase=ERoguePhase::Playing;
        for(int32 Quarter=1;Quarter<=3;++Quarter)
        {
            const float TargetRemaining=Duration*(1.f-Quarter*.25f);
            Enemy->Tick(Enemy->TelegraphRemaining-TargetRemaining);
            for(auto* W:Warnings)
            {
                W->Tick(0.f);
                CheckMaterialClock(W);
                TestTrue(Name+TEXT(" fill follows actual quarter-cast timing"),FMath::IsNearlyEqual(W->GetCastProgress(),Quarter*.25f,.0001f));
                TestTrue(Name+TEXT(" remains a live cast until native release"),W->GetPresentation()==ERogueWarningPresentation::Cast&&!W->IsActorBeingDestroyed());
                const bool bLane=Case.Shape==ERogueWarningShape::Lane||Case.Shape==ERogueWarningShape::Capsule;
                const float Extent=W->GetHalfLength()+(Case.Shape==ERogueWarningShape::Capsule?W->GetHalfWidth():0.f);
                const float Start=bLane?-Extent:W->GetInnerRadius(),End=bLane?Extent:W->GetRadius();
                const FVector Filled=W->GetActorTransform().TransformPosition(FVector(FMath::Lerp(Start,End,Quarter*.25f-.05f),0,0));
                const FVector Unfilled=W->GetActorTransform().TransformPosition(FVector(FMath::Lerp(Start,End,Quarter*.25f+.05f),0,0));
                TestTrue(Name+TEXT(" bright region advances through a fixed faint footprint"),W->ContainsPoint(Filled)&&W->ContainsPoint(Unfilled)&&W->IsPointFilled(Filled)&&!W->IsPointFilled(Unfilled));
            }
        }
        // Geometry and progress survive the same world shift as their source.
        const FVector Shift(-32768,32768,0);const FVector Old=Warnings[0]->GetActorLocation();
        Enemy->ApplyWorldOffset(Shift,true);Hero->ApplyWorldOffset(Shift,true);
        for(auto* W:Warnings)W->ApplyWorldOffset(Shift,true);
        TestTrue(Name+TEXT(" rebases captured footprint without resetting time"),Warnings[0]->GetActorLocation().Equals(Old+Shift)&&FMath::IsNearlyEqual(Warnings[0]->GetCastProgress(),.75f,.0001f));
        Enemy->ApplyWorldOffset(-Shift,true);Hero->ApplyWorldOffset(-Shift,true);
        for(auto* W:Warnings)W->ApplyWorldOffset(-Shift,true);
        Enemy->Tick(Enemy->TelegraphRemaining+.00001f);
        for(auto* W:Warnings)
        {
            W->Tick(.25f); // A long release frame must still render the full footprint once.
            CheckMaterialClock(W);
            TestTrue(Name+TEXT(" native activation displays exact 100 percent even after a long tick"),!W->IsActorBeingDestroyed()&&W->GetCastProgress()==1.f&&W->GetPresentation()!=ERogueWarningPresentation::Cast);
        }
        if(Case.Kind==12&&Case.Pattern==1)
        {
            Enemy->Tick(.2f);for(auto* W:Warnings)W->Tick(.1f);
            auto* W=Warnings[0];const auto Band=W->GetActiveRadialBand();
            TestTrue(TEXT("Active stomp displays its actual swept damage band"),W->GetActiveStyle()==ERogueWarningActiveStyle::StompWave&&FMath::IsNearlyEqual(Band.X,140.,.001)&&FMath::IsNearlyEqual(Band.Y,213.,.001));
            TestTrue(TEXT("Moving stomp wave lights current contact, leaving safe center empty"),W->IsPointFilled(Enemy->GetMinibossOrigin()+FVector(190,0,0))&&!W->IsPointFilled(Enemy->GetMinibossOrigin())&&!W->IsPointFilled(Enemy->GetMinibossOrigin()+FVector(300,0,0)));
            Enemy->Tick(.2f);W->Tick(.2f);
            TestTrue(TEXT("Stomp's already passed ground stops glowing"),!W->IsPointFilled(Enemy->GetMinibossOrigin()+FVector(150,0,0)));
        }
        if(Case.Kind==12&&Case.Pattern==0)
        {
            Enemy->Tick(.1f);for(auto* W:Warnings)W->Tick(.1f);
            TestTrue(TEXT("Hornbreaker contact fill follows its real moving actor"),Warnings[0]->GetActiveStyle()==ERogueWarningActiveStyle::ChargeHead&&Warnings[0]->IsPointFilled(Enemy->GetActorLocation()));
        }
        if(Case.Kind==10)
        {
            TestEqual(TEXT("Fissure keeps exactly two rectangular lanes"),Warnings.Num(),2);
            const FVector Gap=(Enemy->EliteLaneCenters[0]+Enemy->EliteLaneCenters[1])*.5f;
            for(auto* W:Warnings)
                TestTrue(TEXT("Release enters live lanes without inventing an early damage flash"),
                    W->GetActiveStyle()==ERogueWarningActiveStyle::FissureLane&&W->GetActiveImpactStrength()==0.f&&!W->ContainsPoint(Gap));
            Hero->ResetForRun();Hero->Stats.MaxHealth=Hero->Health=1000000.f;
            Hero->SetActorLocation(Enemy->EliteLaneCenters[0]);const float Before=Hero->Health;
            Enemy->Tick(.01f);for(auto* W:Warnings)W->Tick(.01f);
            TestTrue(TEXT("First native post-release pulse deals lane damage and flashes both captured lanes"),
                Hero->Health<Before&&Warnings[0]->GetActiveImpactStrength()==1.f&&Warnings[1]->GetActiveImpactStrength()==1.f);
            Mode->Phase=ERoguePhase::Paused;Enemy->Tick(.5f);for(auto* W:Warnings)W->Tick(.5f);
            TestEqual(TEXT("Pause holds the pulse flash"),Warnings[0]->GetActiveImpactStrength(),1.f);Mode->Phase=ERoguePhase::Playing;
            const float After=Hero->Health;Enemy->Tick(.2f);for(auto* W:Warnings)W->Tick(.2f);
            TestTrue(TEXT("Persistent danger remains filled between real half-second pulses without repeated damage"),
                Hero->Health==After&&Warnings[0]->GetActiveImpactStrength()==0.f&&Warnings[0]->IsPointFilled(Enemy->EliteLaneCenters[0]));
            Hero->ResetForRun();Hero->Stats.MaxHealth=1000000.f;Hero->Health=After;
            Hero->SetActorLocation(Gap);Enemy->Tick(.31f);for(auto* W:Warnings)W->Tick(.31f);
            TestTrue(TEXT("Next scheduled pulse flashes while the center gap stays outside both visual footprints"),
                Warnings[0]->GetActiveImpactStrength()==1.f&&Warnings[1]->GetActiveImpactStrength()==1.f&&Hero->Health==After);
            Enemy->Tick(Enemy->EliteActiveRemaining+.001f);for(auto* W:Warnings)W->Tick(.001f);
            for(auto* W:Warnings)TestTrue(TEXT("Expiry removes fissure danger immediately with the real active interval"),W->IsActorBeingDestroyed());
        }
        if(Case.Kind==8)
        {
            Enemy->Sprite->PlayAnimation(ERogueAnimationState::Idle,true);
            TestTrue(TEXT("Pursuit can relocate a completed caster"),Enemy->RelocateForPursuit(FVector(600,200,0)));
            for(auto* W:Warnings)TestTrue(TEXT("Pursuit clears the released overlay at the old location"),W->IsActorBeingDestroyed());
        }
        Enemy->CancelSpecialAttack();
        for(auto* W:Warnings)TestTrue(Name+TEXT(" cancellation removes every casting, released or active overlay"),W->IsActorBeingDestroyed());
        Mode->Enemies.Remove(Enemy);Enemy->Destroy();
    }
    // A new real warning is cancelled immediately by death, without waiting for its duration.
    auto* Caster=World->SpawnActor<ARogueEnemy>();Caster->Initialize(5,1.f);Mode->Enemies.Add(Caster);
    // This is a later final-phase cast: its required complete pattern has
    // already resolved. Fresh-phase lethal-burst protection is tested separately.
    Caster->WardenPhase=3;Caster->bWardenPhasePatternComplete=true;
    Caster->BeginWardenWarning(0,Hero->GetActorLocation());
    auto* DyingWarning=Cast<ARogueWarningSigil>(Caster->AttackWarnings[0].Get());
    Caster->TakeHit(1000000.f,false);
    TestTrue(TEXT("Death clears the bound cast immediately"),Caster->bDead&&DyingWarning->IsActorBeingDestroyed());
    return true;
}
#endif
