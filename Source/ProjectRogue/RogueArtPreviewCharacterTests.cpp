#if WITH_DEV_AUTOMATION_TESTS
#include "RogueArtPreviewCharacterComponent.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoguePreviewAnchoringTest,"ProjectRogue.ArtPreview.CharacterFootAnchorsAndTimingProjection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FRoguePreviewAnchoringTest::RunTest(const FString& Parameters)
{
    FRogueAnimationFrame Frame;Frame.UVMin=FVector2D(.21,.36);Frame.UVMax=FVector2D(.53,.64);Frame.Anchor=FVector2D(.39,.615);
    const FVector Foot(739,-281,2);const float Width=700,Height=520;
    for(const FRotator Camera:{FRotator(-60,-90,0),FRotator(-50,-45,0),FRotator(-50,35,0)})for(float Facing:{-1.f,1.f})
    {
        const FTransform T=URogueArtPreviewCharacterComponent::FrameTransform(Frame,Foot,Camera,Facing,Width,Height);
        const FVector2D Center=(Frame.UVMin+Frame.UVMax)*.5,Size=Frame.UVMax-Frame.UVMin;
        const FVector LocalAnchor((Frame.Anchor.X-Center.X)/Size.X*100.,(Frame.Anchor.Y-Center.Y)/Size.Y*100.,0);
        TestTrue(TEXT("Measured foot stays at the exact world contact under camera changes and horizontal flips"),T.TransformPosition(LocalAnchor).Equals(Foot,.001));
        const FVector Normal=T.GetRotation().RotateVector(FVector::UpVector);
        TestTrue(TEXT("Painted plane faces the live camera rather than the production fixed basis"),FVector::DotProduct(Normal,-Camera.Vector())>.9999);
        TestTrue(TEXT("Measured poses retain uniform source-pixel scale without stretching"),FMath::IsNearlyEqual(FMath::Abs(T.GetScale3D().X)*100./Size.X,double(Width),.001)&&FMath::IsNearlyEqual(T.GetScale3D().Y*100./Size.Y,double(Height),.001));
    }
    for(int32 I=0;I<8;++I)
    {
        TestEqual(TEXT("An eight-frame attack projects to four painted frames in source order"),URogueArtPreviewCharacterComponent::MapStudyFrame(ERogueAnimationState::Attack,I,8),8+I/2);
        TestEqual(TEXT("An eight-frame death projects without wrapping back to idle"),URogueArtPreviewCharacterComponent::MapStudyFrame(ERogueAnimationState::Death,I,8),12+I/2);
    }
    TestEqual(TEXT("The nominal midpoint release displays the matching attack pose"),URogueArtPreviewCharacterComponent::MapStudyFrame(ERogueAnimationState::Attack,4,8),10);
    TestEqual(TEXT("Dodge reuses the walk study without inventing new gameplay frames"),URogueArtPreviewCharacterComponent::MapStudyFrame(ERogueAnimationState::Dodge,2,4),6);
    TestEqual(TEXT("Hit presentation uses its specified idle pose"),URogueArtPreviewCharacterComponent::MapStudyFrame(ERogueAnimationState::Hit,3,4),0);
    return true;
}
#endif
