#if WITH_DEV_AUTOMATION_TESTS
#include "RogueRimeWardVisual.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueProgression.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueRimeWardVisualTest,"ProjectRogue.Combat.RimeWardPersistentVisualLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueRimeWardVisualTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World)return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    UGameInstance* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    ON_SCOPE_EXIT {World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();
    if(!World->SetGameMode(FURL()))return false;
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();
    auto* Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    if(!Mode||!Hero||!Arena)return false;
    auto* Profile=NewObject<URogueProgression>(Instance);Mode->Progression=Profile;Mode->Hero=Hero;
    Mode->Phase=ERoguePhase::Preparation;Profile->SelectCharacter(TEXT("FallenHoplite"));Mode->StartRun();
    TestFalse(TEXT("The isolated fixture cannot save a human profile"),Profile->IsPersistentProfile());
    Arena->SetSanctuary(true);Mode->BoonRanks.Init(0,URogueDivinity::GetDefinitions().Num());
    Mode->BoonRarities.Init(ERogueRarity::Common,URogueDivinity::GetDefinitions().Num());
    Mode->Divinity->Reset();Hero->ResetForRun();Hero->Stats=FRogueStats();Hero->Health=100.f;Mode->Phase=ERoguePhase::Playing;
    const int32 Index=URogueDivinity::FindPower(TEXT("RimeWard"));Mode->BoonRanks[Index]=1;
    const float Delay=Mode->Divinity->GetRimeWardRechargeDuration();
    Mode->Divinity->Tick(Delay-.01f);
    auto* Visual=Mode->Divinity->GetRimeWardVisual();
    if(!TestNotNull(TEXT("Owning the power creates its one bounded presentation actor"),Visual))return false;
    TestFalse(TEXT("No bubble claims protection before the actual recharge completes"),Visual->GetPresentation().bBubbleVisible);
    Mode->Divinity->Tick(.02f);
    TestTrue(TEXT("The bubble becomes visible in the exact tick protection is earned"),Mode->Divinity->IsRimeWardReady()&&Visual->GetPresentation().bBubbleVisible);
    TestTrue(TEXT("Ready begins the short ice formation"),Visual->GetPresentation().bForming&&Visual->GetPresentation().Formations==1);
    Visual->Tick(.5f);
    TestTrue(TEXT("The formed bubble persists indefinitely without replaying readiness"),Visual->GetPresentation().bBubbleVisible&&!Visual->GetPresentation().bForming);
    Visual->Tick(20.f);Visual->Synchronize();
    TestEqual(TEXT("Idle animation is not another shield or repeated formation"),Visual->GetPresentation().Formations,1);
    TestTrue(TEXT("Idle rotation follows the screen-counterclockwise convention"),Visual->GetPresentation().RotationRadians<0.f);
    const FVector Before=Visual->GetPresentation().Center,Move(120,-85,0);
    Hero->AddActorWorldOffset(Move);Visual->Tick(0.f);
    TestTrue(TEXT("The shell follows moving feet without drifting the hero"),(Visual->GetPresentation().Center-Before).Equals(Move,.01));
    Hero->SetActorHiddenInGame(true);Visual->Synchronize();TestFalse(TEXT("Hidden actors do not leave floating shields"),Visual->GetPresentation().bBubbleVisible);
    Hero->SetActorHiddenInGame(false);Visual->Synchronize();TestEqual(TEXT("Unhiding a protected hero does not reacquire the shield"),Visual->GetPresentation().Formations,1);

    Mode->Phase=ERoguePhase::Paused;
    const float Rotation=Visual->GetPresentation().RotationRadians;Visual->Tick(20.f);Mode->Divinity->Tick(20.f);
    TestTrue(TEXT("Menus preserve a ready bubble and pause its motion"),Visual->GetPresentation().bBubbleVisible&&Visual->GetPresentation().RotationRadians==Rotation);
    Mode->Phase=ERoguePhase::Playing;
    Hero->ReceiveDamage(0);Hero->ReceiveDamage(-50);Hero->TryDodge();Hero->ReceiveDamage(500);
    TestTrue(TEXT("Zero, negative and dodged hits cannot consume or shatter the ward"),Mode->Divinity->IsRimeWardReady()&&Visual->GetPresentation().Shatters==0&&Hero->Health==100);
    Hero->Tick(1.f);Hero->ReceiveDamage(500);
    TestTrue(TEXT("One actual absorbed lethal hit removes the shell immediately"),!Visual->GetPresentation().bBubbleVisible&&!Mode->Divinity->IsRimeWardReady()&&Hero->Health==100);
    TestTrue(TEXT("Only actual absorption produces the bounded ice burst"),Visual->GetPresentation().Shatters==1&&Visual->GetPresentation().VisibleFragments>0&&Visual->GetPresentation().VisibleFragments<=12);
    Hero->ReceiveDamage(10);
    TestTrue(TEXT("The next eligible hit damages health without replaying a shatter"),Hero->Health==90&&Visual->GetPresentation().Shatters==1);
    const FVector Shatter=Visual->ShatterOrigin,Offset(15360,-30720,0);
    Hero->ApplyWorldOffset(Offset,true);Visual->ApplyWorldOffset(Offset,true);Visual->Tick(.1f);
    TestTrue(TEXT("The burst retains its captured world origin across rebasing"),Visual->ShatterOrigin.Equals(Shatter+Offset,.01));
    Visual->Tick(.5f);TestEqual(TEXT("Fragments finish instead of persisting through recharge"),Visual->GetPresentation().VisibleFragments,0);
    Mode->Phase=ERoguePhase::Paused;Mode->Divinity->Tick(20.f);
    TestFalse(TEXT("Paused time cannot silently recharge a consumed ward"),Mode->Divinity->IsRimeWardReady());
    Mode->Phase=ERoguePhase::Playing;Mode->Divinity->Tick(Delay+.01f);
    TestTrue(TEXT("The same visual re-forms after a full safe interval"),Mode->Divinity->GetRimeWardVisual()==Visual&&Visual->GetPresentation().Formations==2&&Visual->GetPresentation().bBubbleVisible);
    Hero->ReceiveDamage(500);
    TestTrue(TEXT("Existing hit invulnerability cannot consume a newly ready ward"),Mode->Divinity->IsRimeWardReady()&&Visual->GetPresentation().Shatters==1);

    // Isolate the renderer's zero-detail contract without creating or saving preferences.
    Visual->DetailStrength=0.f;Visual->UpdateVisuals();
    TestTrue(TEXT("Zero detail retains the essential ready outline"),Visual->GetPresentation().bBubbleVisible&&Visual->GetPresentation().DetailStrength==0.f);
    float MaterialDetail=-1.f;
    if(TestNotNull(TEXT("Production pixel ice material is imported"),Visual->BubbleMaterial.Get()))
    {
        Visual->BubbleMaterial->GetScalarParameterValue(FMaterialParameterInfo(TEXT("DetailStrength")),MaterialDetail);
        TestEqual(TEXT("The live material receives zero decorative detail"),MaterialDetail,0.f);
    }
    TestTrue(TEXT("Ward planes cannot create gameplay overlaps"),Visual->Bubble->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&!Visual->Bubble->GetGenerateOverlapEvents());
    TestTrue(TEXT("Both authored shield sounds participate in the existing SFX mix"),FRogueAudio::GetSupportedCues().Contains(TEXT("RimeWardReady"))&&FRogueAudio::GetSupportedCues().Contains(TEXT("RimeWardShatter")));
    Mode->BoonRanks[Index]=0;Visual->Synchronize();
    TestTrue(TEXT("Removing the power silently clears the bubble"),!Visual->GetPresentation().bBubbleVisible&&Visual->GetPresentation().Shatters==1);
    Mode->BoonRanks[Index]=1;Mode->Divinity->Tick(.01f);Hero->Health=0;Visual->Synchronize();
    TestTrue(TEXT("Death clears protection art without faking an absorbed hit"),!Visual->GetPresentation().bBubbleVisible&&Visual->GetPresentation().VisibleFragments==0&&Visual->GetPresentation().Shatters==1);
    Mode->Divinity->Reset();
    TestTrue(TEXT("A run reset destroys the old visual and releases its weak reference"),!Mode->Divinity->GetRimeWardVisual()&&Visual->IsActorBeingDestroyed());
    return true;
}
#endif
