#if WITH_DEV_AUTOMATION_TESTS
#include "RogueWorldProjection.h"
#include "RogueRotation.h"
#include "RogueArtPreviewProjection.h"
#include "RogueHero.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueVFX.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueProductionProjectionTest,
    "ProjectRogue.Environment.ProductionCameraSpriteAnchorsAndScreenInput",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueProductionProjectionTest::RunTest(const FString& Parameters)
{
    if(!GEngine)return false;
    const auto Options=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Options);
    if(!World)return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    auto* Hero=World->SpawnActor<ARogueHero>();if(!Hero)return false;
    auto* Camera=Hero->Camera.Get();auto* Sprite=Hero->Sprite.Get();
    TestTrue(TEXT("Production camera uses the approved orientation"),Camera->GetRelativeRotation().Equals(FRotator(-50,-45,0),.001f));
    TestTrue(TEXT("Camera looks exactly at the gameplay foot origin"),
        (Camera->GetRelativeLocation()+Camera->GetForwardVector()*2000.f).IsNearlyZero(.001f));
    TestTrue(TEXT("Orthographic camera explicitly preserves horizontal width"),
        Camera->ProjectionMode==ECameraProjectionMode::Orthographic&&Camera->bOverrideAspectRatioAxisConstraint&&
        Camera->AspectRatioAxisConstraint==AspectRatio_MaintainXFOV&&FMath::IsNearlyEqual(Camera->OrthoWidth,1500.f));
    const FVector Right=Camera->GetRightVector(),Up=Camera->GetUpVector();
    const FVector GroundUp=Up.GetSafeNormal2D();
    for(const FVector2D Screen:{FVector2D(1,0),FVector2D(-1,0),FVector2D(0,-1),FVector2D(0,1),FVector2D(.6,.8)})
    {
        const FVector Move=RogueWorldProjection::ScreenMoveToWorld(Screen);
        TestTrue(TEXT("Screen-relative movement keeps its world speed and ground plane"),
            FMath::IsNearlyEqual(Move.Size(),Screen.Size(),.0001)&&FMath::IsNearlyZero(Move.Z));
        TestTrue(TEXT("Movement direction follows actual camera horizontal axes"),
            FMath::IsNearlyEqual(FVector::DotProduct(Move,Right),Screen.X,.0001)&&
            FMath::IsNearlyEqual(FVector::DotProduct(Move,GroundUp),-Screen.Y,.0001));
    }
    TestTrue(TEXT("Saved zoom default maps to the approved view without changing its numeric setting"),
        FMath::IsNearlyEqual(RogueWorldProjection::CameraWidthFromPreference(1030.f),1500.f,.001f));
    TestTrue(TEXT("Saved zoom ratios remain proportional"),
        FMath::IsNearlyEqual(RogueWorldProjection::CameraWidthFromPreference(760.f)/RogueWorldProjection::CameraWidthFromPreference(1500.f),760.f/1500.f,.00001f));
    const FVector2D AxisX(FVector::DotProduct(FVector::ForwardVector,Right),-FVector::DotProduct(FVector::ForwardVector,Up));
    TestTrue(TEXT("Ground axes project at the approved architectural slope"),
        FMath::IsNearlyEqual(FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(AxisX.Y,AxisX.X))),37.4537,.002));

    // Sample original production human/enemy/wolf profiles, not preview studies.
    for(const FName Id:{FName(TEXT("HopliteSpear")),FName(TEXT("Shade")),FName(TEXT("StyxWolfSword")),FName(TEXT("Boss"))})
    {
        if(!TestTrue(TEXT("Original production animation profile remains resolvable"),Sprite->SetAnimationProfile(Id)))continue;
        TestFalse(TEXT("Production never substitutes painted study character art"),Sprite->GetAnimationProfile()->Texture.ToString().Contains(TEXT("ArtPreview")));
        for(const auto State:{ERogueAnimationState::Idle,ERogueAnimationState::Move,ERogueAnimationState::Attack,ERogueAnimationState::Death})
        {
            Sprite->PlayAnimation(State,true);
            const auto* Clip=Sprite->GetAnimationProfile()->FindClip(State);if(!Clip)continue;
            for(int32 Frame=0;Frame<Clip->FrameCount;++Frame)
            {
                for(const float Sign:{-1.f,1.f})
                {
                    Sprite->SetWorldFacing(Right*Sign);
                    const auto Layout=Sprite->GetAnimationProfile()->GetFrameLayout(Sprite->GetFrameIndex());
                    const FVector2D Pivot=(Layout.Anchor-Layout.UVMin)/(Layout.UVMax-Layout.UVMin);
                    const FVector Foot=Sprite->GetRelativeTransform().TransformPosition(FVector((Pivot.X-.5)*100,(Pivot.Y-.5)*100,0));
                    TestTrue(TEXT("Every flipped production pose preserves its measured foot anchor"),Foot.Equals(FVector(0,0,2),.01));
                    TestTrue(TEXT("Existing character art faces camera with its top upright"),
                        FVector::DotProduct(Sprite->GetComponentQuat().GetAxisZ(),-Camera->GetForwardVector())>.9999&&
                        FVector::DotProduct(-Sprite->GetComponentQuat().GetAxisY(),Up)>.9999);
                    TestTrue(TEXT("Attack facing follows screen direction instead of world X"),Sprite->GetRelativeScale3D().X*Sign>0);
                }
                Sprite->AdvanceAnimation(Clip->Duration()/Clip->FrameCount+.0001f);
            }
        }
    }
    for(int32 Heading=0;Heading<360;Heading+=45)
    {
        const FVector Direction=FVector::ForwardVector.RotateAngleAxis(Heading,FVector::UpVector);
        const FVector2D Expected(FVector::DotProduct(Direction,Right),-FVector::DotProduct(Direction,Up));
        TestTrue(TEXT("Travel effects use actual camera projection"),ARogueVFXSystem::ProjectDirection(Direction).Equals(Expected,.0001));
        const auto Ground=ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing::Ground,Heading);
        TestTrue(TEXT("Hostile ground coverage stays in gameplay XY"),Ground.GetAxisZ().Equals(FVector::UpVector,.0001));
        const FVector Turned=Direction.RotateAngleAxis(RogueRotation::CounterClockwise(10.f),FVector::UpVector);
        const FVector Tangent=RogueRotation::CounterClockwiseTangent(Direction);
        const FVector2D After(FVector::DotProduct(Turned,Right),-FVector::DotProduct(Turned,Up));
        const FVector2D ScreenTangent(FVector::DotProduct(Tangent,Right),-FVector::DotProduct(Tangent,Up));
        TestTrue(TEXT("Shared rotation convention turns counterclockwise from every projected heading"),Expected.X*After.Y-Expected.Y*After.X<0.f);
        TestTrue(TEXT("Shared tangent follows the same screen counterclockwise direction"),Expected.X*ScreenTangent.Y-Expected.Y*ScreenTangent.X<0.f);
    }
    const FVector2D Anchor(.27,.91);const float W=120,H=260;
    const FTransform Prop(URogueArtSpriteComponent::BillboardRotation(),URogueArtSpriteComponent::AnchorOffset(W,H,Anchor),FVector(W/100,H/100,1));
    TestTrue(TEXT("Asymmetric scenery anchors remain grounded in the same basis"),
        Prop.TransformPosition(FVector((Anchor.X-.5)*100,(Anchor.Y-.5)*100,0)).Equals(FVector(0,0,2),.001));
    for(const auto Sample:{TPair<float,FVector2D>(490.f,RogueArtPreviewProjection::FootUV()),TPair<float,FVector2D>(235.f,FVector2D(.5,.93))})
    {
        const FVector Clearance=RogueWorldProjection::GroundClearanceOffset(Sample.Key,Sample.Value);
        const FVector Center=RogueWorldProjection::AnchorOffset(200,Sample.Key,Sample.Value)+Clearance;
        const FVector Bottom=Center-RogueWorldProjection::Up()*(Sample.Key*.5f);
        TestTrue(TEXT("Entire environment rectangle clears the opaque ground including low arch bases"),Bottom.Z>=1.999f);
        TestTrue(TEXT("Depth clearance cannot move painted feet or architecture axes on screen"),
            FMath::IsNearlyZero(FVector::DotProduct(Clearance,Right),.001)&&FMath::IsNearlyZero(FVector::DotProduct(Clearance,Up),.001));
    }
    return true;
}
#endif
