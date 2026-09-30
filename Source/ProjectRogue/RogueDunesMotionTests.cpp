#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueWarningSigil.h"
#include "RogueProgression.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueDunesAnimation.h"
#include "RogueWorldProjection.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

namespace
{
struct FDunesMotionWorld
{
    UWorld* World=nullptr;ARogueGameMode* Mode=nullptr;ARogueHero* Hero=nullptr;
    FDunesMotionWorld()
    {
        const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
        World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
        auto* GI=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=GI;World->SetGameInstance(GI);
        World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
        Mode=World->GetAuthGameMode<ARogueGameMode>();Hero=World->SpawnActor<ARogueHero>();auto* Arena=World->SpawnActor<ARogueArena>();
        World->InitializeActorsForPlay(FURL());World->BeginPlay();Mode->Hero=Hero;
        Mode->Progression=URogueProgression::CreateTransientProfile(GI);Mode->StartRun();
        Arena->SetSanctuary(true);Mode->Phase=ERoguePhase::Playing;Hero->Stats.MaxHealth=Hero->Health=100000.f;
        Hero->SetActorLocation(FVector(230,0,0));
    }
    ~FDunesMotionWorld(){World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueDunesMotionLifecycleTest,"ProjectRogue.AshenDunes.AuthoredAnimationLifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueDunesMotionLifecycleTest::RunTest(const FString& Parameters)
{
    FDunesMotionWorld W;
    constexpr float Step=1.f/60.f;
    for(int32 Kind=ARogueEnemy::DuneHopliteKind;Kind<=ARogueEnemy::TalosKind;++Kind)
    {
        auto* E=W.World->SpawnActor<ARogueEnemy>(FVector::ZeroVector,FRotator::ZeroRotator);E->Initialize(Kind,1.f);
        const FString Label=FString::Printf(TEXT("Kind %d: "),Kind);
        if(!TestTrue(*(Label+TEXT("uses its authored animation sheet")),E->DunesArt&&E->DunesArt->GetArtTexture()&&
            E->DunesArt->GetArtTexture()->GetPathName().Contains(TEXT("/Animation/"))))return false;
        E->DunesRecoveryRemaining=0;E->AttackCountdown=100;E->MoveSpeed=0;E->bDunesMoving=false;
        TSet<int32> Idle,Walk,Warn,Release,Recovery,Death;
        bool bAnchored=true,bNoWholeBodyTransform=true,bAuthoredUV=true;
        const auto Record=[&](TSet<int32>& Frames)
        {
            Frames.Add(E->GetDunesVisualPose());const auto Region=RogueDunesAnimation::Region(E->DunesArtName,E->GetDunesVisualPose());
            bAuthoredUV&=E->DunesArt->GetUVMin().Equals(Region.UVMin)&&E->DunesArt->GetUVSize().Equals(Region.UVSize);
            FVector2D Anchor=Region.Anchor;if(E->DunesArt->GetRelativeScale3D().X<0)Anchor.X=1.-Anchor.X;
            const auto Size=E->GetDunesArtDimensions();
            const FVector Expected=URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Anchor)+RogueWorldProjection::GroundClearanceOffset(Size.Y,Anchor);
            bAnchored&=E->DunesArt->GetRelativeLocation().Equals(Expected,.05f);
            const FVector Scale=E->DunesArt->GetRelativeScale3D();
            bNoWholeBodyTransform&=FMath::IsNearlyEqual(FMath::Abs(Scale.X)*100.f,Size.X,.05f)&&FMath::IsNearlyEqual(Scale.Y*100.f,Size.Y,.05f)&&
                E->DunesArt->GetRelativeRotation().Equals(URogueArtSpriteComponent::BillboardRotation(),.05f);
        };
        for(int32 I=0;I<42;++I){E->Tick(Step);Record(Idle);}
        E->MoveSpeed=110.f;W.Hero->SetActorLocation(FVector(520,0,0));
        for(int32 I=0;I<42;++I){E->Tick(Step);Record(Walk);}
        TestTrue(*(Label+TEXT("idle and movement use multiple authored poses")),Idle.Num()>=2&&Walk.Num()>=2);
        E->SetActorLocation(FVector::ZeroVector);W.Hero->SetActorLocation(FVector(230,0,0));E->BeginDunesWarning();
        const float WarningDuration=E->TelegraphRemaining;const int32 RepeatCount=E->DunesStepCount;
        E->Tick(.25f);Record(Warn);
        const int32 PausedPose=E->GetDunesVisualPose();const float PausedAge=E->DunesVisualAge,PausedWarning=E->TelegraphRemaining;
        const FTransform PausedArt=E->DunesArt->GetRelativeTransform();
        W.Mode->Phase=ERoguePhase::Paused;E->Tick(4.f);
        TestTrue(*(Label+TEXT("pause preserves attack clocks, authored pose and anchor")),
            E->GetDunesVisualPose()==PausedPose&&E->DunesVisualAge==PausedAge&&E->TelegraphRemaining==PausedWarning&&E->DunesArt->GetRelativeTransform().Equals(PausedArt));
        W.Mode->Phase=ERoguePhase::Playing;
        const FVector Shift(15000,-24000,0);const auto Before=E->DunesFootprints;
        E->ApplyWorldOffset(Shift,true);for(auto& Ref:E->AttackWarnings)if(auto* Warning=Ref.Get())Warning->ApplyWorldOffset(Shift,true);E->UpdateDunesArt(0);
        TestTrue(*(Label+TEXT("rebasing preserves pose and translates committed footprint once")),E->GetDunesVisualPose()==PausedPose&&
            !Before.IsEmpty()&&E->DunesFootprints[0].A.Equals(Before[0].A+Shift));
        E->ApplyWorldOffset(-Shift,true);for(auto& Ref:E->AttackWarnings)if(auto* Warning=Ref.Get())Warning->ApplyWorldOffset(-Shift,true);
        float Elapsed=.25f;int32 Releases=0;bool WasActive=false;bool Completed=false;
        for(int32 I=0;I<900;++I)
        {
            E->Tick(Step);Elapsed+=Step;
            if(E->TelegraphRemaining>0)Record(Warn);
            if(E->DunesActiveRemaining>0)
            {
                Record(Release);
                if(!WasActive)
                {
                    ++Releases;
                    if(Releases==1)TestTrue(*(Label+TEXT("animation does not shorten the original warning")),Elapsed>=WarningDuration-.001f&&Elapsed<=WarningDuration+Step+.001f);
                }
            }
            WasActive=E->DunesActiveRemaining>0;
            if(E->DunesRecoveryRemaining>0)
            {
                Record(Recovery);E->AttackCountdown=100;
                if(E->DunesRecoveryRemaining<=Step+.001f){Completed=true;break;}
            }
        }
        TestTrue(*(Label+TEXT("full sequence reaches recovery with every original repeat")),Completed&&Releases==RepeatCount);
        TestTrue(*(Label+TEXT("anticipation, release and recovery each use authored motion")),Warn.Num()>=2&&Release.Num()>=2&&Recovery.Num()>=2);
        E->BeginDunesWarning();E->Tick(.3f);E->CancelSpecialAttack();E->UpdateDunesArt(0);
        TestTrue(*(Label+TEXT("cancel removes committed danger without leaving an attack pose")),E->AttackWarnings.IsEmpty()&&E->DunesProjectiles.IsEmpty()&&!E->HasCommittedAttack()&&E->GetDunesVisualPose()<4);
        E->Die(true);W.Mode->bVictoryPending=false;W.Mode->Phase=ERoguePhase::Playing;
        E->Tick(.1f);Record(Death);const int32 DeathPose=E->GetDunesVisualPose();const float DeathRemaining=E->DeathRemaining;
        W.Mode->Phase=ERoguePhase::Paused;E->Tick(2.f);
        TestTrue(*(Label+TEXT("pause also freezes the corpse animation")),E->GetDunesVisualPose()==DeathPose&&E->DeathRemaining==DeathRemaining);
        W.Mode->Phase=ERoguePhase::Playing;
        for(int32 I=0;I<120&&!E->IsActorBeingDestroyed();++I){E->Tick(Step);Record(Death);}
        TestTrue(*(Label+TEXT("death uses more than one pose and completes cleanly")),Death.Num()>=2&&E->IsActorBeingDestroyed());
        TestTrue(*(Label+TEXT("all authored poses select their real atlas frames with stable grounding and no whole-image rotation or squash")),bAuthoredUV&&bAnchored&&bNoWholeBodyTransform);
        W.Mode->bVictoryPending=false;W.Mode->Phase=ERoguePhase::Playing;W.Hero->Health=W.Hero->Stats.MaxHealth;
    }
    // The fallen column bodies must occupy the warned lanes, with complete
    // longitudinal coverage and no solid-looking cross-lane safe-gap intrusion.
    // Sanctuary props clip two of these lanes before geometry is created. This
    // focused congruence fixture needs open ground for all three full lanes;
    // rendered expedition clips independently retain real terrain clipping.
    for(TActorIterator<ARogueArena> It(W.World);It;++It)It->Destroy();
    auto* Talos=W.World->SpawnActor<ARogueEnemy>(FVector(-200,0,0),FRotator::ZeroRotator);Talos->Initialize(ARogueEnemy::TalosKind,1.f);
    W.Hero->SetActorLocation(FVector::ZeroVector);Talos->DunesRecoveryRemaining=0;Talos->DunesPhase=2;Talos->DunesPattern=0;Talos->BeginDunesWarning();
    TestEqual(TEXT("Column fixture captures its three actual lanes"),Talos->DunesFootprints.Num(),3);
    TestTrue(TEXT("Every column piece has a matching lane and span"),Talos->DunesColumns.Num()>=3&&
        Talos->DunesColumnLanes.Num()==Talos->DunesColumns.Num()&&Talos->DunesColumnSpans.Num()==Talos->DunesColumns.Num());
    Talos->TelegraphRemaining=0;Talos->ReleaseDunesAttack();Talos->UpdateDunesArt(0);
    for(int32 Lane=0;Lane<Talos->DunesFootprints.Num();++Lane)
    {
        const auto& F=Talos->DunesFootprints[Lane];float PreviousEnd=0;int32 Pieces=0;
        for(int32 I=0;I<Talos->DunesColumns.Num();++I)if(Talos->DunesColumnLanes[I]==Lane)
        {
            const auto Span=Talos->DunesColumnSpans[I];const auto Size=Talos->DunesColumnSizes[I];const auto* Art=Talos->DunesColumns[I].Get();
            TestTrue(TEXT("Column spans meet without hidden gaps or overlap"),FMath::IsNearlyEqual(Span.X,PreviousEnd,.001f)&&Span.Y>Span.X);
            TestTrue(TEXT("Column piece preserves aspect while fitting the captured lane width and length"),
                Size.X<=2.f*F.Radius+.01f&&FMath::IsNearlyEqual(Size.Y,FVector::Dist2D(F.A,F.B)*(Span.Y-Span.X),.05f));
            TestTrue(TEXT("Impact body center lands on its exact assigned warning span"),
                Art->GetComponentLocation().Equals(FMath::Lerp(F.A,F.B,(Span.X+Span.Y)*.5)+FVector(0,0,8),.05f));
            for(const FVector Corner:{FVector(-50,-50,0),FVector(-50,50,0),FVector(50,-50,0),FVector(50,50,0)})
            {
                const FVector P=Art->GetComponentTransform().TransformPosition(Corner),Aim=(F.B-F.A).GetSafeNormal2D(),Offset=P-F.A;
                const float Along=FVector::DotProduct(Offset,Aim),Across=FMath::Abs(Offset.X*Aim.Y-Offset.Y*Aim.X);
                TestTrue(TEXT("Fallen artwork corners stay inside their actual damage lane"),Along>=-.05f&&Along<=FVector::Dist2D(F.A,F.B)+.05f&&Across<=F.Radius+.05f);
            }
            PreviousEnd=Span.Y;++Pieces;
        }
        TestTrue(TEXT("Every warned lane is covered end-to-end by its column pieces"),Pieces>0&&FMath::IsNearlyEqual(PreviousEnd,1.f,.001f));
    }
    Talos->CancelSpecialAttack();TestTrue(TEXT("Cancelling columns clears artwork and all span mappings"),Talos->DunesColumns.IsEmpty()&&Talos->DunesColumnLanes.IsEmpty()&&Talos->DunesColumnSpans.IsEmpty());
    return true;
}
#endif
