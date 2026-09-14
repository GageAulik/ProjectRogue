#if WITH_DEV_AUTOMATION_TESTS
#include "RogueSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueAnimationProfile.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueSpriteLocomotionTest,"ProjectRogue.Animation.LocomotionHysteresisAndCommittedFacing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueWolfAnimationTest,"ProjectRogue.Animation.WolfWholeSheetClipsAndAnchors",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FRogueSpriteLocomotionTest::RunTest(const FString& Parameters)
{
    if(!GEngine) return false;
    const auto Settings=UWorld::InitializationValues().AllowAudioPlayback(false).RequiresHitProxies(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Settings);
    if(!World) return false;
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    AActor* Owner=World->SpawnActor<AActor>();
    if(!Owner) return false;
    // Match Hero/Enemy/Summon: measured visual offsets belong to a child sprite.
    // Making the sprite the actor root converts each pose offset into false movement.
    auto* Root=NewObject<USceneComponent>(Owner); Owner->SetRootComponent(Root); Root->RegisterComponent();
    auto* Sprite=NewObject<URogueSpriteComponent>(Owner); Sprite->SetupAttachment(Root); Sprite->RegisterComponent();
    TestTrue(TEXT("Fixture uses the actual enemy animation component"),Sprite->SetAnimationProfile(TEXT("Shade")));
    const auto Step=[&](FVector Movement,float Dt)
    {
        const FVector ExpectedPosition=Owner->GetActorLocation()+RogueWorldProjection::ScreenMoveToWorld(FVector2D(Movement.X,Movement.Y));
        Owner->SetActorLocation(ExpectedPosition);
        Sprite->TickComponent(Dt,LEVELTICK_All,nullptr);
        TestTrue(TEXT("Measured pose changes never move the gameplay owner"),Owner->GetActorLocation().Equals(ExpectedPosition,.001f));
    };
    for(int32 I=0;I<40;++I) Step(FVector(I%2?.1f:-.1f,0,0),.1f);
    TestTrue(TEXT("One-unit-per-second separation drift stays idle and keeps facing"),Sprite->AnimationState==ERogueAnimationState::Idle&&Sprite->Facing==1.f);
    Step(FVector(0,20,0),.1f);
    TestTrue(TEXT("Real vertical pursuit enters movement immediately"),Sprite->AnimationState==ERogueAnimationState::Move);
    for(int32 I=0;I<20;++I) Step(FVector(I%2?.5f:-.5f,20,0),.1f);
    TestEqual(TEXT("Small horizontal drift cannot flip vertically pursuing sprites"),Sprite->Facing,1.f);
    Step(FVector::ZeroVector,.05f);
    TestTrue(TEXT("Brief navigation stop does not flicker into idle"),Sprite->AnimationState==ERogueAnimationState::Move);
    Step(FVector::ZeroVector,.08f);
    TestTrue(TEXT("A real stop settles into idle"),Sprite->AnimationState==ERogueAnimationState::Idle);
    for(int32 I=0;I<20;++I) Step(FVector(.8f,0,0),.1f);
    TestTrue(TEXT("Sub-threshold motion cannot restart idle"),Sprite->AnimationState==ERogueAnimationState::Idle);
    Step(FVector(-2,0,0),.02f);
    TestEqual(TEXT("A single opposite correction does not turn the sprite"),Sprite->Facing,1.f);
    Step(FVector(-5,0,0),.05f);
    TestEqual(TEXT("Sustained intentional travel turns promptly"),Sprite->Facing,-1.f);
    Sprite->SetFacing(1.f);
    TestEqual(TEXT("Explicit attack aim remains immediate"),Sprite->Facing,1.f);
    Sprite->PlayAnimation(ERogueAnimationState::Attack,true,1.f);
    Step(FVector(-20,0,0),.2f);
    TestTrue(TEXT("Committed attack retains its aimed facing despite displacement"),Sprite->AnimationState==ERogueAnimationState::Attack&&Sprite->Facing==1.f);
    TestTrue(TEXT("Attack animation progresses instead of restarting"),Sprite->AnimationTime>=.2f);
    Sprite->PlayAnimation(ERogueAnimationState::Idle,true);
    const FVector Old=Owner->GetActorLocation(),Shift(15360,-30720,0);
    Owner->ApplyWorldOffset(Shift,true);
    TestTrue(TEXT("Rebase updates tracked owner position once"),Sprite->PreviousOwnerPosition.Equals(Old+Shift,.01f));
    Step(FVector::ZeroVector,.15f);
    TestTrue(TEXT("Rebase does not fabricate walking or a turn"),Sprite->AnimationState==ERogueAnimationState::Idle&&Sprite->Facing==1.f);
    Sprite->PlayAnimation(ERogueAnimationState::Death,true); Step(FVector(-20,0,0),1.f);
    TestTrue(TEXT("Death remains final despite movement"),Sprite->AnimationState==ERogueAnimationState::Death&&Sprite->Facing==1.f);
    return true;
}

bool FRogueWolfAnimationTest::RunTest(const FString& Parameters)
{
    for(FName Id:{FName(TEXT("StyxWolf")),FName(TEXT("StyxWolfSword"))})
    {
        URogueAnimationProfile* Profile=URogueAnimationProfile::Resolve(Id);
        if(!TestNotNull(TEXT("Wolf animation resolves for identity and weapon presentation"),Profile)) return false;
        TestTrue(TEXT("Wolf uses its own whole imported image"),Profile->Texture.ToString()==TEXT("/Game/Art/Wayfarer/T_WolfMotion.T_WolfMotion"));
        TestTrue(TEXT("Wolf authored clips fit their measured padded atlas"),Profile->IsValidProfile());
        if(UTexture2D* Texture=Profile->Texture.LoadSynchronous())
        {
            // Packing adds transparent space, not visual size. Sprite geometry
            // multiplies UV extents by Columns/Rows; preserve that source scale.
            // Null-RHI commandlets have no platform texture; audit the imported
            // source dimensions rather than the absent render resource.
#if WITH_EDITORONLY_DATA
            const int32 Width=Texture->Source.GetSizeX(),Height=Texture->Source.GetSizeY();
#else
            const int32 Width=Texture->GetSizeX(),Height=Texture->GetSizeY();
#endif
            TestTrue(TEXT("Wolf source has positive dimensions"),Width>0&&Height>0);
            if(Width>0&&Height>0)
            {
                TestTrue(TEXT("Wolf horizontal source scale survives padded packing"),FMath::IsNearlyEqual(double(Profile->Columns)/Width,4./1122.,.000001));
                TestTrue(TEXT("Wolf vertical source scale survives padded packing"),FMath::IsNearlyEqual(double(Profile->Rows)/Height,5./1402.,.000001));
            }
        }
        else AddError(TEXT("Wolf production texture must load"));
        const ERogueAnimationState States[]={ERogueAnimationState::Idle,ERogueAnimationState::Hit,ERogueAnimationState::Move,ERogueAnimationState::Attack,ERogueAnimationState::Death,ERogueAnimationState::Dodge};
        const int32 First[]={0,2,4,8,12,16},Count[]={2,2,4,4,4,4};
        for(int32 I=0;I<UE_ARRAY_COUNT(States);++I)
        {
            const auto* Clip=Profile->FindClip(States[I]);
            if(!TestNotNull(TEXT("Each required Wolf state has its own clip"),Clip)) continue;
            TestEqual(TEXT("Authored first frame matches source row"),Clip->FirstFrame,First[I]);
            TestEqual(TEXT("Authored count matches complete poses"),Clip->FrameCount,Count[I]);
            TestTrue(TEXT("Every clip actually advances frames"),Clip->FrameAt(0)!=Clip->FrameAt(Clip->Duration()*.6f));
            if(!Clip->bLoop) TestEqual(TEXT("One-shot state holds its final pose"),Clip->FrameAt(100.f),First[I]+Count[I]-1);
        }
        TestEqual(TEXT("Every Wolf frame has measured source metadata"),Profile->FrameLayouts.Num(),20);
        for(int32 Frame=0;Frame<20;++Frame)
        {
            const auto Layout=Profile->GetFrameLayout(Frame);
            TestTrue(TEXT("Measured frame bounds remain within whole source"),Layout.UVMin.X>=0&&Layout.UVMin.Y>=0&&Layout.UVMax.X<=1&&Layout.UVMax.Y<=1&&Layout.UVMax.X>Layout.UVMin.X&&Layout.UVMax.Y>Layout.UVMin.Y);
            TestTrue(TEXT("Foot anchor is finite and within its measured frame"),FMath::IsFinite(Layout.Anchor.X)&&FMath::IsFinite(Layout.Anchor.Y)&&Layout.Anchor.X>=Layout.UVMin.X&&Layout.Anchor.X<=Layout.UVMax.X&&Layout.Anchor.Y>=Layout.UVMin.Y&&Layout.Anchor.Y<=Layout.UVMax.Y);
        }
    }
    return true;
}
#endif
