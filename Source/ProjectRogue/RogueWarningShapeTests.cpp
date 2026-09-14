#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWarningSigil.h"
#include "RogueEnemy.h"
#include "RogueProjectile.h"
#include "RogueGameMode.h"
#include "RogueWorldInteraction.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWarningShapeTest,"ProjectRogue.Combat.WarningShapesMatchAttacksPauseAndRebase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRogueWarningShapeTest::RunTest(const FString&)
{
    if(!GEngine)return false;
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestNotNull(TEXT("Warning fixture world"),World))return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    auto* Instance=NewObject<UGameInstance>(GEngine);Context.OwningGameInstance=Instance;World->SetGameInstance(Instance);
    World->GetWorldSettings()->DefaultGameMode=ARogueGameMode::StaticClass();World->SetGameMode(FURL());
    World->InitializeActorsForPlay(FURL());World->BeginPlay();
    auto* Mode=World->GetAuthGameMode<ARogueGameMode>();Mode->Phase=ERoguePhase::Playing;
    const FVector Origin(70,-90,0),Aim=FVector(1,2,0).GetSafeNormal2D();
    auto* Cone=ARogueWarningSigil::SpawnCone(World,Origin,Aim,ARogueEnemy::EliteBashRange,ARogueEnemy::EliteBashHalfAngle,2.f,FLinearColor::Red);
    auto* Capsule=ARogueWarningSigil::SpawnLane(World,Origin,Origin+Aim*420.f,45.f,2.f,FLinearColor::Red,true);
    auto* Lane=ARogueWarningSigil::SpawnLane(World,Origin-Aim*330.f,Origin+Aim*330.f,45.f,2.f,FLinearColor::Red);
    auto* Ring=ARogueWarningSigil::SpawnRing(World,Origin,ARogueEnemy::AsterionStompInnerRadius,ARogueEnemy::AsterionStompOuterRadius,2.f,FLinearColor::Red);
    auto* Disc=ARogueWarningSigil::Spawn(World,Origin,165.f,2.f,FLinearColor::Red);
    bool ConeMatches=true,CapsuleMatches=true;
    for(int32 Y=-400;Y<=400;Y+=37)for(int32 X=-400;X<=500;X+=37)
    {
        const FVector P=Origin+FVector(X,Y,0);float Fraction=0;
        ConeMatches&=Cone->ContainsPoint(P)==ARogueEnemy::PointInCone(Origin,Aim,P,ARogueEnemy::EliteBashRange,ARogueEnemy::EliteBashHalfAngle);
        CapsuleMatches&=Capsule->ContainsPoint(P)==ARogueProjectile::SegmentHitsCircle(Origin,Origin+Aim*420.f,P,45.f,Fraction);
    }
    TestTrue(TEXT("Filled cone matches actual enemy cone hit test across the grid"),ConeMatches);
    TestTrue(TEXT("Charge capsule matches the swept attack hit test"),CapsuleMatches);
    const FVector Across(-Aim.Y,Aim.X,0);
    TestTrue(TEXT("Fissure covers its full rectangular end corner"),Lane->ContainsPoint(Origin+Aim*329.f+Across*44.f));
    TestFalse(TEXT("Fissure does not invent rounded corner damage"),Lane->ContainsPoint(Origin+Aim*331.f));
    TestFalse(TEXT("Miniboss inner safe zone stays visibly empty"),Ring->ContainsPoint(Origin+Aim*139.f));
    TestTrue(TEXT("Miniboss warning covers the swept stomp annulus"),Ring->ContainsPoint(Origin+Aim*250.f));
    TestFalse(TEXT("Stomp warning stops at its outer radius"),Ring->ContainsPoint(Origin+Aim*391.f));
    TestTrue(TEXT("Grave seal warns its unchanged circular footprint"),Disc->ContainsPoint(Origin+Aim*164.f));
    TestFalse(TEXT("Grave seal leaves outside ground unmarked"),Disc->ContainsPoint(Origin+Aim*166.f));
    Mode->Phase=ERoguePhase::Paused;const float Before=Cone->GetRemainingTime();Cone->Tick(.6f);
    TestEqual(TEXT("Pause freezes the committed warning"),Cone->GetRemainingTime(),Before);
    Mode->Phase=ERoguePhase::Playing;Cone->Tick(.6f);
    TestTrue(TEXT("Warning keeps the caster's original release time"),FMath::IsNearlyEqual(Cone->GetRemainingTime(),1.4f));
    const FVector Shift(-32768,32768,0),Inside=Origin+Aim*100.f;
    Cone->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("Rebasing preserves the warned ground geometry"),Cone->ContainsPoint(Inside+Shift));
    TestFalse(TEXT("Old world coordinates no longer contain the rebased warning"),Cone->ContainsPoint(Inside));
    Cone->Tick(1.5f);TestTrue(TEXT("Expired warning is removed"),Cone->IsActorBeingDestroyed());
    for(ERogueWorldSite Kind:{ERogueWorldSite::Treasure,ERogueWorldSite::Shrine,ERogueWorldSite::TempleTrial,ERogueWorldSite::CursedAltar,ERogueWorldSite::BurialTrial})
    {
        auto* Site=World->SpawnActor<ARogueWorldInteractable>(Origin,FRotator::ZeroRotator);
        Site->Initialize(FIntPoint(17,23),Kind,false);
        TestTrue(TEXT("Visual platform marker shifts upward on ground"),FVector::DotProduct(Site->Halo->GetRelativeLocation(),RogueWorldProjection::Up())>2.f);
        TestTrue(TEXT("Visual marker leaves the logical interaction center intact"),Site->GetActorLocation().Equals(Origin));
        TestEqual(TEXT("Visual marker preserves interaction range"),ARogueWorldInteractable::InteractionRadius,220.f);
        TestEqual(TEXT("Visual marker preserves saved site identity"),Site->SiteId,FIntPoint(17,23));
        Site->Destroy();
    }
    World->EndPlay(EEndPlayReason::Quit);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    return true;
}
#endif
